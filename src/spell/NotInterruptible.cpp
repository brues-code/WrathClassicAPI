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

// The notInterruptible UnitCastingInfo and UnitChannelInfo return, for every
// unit.
//
// The engine keeps the answer as a flag on the unit
// (FUN_UNIT_IS_CAST_NOT_INTERRUPTIBLE reads it) and works it out
// (FUN_UNIT_PROCESS_CAST_NOT_INTERRUPTIBLE) only for the target, the focus and
// arena opponents. Any other unit keeps whatever the flag last held: usually
// false, or an old true from when it was last the target. Here the engine's
// own check runs for every unit at the moments the engine runs it for the
// target:
//   - A cast or channel starts: after each of the four cast setters
//     (Offsets::FUN_UNIT_SET_UI_*), whose callers fire UNIT_SPELLCAST_START /
//     UNIT_SPELLCAST_CHANNEL_START once they return. As the flag is right from
//     the start, a unit that becomes the target (CGGameUI::Target checks
//     again) or gets a token mid-cast needs no check of its own.
//   - Its auras change mid-cast (OnAuraUpdate). As the engine does for the
//     target, only for a spell whose PreventionType is silence (for any other
//     the answer does not depend on auras), and UNIT_SPELLCAST_NOT_INTERRUPTIBLE
//     or UNIT_SPELLCAST_INTERRUPTIBLE fires, for every token naming the unit,
//     when what UnitCastingInfo reports changed. Units the engine checks again
//     itself (target, focus, arena opponents) are left to it, so the event
//     fires once. The event comes after the update's UNIT_AURA; the engine's
//     own comes before it.
// The cast checked is the one UnitCastingInfo reports, else the one
// UnitChannelInfo reports; when they report none there is nothing to check.

#include "spell/NotInterruptible.h"

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"
#include "spell/Cast.h"

#include <cstdint>

