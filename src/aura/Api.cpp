// This file is part of WrathClassicAPI.
//
// WrathClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// WrathClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// WrathClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// `C_UnitAuras.*` — AuraData tables built by `Aura::Data::Push` (see
// `Data.h`). 3.3.5 keeps the caster GUID, duration, expiration and stacks on
// every aura entry, so `duration`, `expirationTime` and `sourceUnit` are real
// for every unit.
//
// Filter strings are parsed by `Aura::Data::ParseFilter`: 3.80's tokens plus
// our `HIDDEN`, which opts back into the auras the buff frame never shows an
// icon for (secondary-skill tracking like Find Herbs, stance/shapeshift-form
// auras like Defensive Stance), skipped by default.
//
// A missing or mistyped argument raises 3.80's usage error.

#include "Data.h"
#include "Instance.h"

#include "Game.h"
#include "Offsets.h"
#include "ui/ColorData.h"
#include "unit/Resolve.h"

#include <cstdint>
#include <cstring>

namespace Aura::Api {

namespace {

const uint8_t *ResolveUnit(const char *token) {
    return static_cast<const uint8_t *>(Unit::ResolveToken(token));
}

// The filter string at `idx`, or nullptr when absent (or not a string).
const char *ArgOptString(void *L, int idx) {
    if (!Game::Lua::IsString(L, idx))
        return nullptr;
    return Game::Lua::ToString(L, idx);
}

int ArgInt(void *L, int idx) {
    return static_cast<int>(Game::Lua::ToNumber(L, idx));
}

// Shared body of GetAuraDataByIndex / GetBuffDataByIndex /
// GetDebuffDataByIndex: `(unit, index [, filter])`. `polarity` forces
// HELPFUL (-1 → no) or HARMFUL (1) over the filter's own, keeping its other
// tokens; 0 leaves the filter's.
int AuraByIndex(void *L, int polarity, const char *usage) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2))
        return Game::Lua::ArgError(L, 1, usage);
    Data::Filter filter = Data::ParseFilter(ArgOptString(L, 3));
    if (polarity != 0)
        filter.harmful = polarity > 0;
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const int slot = Data::FindNthSlot(unit, ArgInt(L, 2), filter);
    if (slot < 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Data::Push(L, unit, slot);
    return 1;
}

int __cdecl Script_GetAuraDataByIndex(void *L) {
    return AuraByIndex(L, 0,
        "Usage: local aura = C_UnitAuras.GetAuraDataByIndex(unit, index [, filter])");
}

int __cdecl Script_GetBuffDataByIndex(void *L) {
    return AuraByIndex(L, -1,
        "Usage: local aura = C_UnitAuras.GetBuffDataByIndex(unit, index [, filter])");
}

int __cdecl Script_GetDebuffDataByIndex(void *L) {
    return AuraByIndex(L, 1,
        "Usage: local aura = C_UnitAuras.GetDebuffDataByIndex(unit, index [, filter])");
}

// Pushes the first aura on `unit` with `spellID` matching `filter` (null: any),
// or nil.
int PushAuraBySpellID(void *L, const uint8_t *unit, int spellID, const Data::Filter *filter) {
    const int slot = spellID > 0
        ? Data::FindSlotBySpellID(unit, static_cast<uint32_t>(spellID), filter) : -1;
    if (slot < 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Data::Push(L, unit, slot);
    return 1;
}

// `(unit, spellID [, filter])`. The filter is ours; by-spellID lookups always
// find a hidden aura, since the caller already named the exact spell.
int __cdecl Script_GetUnitAuraBySpellID(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2))
        return Game::Lua::ArgError(L, 1,
            "Usage: local aura = C_UnitAuras.GetUnitAuraBySpellID(unit, spellID [, filter])");
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const char *filterStr = ArgOptString(L, 3);
    if (filterStr == nullptr)
        return PushAuraBySpellID(L, unit, ArgInt(L, 2), nullptr);
    Data::Filter filter = Data::ParseFilter(filterStr);
    filter.includeHidden = true;
    return PushAuraBySpellID(L, unit, ArgInt(L, 2), &filter);
}

