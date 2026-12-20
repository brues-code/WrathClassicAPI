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

// `C_Spell.GetSpellInfo(spellIdentifier) -> spellInfo` — a table describing a
// spell, or nil if the identifier resolves to no spell. `spellIdentifier` is a
// spell ID, name, name(subtext), or link (see Spell::Arg); a localized name
// resolves only when the spell is in your/pet's spellbook.
//
// Returned fields:
//   name           localized spell name
//   iconID         icon texture path (3.3.5 has no fileID system, so this is
//   originalIconID the "Interface\\Icons\\…" path string, ready for
//                  texture:SetTexture; both fields carry it — there is no
//                  spell-override system to distinguish them). The melee
//                  attack spell shows the weapon, Auto Shot and Shoot the
//                  ranged weapon, as GetSpellTexture
//                  (Spell::Lookup::IconPathForRecord).
//   castTime       your cast time in milliseconds, talents and haste
//                  included (0 for instant and passive spells)
//   minRange       your minimum range in yards (0 if not applicable)
//   maxRange       your maximum range in yards, talents included (0 for melee
//                  spells, and before you are in the world)
//   spellID        the resolved spell ID
//   rank           rank text ("Rank N"), or nil
//   powerType      power type the spell is cast from (0 = mana, 1 = rage,
//                  3 = energy, -2 = health, …)
//   isFunnel       true for health-funnel spells
//
// `rank`, `powerType`, and `isFunnel` are extras beyond the modern signature,
// carried from the same Spell.dbc record for parity with the sibling 1.12
// build's C_Spell.GetSpellInfo. (No `cost`: WotLK pays most caster spells as a
// percentage of the caster's base mana rather than the flat Spell.dbc field, so
// a static per-spell cost would read 0 or mislead.) Reads Spell.dbc plus its
// SpellIcon sub-table; castTime and the ranges come from the engine calculators
// the native GetSpellInfo runs (see FUN_SPELL_GET_CAST_TIME in Offsets.h).

#include "Game.h"
#include "Offsets.h"
#include "spell/Arg.h"
#include "spell/Lookup.h"
#include "unit/Player.h"

#include <cstdint>
#include <cstdio>

namespace Spell::Info {

namespace {

struct SpellInfoData {
    int spellID;
    const char *name;
    const char *rank;
    const char *icon;
    int castTimeMs;
    float minRange;
    float maxRange;
    int powerType;
    bool isFunnel;
};

using RecordPredicate_t = bool(__cdecl *)(const uint8_t *record);

// castTime, minRange and maxRange for the local player, as the native
// GetSpellInfo computes them.
void ReadCastTimeAndRange(const uint8_t *record, SpellInfoData &out) {
    const uint32_t attributes =
        *reinterpret_cast<const uint32_t *>(record + Offsets::OFF_SPELL_RECORD_ATTRIBUTES);
    out.castTimeMs = (attributes & Offsets::SPELL_ATTR_PASSIVE) != 0 ? 0
        : reinterpret_cast<int(__cdecl *)(const uint8_t *, int, int, int)>(
              Offsets::FUN_SPELL_GET_CAST_TIME)(record, 0, 0, 1);

    out.minRange = 0.0f;
    out.maxRange = 0.0f;
    void *player = Unit::LocalPlayer();
    if (player == nullptr ||
        reinterpret_cast<RecordPredicate_t>(Offsets::FUN_SPELL_IS_MELEE_RANGE)(record))
        return;
    reinterpret_cast<void(__cdecl *)(void *, const uint8_t *, float *, float *, void *)>(
        Offsets::FUN_SPELL_GET_MIN_MAX_RANGE)(player, record, &out.minRange, &out.maxRange, nullptr);
    if (reinterpret_cast<RecordPredicate_t>(Offsets::FUN_SPELL_IS_MINIMUM_RANGE)(record))
        reinterpret_cast<void(__cdecl *)(const uint8_t *, float *)>(
            Offsets::FUN_SPELL_GET_MIN_RANGE)(record, &out.minRange);
}

bool Read(int spellID, SpellInfoData &out) {
    if (spellID <= 0)
        return false;
    uint8_t buf[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), buf))
        return false;

    out.spellID = spellID;
    out.name = *reinterpret_cast<const char *const *>(buf + Offsets::OFF_SPELL_NAME);
    out.rank = *reinterpret_cast<const char *const *>(buf + Offsets::OFF_SPELL_RANK);

    out.icon = Spell::Lookup::IconPathForRecord(buf);

    ReadCastTimeAndRange(buf, out);

    out.powerType = *reinterpret_cast<const int *>(buf + Offsets::OFF_SPELL_POWER_TYPE);

    const uint32_t attrEx2 =
        *reinterpret_cast<const uint32_t *>(buf + Offsets::OFF_SPELL_ATTRIBUTES_EX2);
    out.isFunnel = (attrEx2 & Offsets::SPELL_ATTR_EX2_HEALTH_FUNNEL) != 0;
    return true;
}

