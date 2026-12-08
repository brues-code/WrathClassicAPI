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

// The per-spell view of C_LossOfControl: the effect that stops the player
// casting a spell, shaped as a cooldown so an action button can draw the
// loss-of-control swipe over it. Ported from ClassicAPI's
// lossofcontrol/SpellCooldown.cpp. As 3.80.2 has them:
//   C_Spell.GetSpellLossOfControlCooldownInfo(spellIdentifier)
//       -> SpellLossOfControlInfo, nil for an unknown spell
//   C_Spell.GetSpellLossOfControlCooldownDuration(spellIdentifier)
//       -> a duration object, zero when nothing blocks; nothing for an
//          unknown spell
//   C_ActionBar.GetActionLossOfControlCooldownInfo(actionID) /
//   C_ActionBar.GetActionLossOfControlCooldownDuration(actionID)
//       -> the same for the spell an action slot casts; nothing for a slot
//          outside 1..144; a pet spell is spell 0, which nothing blocks
//   GetSpellLossOfControlCooldown(spell)
//       -> start, duration; 0, 0 when nothing blocks; nothing when the
//          arguments name no spell
// and its deprecated wrappers (Deprecated_SpellScript.lua,
// Deprecated_ActionBar.lua): C_Spell.GetSpellLossOfControlCooldown,
// C_ActionBar.GetActionLossOfControlCooldown and
// GetActionLossOfControlCooldown -> start, duration of the info.
// SpellLossOfControlInfo: isActive needs a start and a duration, so an
// effect with no timer (start now, duration 0) is not active;
// shouldReplaceNormalCooldown when the effect ends after the spell's own
// cooldown, or the spell has none; modRate 1.

#include "lossofcontrol/Lockout.h"

#include "Game.h"
#include "Offsets.h"
#include "duration/Object.h"
#include "spell/Arg.h"
#include "spell/Lookup.h"
#include "time/Clock.h"

#include <cstdint>

namespace LossOfControl::SpellCooldown {

namespace {

constexpr const char kSpellInfoUsage[] =
    "Usage: local lossOfControlInfo = C_Spell.GetSpellLossOfControlCooldownInfo(spellIdentifier)";
constexpr const char kSpellDurationUsage[] =
    "Usage: local duration = C_Spell.GetSpellLossOfControlCooldownDuration(spellIdentifier)";
constexpr const char kActionInfoUsage[] =
    "Usage: local lossOfControlInfo = C_ActionBar.GetActionLossOfControlCooldownInfo(actionID)";
constexpr const char kActionDurationUsage[] =
    "Usage: local duration = C_ActionBar.GetActionLossOfControlCooldownDuration(actionID)";
constexpr const char kLegacyUsage[] = "Usage: GetSpellLossOfControlCooldown(spell)";

bool Reached(uint32_t a, uint32_t b) { return static_cast<int32_t>(a - b) >= 0; }

uint32_t Remaining(uint32_t now, uint32_t end) { return Reached(now, end) ? 0 : end - now; }

struct Block {
    bool found = false;
    uint32_t startMs = 0;
    uint32_t endMs = 0;
};

Block ForSpell(int spellID) {
    Block block;
    block.found = spellID > 0 && LockoutForSpell(spellID, &block.startMs, &block.endMs);
    return block;
}

double StartSeconds(const Block &b) { return b.found ? b.startMs * 0.001 : 0.0; }

double DurationSeconds(const Block &b) { return b.found ? (b.endMs - b.startMs) * 0.001 : 0.0; }

bool IsActive(const Block &b) { return b.found && b.startMs != 0 && b.endMs != b.startMs; }

// Whether the block outlasts the spell's own cooldown.
bool OutlastsNormalCooldown(int spellID, const Block &b) {
    if (!b.found)
        return false;
    using GetCooldown_t = bool(__cdecl *)(int spellID, int petSpell, uint32_t *duration, uint32_t *start,
                                          uint32_t *enable);
    uint32_t duration = 0, start = 0, enable = 0;
    reinterpret_cast<GetCooldown_t>(Offsets::FUN_SPELL_GET_COOLDOWN)(spellID, 0, &duration, &start, &enable);
    if (duration == 0)
        return true;
    const uint32_t now = Time::Clock::NowMs();
    return Remaining(now, b.endMs) > Remaining(now, start + duration);
}

void PushInfo(void *L, int spellID) {
    const Block b = ForSpell(spellID);
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "startTime", StartSeconds(b));
    Game::Lua::SetFieldNumber(L, "duration", DurationSeconds(b));
    Game::Lua::SetFieldNumber(L, "modRate", 1.0);
    Game::Lua::PushBool(L, IsActive(b));
    Game::Lua::SetField(L, -2, "isActive");
    Game::Lua::PushBool(L, OutlastsNormalCooldown(spellID, b));
    Game::Lua::SetField(L, -2, "shouldReplaceNormalCooldown");
}

void PushDuration(void *L, int spellID) {
    const Block b = ForSpell(spellID);
    if (IsActive(b))
        Duration::Object::PushFromMs(L, b.startMs, b.endMs);
    else
        Duration::Object::PushFromMs(L, 0, 0);
}

int PushStartAndDuration(void *L, int spellID) {
    const Block b = ForSpell(spellID);
    Game::Lua::PushNumber(L, StartSeconds(b));
    Game::Lua::PushNumber(L, DurationSeconds(b));
    return 2;
}

bool KnownSpell(int spellID) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    return spellID > 0 && Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record);
}

