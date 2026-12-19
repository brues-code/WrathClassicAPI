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

// SpellCooldownInfo as 3.80.2 builds it (WowClassicGM-China.exe 3.80.2.69496:
// the action builder FUN_1417fb4a0, the spell builder FUN_141baa4b0, both over
// the history query FUN_141412350; the table FUN_140b26200; the duration
// FUN_1417fb7f0), and C_Spell.GetSpellCooldown / GetSpellCooldownDuration.
//
//   startTime, duration   the cooldown the history reports, in seconds.
//   isEnabled             false while it is on hold.
//   isActive              enabled, with a start and a duration.
//   modRate               1.
//   activeCategory        the category of the leg that set the cooldown: the
//                         spell's Category for the category leg, its
//                         start-recovery category for the GCD leg. The spell's
//                         own leg leaves it as it was. nil when 0.
//   timeUntilEndOfStartRecovery
//                         until the reported cooldown ends, in seconds; nil
//                         when 0.
//   isOnGCD               only with an activeCategory: a cooldown runs, the
//                         category is 133 and at most 1.5 s is left.
//
// 3.3.5's history query (Offsets.h, "Spell cooldowns") does not say which leg
// won, so ForSpell walks the history with the engine's own leg rules. A spell
// with a rune cost can also be held by the rune leg (CGRuneInfo), which the
// walk does not repeat: for one, the engine's query answers too, and when its
// answer is not the walk's, the rune leg won and the cooldown has no category.
//
// C_Spell.GetSpellCooldown(spellIdentifier) and
// C_Spell.GetSpellCooldownDuration(spellIdentifier [, ignoreGCD]) return
// nothing for a spell that does not exist, and read the pet's history for a
// pet spell (FUN_1417447c0: in the pet's spellbook or on its bar).

#include "spell/Cooldown.h"

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "duration/Object.h"
#include "lua/Arg.h"
#include "spell/Arg.h"
#include "spell/Lookup.h"
#include "storm/List.h"
#include "time/Clock.h"

#include <cstdint>

