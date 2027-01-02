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

// `ENCHANT_SPELL_SELECTED` and `UPDATE_SPELL_TARGET_ITEM_CONTEXT` — as the
// Forever client (1.60.1.70938) fires them. 3.80.2 registers both and fires
// neither. ClassicAPI has the same events (src/spell/TargetItem.cpp), polled.
//
// Forever:
//   - its world frame's per-frame update (0x141C774C0) fires
//     ENCHANT_SPELL_SELECTED when the spell waiting for a target has an
//     enchant effect (0x141EFDF40: 53, 54, 156, 301 or 360) and is not the
//     spell it last fired for. That memory resets whenever the waiting spell
//     changes, none included, so each use fires once. It runs while the cvar
//     spellContextBasedCursorEnabled is on (its default); the cvar also
//     switches spell cursors this client does not have.
//   - its cast-end handler (0x141EE8B20; a bound, cancelled or failed cast)
//     fires UPDATE_SPELL_TARGET_ITEM_CONTEXT when the cast that ended is the
//     one waiting for a target, right after it clears that state and resets
//     the cursor. For any such spell, not only an enchant.
//
// 3.3.5 holds the waiting spell at VAR_SPELL_TARGETING_CAST, and every clear
// of it is followed at once by FUN_INPUT_CONTROL_UPDATE_MOUSE_MODE, as its
// start is. A post-hook there fires the update when the spell it saw waiting
// is gone. The frame tick fires the selection, and keeps that sight in step
// across the one clear without the call (Spell_C_Initialize, at login).
// 3.3.5's effects 53, 54 and 156 are Forever's; 301 and 360 do not exist.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "spell/Lookup.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Spell::ItemContext {

namespace {

constexpr const char *kSelected = "ENCHANT_SPELL_SELECTED";
constexpr const char *kContext = "UPDATE_SPELL_TARGET_ITEM_CONTEXT";
const Event::Custom::AutoReserve _reserveSelected{kSelected};
const Event::Custom::AutoReserve _reserveContext{kContext};

const void *WaitingCast() {
    return *reinterpret_cast<const void *const *>(static_cast<uintptr_t>(Offsets::VAR_SPELL_TARGETING_CAST));
}

uint32_t WaitingSpell() {
    const void *cast = WaitingCast();
    return cast != nullptr ? *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(cast) +
                                                                 Offsets::OFF_PENDING_CAST_SPELL_ID)
                           : 0;
}

bool Enchants(uint32_t spellID) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(spellID, record))
        return false;
    for (int i = 0; i < 3; ++i) {
        const int32_t effect = *reinterpret_cast<const int32_t *>(record + Offsets::OFF_SPELL_EFFECT + i * 4);
        if (effect == Offsets::SPELL_EFFECT_ENCHANT_ITEM || effect == Offsets::SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY ||
            effect == Offsets::SPELL_EFFECT_ENCHANT_ITEM_PRISMATIC)
            return true;
    }
    return false;
}

void Fire(const char *name) { Event::Custom::Fire(Event::Custom::Lookup(name), ""); }

// Whether a spell was waiting for a target when last looked at.
bool g_waiting = false;

using UpdateMouseMode_t = void(__fastcall *)(void *input, void *edx, int force);
UpdateMouseMode_t g_original = nullptr;

void __fastcall UpdateMouseMode_h(void *input, void *edx, int force) {
    g_original(input, edx, force);
    const bool waiting = WaitingCast() != nullptr;
    const bool ended = g_waiting && !waiting;
    g_waiting = waiting;
    if (ended)
        Fire(kContext);
}

const Game::HookAutoRegister _hook{Offsets::FUN_INPUT_CONTROL_UPDATE_MOUSE_MODE,
                                   reinterpret_cast<void *>(&UpdateMouseMode_h),
                                   reinterpret_cast<void **>(&g_original)};

// The spell last seen waiting, 0 for none.
uint32_t g_waitingSpell = 0;

void OnFrame() {
    const uint32_t spellID = WaitingSpell();
    g_waiting = WaitingCast() != nullptr;
    if (spellID == g_waitingSpell)
        return;
    g_waitingSpell = spellID;
    if (spellID != 0 && Enchants(spellID))
        Fire(kSelected);
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

} // namespace

} // namespace Spell::ItemContext