int __cdecl Script_GetPlayerAuraBySpellID(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1,
            "Usage: local aura = C_UnitAuras.GetPlayerAuraBySpellID(spellID)");
    return PushAuraBySpellID(L, ResolveUnit("player"), ArgInt(L, 1), nullptr);
}

// `C_UnitAuras.GetAuraSlots(unit [, filter [, maxSlots [, continuationToken]]])`
//   -> continuationToken, slot1, slot2, ...
//
// Enumerates the slot ids of the auras on `unit` matching `filter`, in the
// order the by-index getters visit them, `maxSlots` at a time (nil = all).
// The first return is the token to pass back for the next batch, or nil when
// this batch reached the end. A full scan is linear: one enumeration per
// batch plus a direct by-slot fetch per aura.
//
// The token is the aura-array index to resume at, plus one; opaque to callers.
// Slot ids are the aura-array indices themselves, which is what lets
// `GetAuraDataBySlot` fetch one with no walk.
int __cdecl Script_GetAuraSlots(void *L) {
    if (!Game::Lua::IsString(L, 1))
        return Game::Lua::ArgError(L, 1,
            "Usage: local outContinuationToken, (slots)* = C_UnitAuras.GetAuraSlots(unit [, filter, maxSlots, continuationToken])");
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const Data::Filter filter = Data::ParseFilter(ArgOptString(L, 2));
    const int maxSlots = Game::Lua::IsNumber(L, 3) ? ArgInt(L, 3) : 0;
    const int token = Game::Lua::IsNumber(L, 4) ? ArgInt(L, 4) : 0;
    const int first = (token > 0) ? token - 1 : 0;

    // Count this batch (and find where the next one resumes) before pushing
    // anything, so the stack is grown exactly once for a known count.
    int n = 0;
    int resume = -1;
    for (int slot = Data::NextSlot(unit, first, filter); slot >= 0;
         slot = Data::NextSlot(unit, slot + 1, filter)) {
        if (maxSlots > 0 && n == maxSlots) {
            resume = slot;
            break;
        }
        ++n;
    }

    // Everything below only pushes, so the args can go; a batch is n + 1
    // values, past the headroom a C function is guaranteed.
    Game::Lua::SetTop(L, 0);
    if (Game::Lua::CheckStack(L, n + 1) == 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    if (resume >= 0)
        Game::Lua::PushNumber(L, static_cast<double>(resume + 1));
    else
        Game::Lua::PushNil(L);
    int slot = Data::NextSlot(unit, first, filter);
    for (int i = 0; i < n; ++i, slot = Data::NextSlot(unit, slot + 1, filter))
        Game::Lua::PushNumber(L, static_cast<double>(slot));
    return n + 1;
}

// Shared body of GetAuraDataBySlot (table) / UnitAuraBySlot (positional):
// pushes the aura a slot id from GetAuraSlots names, or a single nil for an id
// that no longer names one.
int AuraBySlot(void *L, Data::Emit emit, const char *usage) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2))
        return Game::Lua::ArgError(L, 1, usage);
    if (Data::PushBySlot(L, ResolveUnit(Game::Lua::ToString(L, 1)), ArgInt(L, 2), emit))
        return (emit == Data::Emit::Positional) ? Data::POSITIONAL_COUNT : 1;
    Game::Lua::PushNil(L);
    return 1;
}

// `C_UnitAuras.GetAuraDataBySlot(unit, slot)` -> AuraData | nil
int __cdecl Script_GetAuraDataBySlot(void *L) {
    return AuraBySlot(L, Data::Emit::Table,
        "Usage: local aura = C_UnitAuras.GetAuraDataBySlot(unit, slot)");
}

// `C_UnitAuras.UnitAuraBySlot(unit, slot)` -> the 15 positional UnitAura
// values | nil. Allocation-free sibling of GetAuraDataBySlot for per-frame
// scans that don't want a table per aura.
int __cdecl Script_UnitAuraBySlot(void *L) {
    return AuraBySlot(L, Data::Emit::Positional,
        "Usage: C_UnitAuras.UnitAuraBySlot(unit, slot)");
}