namespace Spell::NotInterruptible {

namespace {

using Process_t = bool(__thiscall *)(void *unit, const uint8_t *spell);
using IsNotInterruptible_t = bool(__thiscall *)(const void *unit);
using ArenaOpponentIndex_t = int(__cdecl *)(const uint64_t *guid, uint32_t *index);
using SendUnitSignal_t = void(__cdecl *)(const uint64_t *guid, int eventID);

// The record of the spell UnitCastingInfo reports for `unit`, else of the one
// UnitChannelInfo reports; false when they report none.
bool ReportedSpell(const void *unit, uint8_t *record) {
    return Cast::Reported(unit, Cast::kCast, record) || Cast::Reported(unit, Cast::kChannel, record);
}

bool IsNotInterruptible(const void *unit) {
    return reinterpret_cast<IsNotInterruptible_t>(
        static_cast<uintptr_t>(Offsets::FUN_UNIT_IS_CAST_NOT_INTERRUPTIBLE))(unit);
}

void Process(void *unit, const uint8_t *record) {
    reinterpret_cast<Process_t>(static_cast<uintptr_t>(Offsets::FUN_UNIT_PROCESS_CAST_NOT_INTERRUPTIBLE))(unit,
                                                                                                           record);
}

// Runs the engine's check for the cast `unit` is in, if any.
void Check(void *unit) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (ReportedSpell(unit, record))
        Process(unit, record);
}

// The units whose OnAuraUpdate check the engine runs itself.
bool EngineChecks(uint64_t guid) {
    uint32_t index = 0;
    return guid == Object::ReadGlobal<uint64_t>(Offsets::VAR_TARGET_GUID) ||
           guid == Object::ReadGlobal<uint64_t>(Offsets::VAR_FOCUS_GUID) ||
           reinterpret_cast<ArenaOpponentIndex_t>(static_cast<uintptr_t>(Offsets::FUN_ARENA_OPPONENT_INDEX))(
               &guid, &index) != 0;
}

// --- cast setters ------------------------------------------------------------

using SetUICastingSpell_t = void(__fastcall *)(void *unit, void *edx, int spellID, const uint64_t *target,
                                               int castTimeMs);
using SetUIChannelSpell_t = void(__fastcall *)(void *unit, void *edx, int spellID, int durationMs);
using SetUICastingDirect_t = void(__fastcall *)(void *unit, void *edx, int spellID, const uint64_t *target,
                                                uint32_t startMs, uint32_t endMs);
using SetUIChannelDirect_t = void(__fastcall *)(void *unit, void *edx, int spellID, uint32_t startMs,
                                                uint32_t endMs);

SetUICastingSpell_t g_castingSpell = nullptr;
SetUIChannelSpell_t g_channelSpell = nullptr;
SetUICastingDirect_t g_castingDirect = nullptr;
SetUIChannelDirect_t g_channelDirect = nullptr;

void __fastcall SetUICastingSpell_h(void *unit, void *edx, int spellID, const uint64_t *target, int castTimeMs) {
    g_castingSpell(unit, edx, spellID, target, castTimeMs);
    Check(unit);
}

void __fastcall SetUIChannelSpell_h(void *unit, void *edx, int spellID, int durationMs) {
    g_channelSpell(unit, edx, spellID, durationMs);
    Check(unit);
}

void __fastcall SetUICastingDirect_h(void *unit, void *edx, int spellID, const uint64_t *target, uint32_t startMs,
                                     uint32_t endMs) {
    g_castingDirect(unit, edx, spellID, target, startMs, endMs);
    Check(unit);
}

void __fastcall SetUIChannelDirect_h(void *unit, void *edx, int spellID, uint32_t startMs, uint32_t endMs) {
    g_channelDirect(unit, edx, spellID, startMs, endMs);
    Check(unit);
}

const Game::HookAutoRegister _castingSpell{Offsets::FUN_UNIT_SET_UI_CASTING_SPELL,
                                           reinterpret_cast<void *>(&SetUICastingSpell_h),
                                           reinterpret_cast<void **>(&g_castingSpell)};
const Game::HookAutoRegister _channelSpell{Offsets::FUN_UNIT_SET_UI_CHANNEL_SPELL,
                                           reinterpret_cast<void *>(&SetUIChannelSpell_h),
                                           reinterpret_cast<void **>(&g_channelSpell)};
const Game::HookAutoRegister _castingDirect{Offsets::FUN_UNIT_SET_UI_CASTING_DIRECT,
                                            reinterpret_cast<void *>(&SetUICastingDirect_h),
                                            reinterpret_cast<void **>(&g_castingDirect)};
const Game::HookAutoRegister _channelDirect{Offsets::FUN_UNIT_SET_UI_CHANNEL_DIRECT,
                                            reinterpret_cast<void *>(&SetUIChannelDirect_h),
                                            reinterpret_cast<void **>(&g_channelDirect)};

} // namespace

void OnAuraUpdate(uint8_t *unit) {
    const uint64_t guid = Object::Guid(unit);
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!ReportedSpell(unit, record) ||
        Object::Read<int32_t>(record, Offsets::OFF_SPELL_PREVENTION_TYPE) != Offsets::SPELL_PREVENTION_TYPE_SILENCE ||
        EngineChecks(guid))
        return;
    // Compared through the reader, not with the check's return: with no
    // interrupt or silence known the check returns true and the reader false.
    const bool before = IsNotInterruptible(unit);
    Process(unit, record);
    const bool after = IsNotInterruptible(unit);
    if (after != before)
        reinterpret_cast<SendUnitSignal_t>(static_cast<uintptr_t>(Offsets::FUN_SCRIPT_SEND_UNIT_SIGNAL))(
            &guid, after ? Offsets::EVENT_UNIT_SPELLCAST_NOT_INTERRUPTIBLE : Offsets::EVENT_UNIT_SPELLCAST_INTERRUPTIBLE);
}

} // namespace Spell::NotInterruptible