// The spell an action slot casts, 0 for a pet spell; false for a slot
// outside 1..NUM_ACTION_SLOTS.
bool ActionSpell(void *L, const char *usage, int &spellID) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_NUMBER) {
        Game::Lua::ArgError(L, 1, usage);
        return false;
    }
    const int slot = static_cast<int>(Game::Lua::ToNumber(L, 1));
    if (slot < 1 || slot > Offsets::NUM_ACTION_SLOTS)
        return false;
    int pet = 0;
    const int id = reinterpret_cast<int(__cdecl *)(uint32_t, int *)>(Offsets::FUN_ACTIONBAR_GET_SPELL)(
        static_cast<uint32_t>(slot - 1), &pet);
    spellID = pet != 0 ? 0 : id;
    return true;
}

int __cdecl Script_GetSpellLossOfControlCooldownInfo(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1, kSpellInfoUsage);
    if (!KnownSpell(spellID)) {
        Game::Lua::PushNil(L);
        return 1;
    }
    PushInfo(L, spellID);
    return 1;
}

int __cdecl Script_GetSpellLossOfControlCooldownDuration(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1, kSpellDurationUsage);
    if (!KnownSpell(spellID))
        return 0;
    PushDuration(L, spellID);
    return 1;
}

int __cdecl Script_C_Spell_GetSpellLossOfControlCooldown(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1, kSpellInfoUsage);
    return KnownSpell(spellID) ? PushStartAndDuration(L, spellID) : 0;
}

int __cdecl Script_GetActionLossOfControlCooldownInfo(void *L) {
    int spellID = 0;
    if (!ActionSpell(L, kActionInfoUsage, spellID))
        return 0;
    PushInfo(L, spellID);
    return 1;
}

int __cdecl Script_GetActionLossOfControlCooldownDuration(void *L) {
    int spellID = 0;
    if (!ActionSpell(L, kActionDurationUsage, spellID))
        return 0;
    PushDuration(L, spellID);
    return 1;
}

int __cdecl Script_GetActionLossOfControlCooldown(void *L) {
    int spellID = 0;
    return ActionSpell(L, kActionInfoUsage, spellID) ? PushStartAndDuration(L, spellID) : 0;
}

int __cdecl Script_GetSpellLossOfControlCooldown(void *L) {
    const int spellID = Spell::Arg::ResolveSpellOrBookSlot(L, "GetSpellLossOfControlCooldown", kLegacyUsage);
    return spellID > 0 ? PushStartAndDuration(L, spellID) : 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellLossOfControlCooldownInfo",
                                     &Script_GetSpellLossOfControlCooldownInfo);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellLossOfControlCooldownDuration",
                                     &Script_GetSpellLossOfControlCooldownDuration);
    Game::Lua::RegisterTableFunction("C_Spell", "GetSpellLossOfControlCooldown",
                                     &Script_C_Spell_GetSpellLossOfControlCooldown);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetActionLossOfControlCooldownInfo",
                                     &Script_GetActionLossOfControlCooldownInfo);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetActionLossOfControlCooldownDuration",
                                     &Script_GetActionLossOfControlCooldownDuration);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetActionLossOfControlCooldown",
                                     &Script_GetActionLossOfControlCooldown);
    Game::Lua::RegisterGlobalFunction("GetActionLossOfControlCooldown", &Script_GetActionLossOfControlCooldown);
    Game::Lua::RegisterGlobalFunction("GetSpellLossOfControlCooldown", &Script_GetSpellLossOfControlCooldown);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace LossOfControl::SpellCooldown