// `C_UnitAuras.GetUnitAuras(unit, filter [, maxCount, sortRule, sortDirection])`
// -> an array of AuraData, at most `maxCount` (nil or not more than 0 = all),
// in the order the by-index getters visit them. The sort arguments are
// accepted and change nothing.
int __cdecl Script_GetUnitAuras(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsString(L, 2))
        return Game::Lua::ArgError(L, 1,
            "Usage: local auras = C_UnitAuras.GetUnitAuras(unit, filter [, maxCount, sortRule, sortDirection])");
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const Data::Filter filter = Data::ParseFilter(Game::Lua::ToString(L, 2));
    const int maxCount = Game::Lua::IsNumber(L, 3) ? ArgInt(L, 3) : 0;

    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);
    int n = 0;
    for (int slot = Data::NextSlot(unit, 0, filter); slot >= 0 && (maxCount <= 0 || n < maxCount);
         slot = Data::NextSlot(unit, slot + 1, filter)) {
        Game::Lua::PushNumber(L, static_cast<double>(++n));
        Data::Push(L, unit, slot);
        Game::Lua::RawSet(L, 1);
    }
    return 1;
}

uint32_t ArgID(void *L, int idx) {
    const double id = Game::Lua::ToNumber(L, idx);
    return id > 0.0 ? static_cast<uint32_t>(id) : 0;
}

// `C_UnitAuras.GetAuraDataByAuraInstanceID(unit, auraInstanceID)` -> AuraData | nil
int __cdecl Script_GetAuraDataByAuraInstanceID(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2))
        return Game::Lua::ArgError(L, 1,
            "Usage: local aura = C_UnitAuras.GetAuraDataByAuraInstanceID(unit, auraInstanceID)");
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const int slot = Instance::SlotForID(unit, ArgID(L, 2));
    if (slot < 0) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Data::Push(L, unit, slot);
    return 1;
}

// `C_UnitAuras.GetUnitAuraInstanceIDs(unit, filter [, maxCount, sortRule, sortDirection])`
// -> the instance IDs of the auras GetUnitAuras would return, in its order.
int __cdecl Script_GetUnitAuraInstanceIDs(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsString(L, 2))
        return Game::Lua::ArgError(L, 1,
            "Usage: local auraInstanceIDs = C_UnitAuras.GetUnitAuraInstanceIDs(unit, filter [, maxCount, sortRule, sortDirection])");
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const Data::Filter filter = Data::ParseFilter(Game::Lua::ToString(L, 2));
    const int maxCount = Game::Lua::IsNumber(L, 3) ? ArgInt(L, 3) : 0;

    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);
    int n = 0;
    for (int slot = Data::NextSlot(unit, 0, filter); slot >= 0 && (maxCount <= 0 || n < maxCount);
         slot = Data::NextSlot(unit, slot + 1, filter)) {
        Game::Lua::PushNumber(L, static_cast<double>(++n));
        Game::Lua::PushNumber(L, static_cast<double>(Instance::IDForSlot(unit, slot)));
        Game::Lua::RawSet(L, 1);
    }
    return 1;
}

// `C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, auraInstanceID, filter)` ->
// true when the aura does not pass `filter`, or the unit has no such aura.
int __cdecl Script_IsAuraFilteredOutByInstanceID(void *L) {
    if (!Game::Lua::IsString(L, 1) || !Game::Lua::IsNumber(L, 2) || !Game::Lua::IsString(L, 3))
        return Game::Lua::ArgError(L, 1,
            "Usage: local isFiltered = C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, auraInstanceID, filter)");
    const uint8_t *unit = ResolveUnit(Game::Lua::ToString(L, 1));
    const int slot = Instance::SlotForID(unit, ArgID(L, 2));
    const Data::Filter filter = Data::ParseFilter(Game::Lua::ToString(L, 3));
    Game::Lua::PushBool(L, slot < 0 || Data::NextSlot(unit, slot, filter) != slot);
    return 1;
}