namespace Spell::Cooldown {

namespace {

using GetSpellCooldown_t = bool(__cdecl *)(int spellID, int petSpell, uint32_t *duration, uint32_t *start,
                                           uint32_t *enable);
using GetSpellSlot_t = int(__cdecl *)(int spellID, int petSpell);
using PetSpellAction_t = const uint32_t *(__cdecl *)(int spellID);

constexpr uint32_t kGlobalCooldownWindowMs = 1500;

template <typename T> T At(uintptr_t base, uintptr_t offset) { return *reinterpret_cast<const T *>(base + offset); }

template <typename T> T Field(const uint8_t *record, uintptr_t offset) {
    return *reinterpret_cast<const T *>(record + offset);
}

// `end` is at or after `latest`, on the wrapping ms clock.
bool Reaches(uint32_t end, uint32_t latest) { return static_cast<int32_t>(end - latest) >= 0; }

bool CategoryIsGlobal(int category) {
    const uint8_t *row = DBC::Record(Offsets::VAR_SPELLCATEGORY_DBC_MIN_INDEX, Offsets::VAR_SPELLCATEGORY_DBC_MAX_INDEX,
                                     Offsets::VAR_SPELLCATEGORY_DBC_INDEX_TABLE, category);
    return row != nullptr &&
           (Field<uint32_t>(row, Offsets::OFF_SPELLCATEGORY_FLAGS) & Offsets::SPELL_CATEGORY_FLAG_COOLDOWN_IS_GLOBAL) != 0;
}

// SpellHistory::GetSpellCooldown's spell, category and GCD legs for a spell
// (item 0), keeping the category of the leg that set the answer.
Info Walk(int spellID, const uint8_t *record, bool pet) {
    const int category = Field<int>(record, Offsets::OFF_SPELL_CATEGORY);
    const int startRecoveryCategory = Field<int>(record, Offsets::OFF_SPELL_START_RECOVERY_CATEGORY);
    const uint32_t now = Time::Clock::NowMs();
    const uintptr_t history = Offsets::VAR_SPELL_HISTORY + (pet ? Offsets::SPELL_HISTORY_STRIDE : 0);
    Info info;
    info.enabled = true;
    uint32_t latest = now;
    for (uintptr_t node = At<uintptr_t>(history, Offsets::OFF_SPELL_HISTORY_HEAD); Storm::IsNode(node);
         node = At<uintptr_t>(node, Offsets::OFF_SPELL_HISTORY_NEXT)) {
        const bool onHold = At<uint8_t>(node, Offsets::OFF_SPELL_HISTORY_ON_HOLD) != 0;
        const uint32_t recoveryStart = At<uint32_t>(node, Offsets::OFF_SPELL_HISTORY_RECOVERY_START);
        const uint32_t recoveryTime = At<uint32_t>(node, Offsets::OFF_SPELL_HISTORY_RECOVERY_TIME);
        if (At<int>(node, Offsets::OFF_SPELL_HISTORY_SPELL) == spellID &&
            At<int>(node, Offsets::OFF_SPELL_HISTORY_ITEM) == 0 && (recoveryTime != 0 || onHold)) {
            const uint32_t end = recoveryTime + (onHold ? now + 1 : recoveryStart);
            if (Reaches(end, latest)) {
                info.durationMs = onHold ? 1 : recoveryTime;
                info.startMs = onHold ? now : recoveryStart;
                info.enabled = info.enabled && !onHold;
                latest = end;
            }
        }
        const int nodeCategory = At<int>(node, Offsets::OFF_SPELL_HISTORY_CATEGORY);
        const uint32_t categoryTime = At<uint32_t>(node, Offsets::OFF_SPELL_HISTORY_CATEGORY_TIME);
        if (((nodeCategory != 0 && nodeCategory == category) || CategoryIsGlobal(nodeCategory)) &&
            categoryTime != 0) {
            const uint32_t categoryStart =
                onHold ? now : At<uint32_t>(node, Offsets::OFF_SPELL_HISTORY_CATEGORY_START);
            const uint32_t end = categoryTime + categoryStart;
            if (Reaches(end, latest)) {
                info.durationMs = categoryTime;
                info.startMs = categoryStart;
                info.enabled = info.enabled && !onHold;
                info.activeCategory = category;
                latest = end;
            }
        }
        const uint32_t startRecoveryTime = At<uint32_t>(node, Offsets::OFF_SPELL_HISTORY_START_RECOVERY_TIME);
        if (At<int>(node, Offsets::OFF_SPELL_HISTORY_START_RECOVERY_CATEGORY) == startRecoveryCategory &&
            startRecoveryTime != 0) {
            const uint32_t end = startRecoveryTime + recoveryStart;
            if (Reaches(end, latest)) {
                info.durationMs = startRecoveryTime;
                info.startMs = recoveryStart;
                info.activeCategory = startRecoveryCategory;
                latest = end;
            }
        }
    }
    info.found = latest != now;
    info.remainingMs = latest - now;
    return info;
}

bool Exists(int spellID) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    return spellID > 0 && Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record);
}

int __cdecl Script_GetSpellCooldown(void *L) {
    const int spellID =
        Spell::Arg::ResolveSpellID(L, 1, "Usage: local spellCooldownInfo = C_Spell.GetSpellCooldown(spellIdentifier)");
    if (!Exists(spellID))
        return 0;
    PushInfo(L, ForSpell(spellID, IsPetSpell(spellID)));
    return 1;
}

