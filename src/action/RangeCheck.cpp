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

// `C_ActionBar.EnableActionRangeCheck(actionID, enable)` and
// `ACTION_RANGE_CHECK_UPDATE(slot, isInRange, checksRange)`, ported from
// ClassicAPI's action/RangeCheck.cpp, with 3.80.2's arguments
// (WowClassicGM-China.exe 3.80.2.69496, FUN_140b1b250: actionID a luaIndex,
// enable a required bool).
//
// 3.80.2 counts the enables of each slot (SpellRangeMonitor, FUN_141ab0e00:
// +1 for enable, -1 for disable, dropped at 0) and fires when an enabled
// slot's answer changes. Here the enabled slots are checked every frame in
// the world while a frame is registered for the event, and a slot fires when
// its answer changes. The answer is IsActionInRange's (Action::Slot::InRange),
// macro unit included. As in ClassicAPI, a disable never takes a slot below
// 0, and each enable makes the slot's next check fire, changed or not:
// retail's ActionBarButtonRangeCheckFrame enables once for each button on a
// slot, and each button takes its first state from this event. A new Lua
// state (`/reload`) starts with no slot enabled.

#include "Game.h"
#include "Offsets.h"
#include "action/Slot.h"
#include "event/Custom.h"
#include "lua/Arg.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Action::RangeCheck {

namespace {

constexpr const char *kEventName = "ACTION_RANGE_CHECK_UPDATE";
const Event::Custom::AutoReserve _reserve{kEventName};

enum class State : uint8_t { NoCheck, OutOfRange, InRange };

struct Check {
    int refs = 0;
    bool pending = false; // fire on the next check, changed or not
    State last = State::NoCheck;
};

Check g_checks[Offsets::NUM_ACTION_SLOTS];

State Evaluate(uint32_t slot) {
    bool inRange = false;
    if (!Slot::InRange(slot, 0, &inRange))
        return State::NoCheck;
    return inRange ? State::InRange : State::OutOfRange;
}

void OnFrame() {
    if (*reinterpret_cast<const volatile uint8_t *>(static_cast<uintptr_t>(Offsets::VAR_IN_WORLD)) == 0)
        return;
    const int eventID = Event::Custom::Lookup(kEventName);
    if (!Event::Custom::HasListeners(eventID))
        return;
    for (uint32_t slot = 0; slot < static_cast<uint32_t>(Offsets::NUM_ACTION_SLOTS); ++slot) {
        Check &check = g_checks[slot];
        if (check.refs == 0)
            continue;
        const State state = Evaluate(slot);
        if (!check.pending && state == check.last)
            continue;
        check.pending = false;
        check.last = state;
        Event::Custom::Fire(eventID, "%d%b%b", static_cast<int>(slot + 1), state == State::InRange ? 1 : 0,
                            state != State::NoCheck ? 1 : 0);
    }
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

int __cdecl Script_EnableActionRangeCheck(void *L) {
    const char *usage = "Usage: C_ActionBar.EnableActionRangeCheck(actionID, enable)";
    uint32_t slot = 0;
    bool enable = false;
    Game::Lua::Arg::Index(L, 1, usage, slot);
    Game::Lua::Arg::Bool(L, 2, usage, enable);
    if (!Slot::Valid(slot))
        return 0;
    Check &check = g_checks[slot];
    if (enable) {
        ++check.refs;
        check.pending = true;
    } else if (check.refs > 0) {
        --check.refs;
    }
    return 0;
}

void RegisterLuaFunctions() {
    for (Check &check : g_checks)
        check = Check{};
    Game::Lua::RegisterTableFunction("C_ActionBar", "EnableActionRangeCheck", &Script_EnableActionRangeCheck);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Action::RangeCheck