// Pushes a plain `{r, g, b, a}` table decoded from a packed argb
// int. Used only on the fallback path where no addon-side helper
// has wrapped the entry as a `ColorMixin` global.
void PushPlainColorTable(void *L, int32_t argb) {
    const uint32_t v = static_cast<uint32_t>(argb);
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "r", ((v >> 16) & 0xFF) / 255.0);
    Game::Lua::SetFieldNumber(L, "g", ((v >>  8) & 0xFF) / 255.0);
    Game::Lua::SetFieldNumber(L, "b", ( v        & 0xFF) / 255.0);
    Game::Lua::SetFieldNumber(L, "a", ((v >> 24) & 0xFF) / 255.0);
}

bool PushColorByTag(void *L, const char *baseTag) {
    for (int i = 0; i < UI::ColorData::kColorCount; ++i) {
        if (std::strcmp(UI::ColorData::kColors[i].baseTag, baseTag) == 0) {
            PushPlainColorTable(L, UI::ColorData::kColors[i].argb);
            return true;
        }
    }
    return false;
}

// `C_UnitAuras.GetAuraDispelTypeColor(type)` — mirrors modern's:
//   return _G["DEBUFF_TYPE_"..type:upper().."_COLOR"]
//          or DEBUFF_TYPE_NONE_COLOR
//
// Primary path: read `_G[DEBUFF_TYPE_<TYPE>_COLOR]` — if some
// addon (or our future Color util) has already wrapped the
// constant as a ColorMixin and stashed it on the globals, we
// return that ColorMixin directly so it keeps `:GetRGB()` etc.
//
// Fallback path: build a plain `{r,g,b,a}` table from the embedded
// `UI::ColorData` snapshot. The Enrage row is a ClassicAPI
// extension already carried in `ColorData.h`.
int __cdecl Script_GetAuraDispelTypeColor(void *L) {
    const char *type = ArgOptString(L, 1);

    char tag[64];
    if (type != nullptr && type[0] != '\0') {
        std::memcpy(tag, "DEBUFF_TYPE_", 12);
        size_t off = 12;
        for (size_t i = 0; type[i] != '\0' && off < sizeof(tag) - 7; ++i, ++off) {
            const char c = type[i];
            tag[off] = (c >= 'a' && c <= 'z') ? c - 32 : c;
        }
        std::memcpy(tag + off, "_COLOR", 7); // includes the NUL
    } else {
        std::memcpy(tag, "DEBUFF_TYPE_NONE_COLOR", 23);
    }

    Game::Lua::SetTop(L, 0);
    Game::Lua::GetGlobal(L, tag);
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE)
        return 1;

    Game::Lua::SetTop(L, 0);
    if (PushColorByTag(L, tag))
        return 1;
    PushColorByTag(L, "DEBUFF_TYPE_NONE_COLOR");
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataByIndex",
                                     &Script_GetAuraDataByIndex);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetBuffDataByIndex",
                                     &Script_GetBuffDataByIndex);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetDebuffDataByIndex",
                                     &Script_GetDebuffDataByIndex);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraSlots",
                                     &Script_GetAuraSlots);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataBySlot",
                                     &Script_GetAuraDataBySlot);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "UnitAuraBySlot",
                                     &Script_UnitAuraBySlot);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetUnitAuraBySpellID",
                                     &Script_GetUnitAuraBySpellID);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetPlayerAuraBySpellID",
                                     &Script_GetPlayerAuraBySpellID);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetUnitAuras",
                                     &Script_GetUnitAuras);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDispelTypeColor",
                                     &Script_GetAuraDispelTypeColor);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetAuraDataByAuraInstanceID",
                                     &Script_GetAuraDataByAuraInstanceID);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "GetUnitAuraInstanceIDs",
                                     &Script_GetUnitAuraInstanceIDs);
    Game::Lua::RegisterTableFunction("C_UnitAuras", "IsAuraFilteredOutByInstanceID",
                                     &Script_IsAuraFilteredOutByInstanceID);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Aura::Api