int __cdecl Script_GetSpellCooldownDuration(void *L) {
    const char *usage = "Usage: local duration = C_Spell.GetSpellCooldownDuration(spellIdentifier [, ignoreGCD])";
    const int spellID = Spell::Arg::ResolveSpellID(L, 1, usage);
    bool ignoreGCD = false;
    Game::Lua::Arg::Bool(L, 2, usage, ignoreGCD, true);
    if (!Exists(spellID))
        return 0;
    PushDuration(L, ForSpell(spellID, IsPetSpell(spellID)), ignoreGCD);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellCooldown", &Script_GetSpellCooldown);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellCooldownDuration", &Script_GetSpellCooldownDuration);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

bool Info::OnGCD() const {
    return found && activeCategory == Offsets::SPELL_CATEGORY_GLOBAL_COOLDOWN && remainingMs <= kGlobalCooldownWindowMs;
}

Info ForSpell(int spellID, bool pet) {
    Info info;
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (spellID <= 0 || !Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record)) {
        info.enabled = spellID > 0;
        return info;
    }
    const int effect = Field<int>(record, Offsets::OFF_SPELL_EFFECT);
    if (effect == Offsets::SPELL_EFFECT_ATTACK || effect == Offsets::SPELL_EFFECT_TRADE_SKILL) {
        info.enabled = true;
        return info;
    }
    info = Walk(spellID, record, pet);
    if (Field<int>(record, Offsets::OFF_SPELL_RUNE_COST_ID) == 0)
        return info;
    uint32_t duration = 0, start = 0, enable = 0;
    const bool found = reinterpret_cast<GetSpellCooldown_t>(Offsets::FUN_SPELL_GET_COOLDOWN)(spellID, pet ? 1 : 0,
                                                                                         &duration, &start, &enable);
    if (found == info.found && start == info.startMs && duration == info.durationMs)
        return info;
    // The rune leg won.
    Info rune;
    rune.startMs = start;
    rune.durationMs = duration;
    rune.enabled = enable != 0;
    rune.found = found;
    const int32_t left = static_cast<int32_t>(start + duration - Time::Clock::NowMs());
    rune.remainingMs = found && left > 0 ? static_cast<uint32_t>(left) : 0;
    return rune;
}

Info FromTimes(uint32_t startMs, uint32_t durationMs, bool enabled) {
    Info info;
    info.startMs = startMs;
    info.durationMs = durationMs;
    info.enabled = enabled;
    return info;
}

bool IsPetSpell(int spellID) {
    return reinterpret_cast<GetSpellSlot_t>(Offsets::FUN_SPELLBOOK_GET_SPELL_SLOT)(spellID, 1) >= 0 ||
           reinterpret_cast<PetSpellAction_t>(Offsets::FUN_PET_SPELL_ACTION)(spellID) != nullptr;
}

void PushInfo(void *L, const Info &info) {
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "startTime", info.startMs * 0.001);
    Game::Lua::SetFieldNumber(L, "duration", info.durationMs * 0.001);
    Game::Lua::SetFieldBool(L, "isEnabled", info.enabled);
    Game::Lua::SetFieldBool(L, "isActive", info.enabled && info.startMs != 0 && info.durationMs != 0);
    Game::Lua::SetFieldNumber(L, "modRate", 1.0);
    if (info.activeCategory != 0)
        Game::Lua::SetFieldNumber(L, "activeCategory", info.activeCategory);
    if (info.remainingMs != 0)
        Game::Lua::SetFieldNumber(L, "timeUntilEndOfStartRecovery", info.remainingMs * 0.001);
    if (info.activeCategory != 0)
        Game::Lua::SetFieldBool(L, "isOnGCD", info.OnGCD());
}

void PushDuration(void *L, const Info &info, bool ignoreGCD) {
    const bool active = info.enabled && info.startMs != 0 && info.durationMs != 0;
    if (!active || (ignoreGCD && info.OnGCD()))
        Duration::Object::PushFromMs(L, 0, 0);
    else
        Duration::Object::PushFromMs(L, info.startMs, info.startMs + info.durationMs);
}

} // namespace Spell::Cooldown