int __cdecl Script_C_Spell_GetSpellInfo(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1,
        "Usage: local spellInfo = C_Spell.GetSpellInfo(spellIdentifier)");
    SpellInfoData info;
    if (!Read(spellID, info))
        return 0; // nil — unresolved identifier / unknown spell

    Game::Lua::NewTable(L);
    Game::Lua::SetFieldString(L, "name", info.name);
    // 3.3.5 has no fileID system, so both icon fields surface the icon PATH
    // string (feed straight to texture:SetTexture); there is no spell-override
    // system, so originalIconID equals iconID.
    Game::Lua::SetFieldString(L, "iconID", info.icon);
    Game::Lua::SetFieldString(L, "originalIconID", info.icon);
    Game::Lua::SetFieldNumber(L, "castTime", static_cast<double>(info.castTimeMs));
    Game::Lua::SetFieldNumber(L, "minRange", static_cast<double>(info.minRange));
    Game::Lua::SetFieldNumber(L, "maxRange", static_cast<double>(info.maxRange));
    Game::Lua::SetFieldNumber(L, "spellID", static_cast<double>(info.spellID));
    Game::Lua::SetFieldString(L, "rank", info.rank);
    Game::Lua::SetFieldNumber(L, "powerType", static_cast<double>(info.powerType));
    Game::Lua::SetFieldBool(L, "isFunnel", info.isFunnel);
    return 1;
}

// `C_Spell.GetSpellName(spellIdentifier) -> name` — the localized spell name, or
// nil if the identifier resolves to no spell. Same identifier forms as
// GetSpellInfo/GetSpellTexture.
int __cdecl Script_C_Spell_GetSpellName(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1,
        "Usage: local name = C_Spell.GetSpellName(spellIdentifier)");
    if (spellID <= 0)
        return 0;
    const char *name = Spell::Lookup::NameForSpell(static_cast<uint32_t>(spellID));
    if (name == nullptr || *name == '\0')
        return 0;
    Game::Lua::PushString(L, name);
    return 1;
}

// `C_Spell.GetSpellLink(spellIdentifier) -> link` — the spell hyperlink string
// "|cff71d5ff|Hspell:<id>|h[<name>]|h|r", or nil if the identifier resolves to no
// spell. Built directly (matching the engine's own link format) with the
// standard spell-link color; spellID and name come from the resolved spell.
int __cdecl Script_C_Spell_GetSpellLink(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1,
        "Usage: local spellLink = C_Spell.GetSpellLink(spellIdentifier [, glyphID])");
    if (spellID <= 0)
        return 0;
    const char *name = Spell::Lookup::NameForSpell(static_cast<uint32_t>(spellID));
    if (name == nullptr || *name == '\0')
        return 0;
    char link[256];
    std::snprintf(link, sizeof(link), "|cff71d5ff|Hspell:%d|h[%s]|h|r", spellID, name);
    Game::Lua::PushString(L, link);
    return 1;
}

// `C_Spell.GetSpellSubtext(spellIdentifier) -> subtext` — the spell's subtext
// line: the rank text ("Rank 4") for ranked spells, an empty string for spells
// with none, or nil if the identifier resolves to no spell. Read from the same
// Spell.dbc record as GetSpellInfo's `rank` field — client data, so it's always
// available immediately (no deferred-load nil).
int __cdecl Script_C_Spell_GetSpellSubtext(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1,
        "Usage: local subtext = C_Spell.GetSpellSubtext(spellIdentifier)");
    if (spellID <= 0)
        return 0;
    uint8_t buf[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), buf))
        return 0;
    const char *rank =
        *reinterpret_cast<const char *const *>(buf + Offsets::OFF_SPELL_RANK);
    Game::Lua::PushString(L, rank != nullptr ? rank : "");
    return 1;
}

// `C_Spell.GetSpellDescription(spellIdentifier) -> description` — the spell's
// description with all "$"-macro tokens ($s1 damage values, $d durations,
// conditionals, description variables) expanded to final display text — the
// same line the spell tooltip shows. Empty string for spells with no
// description; nil if the identifier resolves to no spell. Formatted through
// the engine's own spell-text formatter (see FUN_SPELL_FORMAT_TEXT), so values
// match the tooltip exactly. Always available immediately (no deferred-load
// nil).
using FormatSpellText_t = void(__cdecl *)(const uint8_t *record, char *out,
                                          uint32_t outSize, int isPet, float scale,
                                          const char *varsOverride, int useTooltipText,
                                          int p8, int p9);

int __cdecl Script_C_Spell_GetSpellDescription(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1,
        "Usage: local description = C_Spell.GetSpellDescription(spellIdentifier)");
    if (spellID <= 0)
        return 0;
    uint8_t buf[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), buf))
        return 0;
    const char *raw =
        *reinterpret_cast<const char *const *>(buf + Offsets::OFF_SPELL_DESCRIPTION);
    if (raw == nullptr || *raw == '\0') {
        // No description — mirror the tooltip builder, which skips the
        // formatter entirely for an empty source string.
        Game::Lua::PushString(L, "");
        return 1;
    }
    char text[0x800];
    reinterpret_cast<FormatSpellText_t>(
        static_cast<uintptr_t>(Offsets::FUN_SPELL_FORMAT_TEXT))(
        buf, text, sizeof(text), 0, 0.0f, nullptr, 0, 1, 0);
    Game::Lua::PushString(L, text);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellInfo",
                                     &Script_C_Spell_GetSpellInfo);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellName",
                                     &Script_C_Spell_GetSpellName);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellLink",
                                     &Script_C_Spell_GetSpellLink);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellSubtext",
                                     &Script_C_Spell_GetSpellSubtext);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellDescription",
                                     &Script_C_Spell_GetSpellDescription);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::Info
