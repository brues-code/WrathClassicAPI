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

// `ACTION_USABLE_CHANGED(changes)`, as 3.80.2 fires it (WowClassicGM-China.exe
// 3.80.2.69496, its usable refresh FUN_14175e860): the slots whose usable /
// lacking-resources pair the refresh changed, as ActionUsableState tables
// { slot, usable, noMana }, where usable is usable and not lacking resources,
// and noMana is usable and lacking resources. It fires before
// ACTIONBAR_UPDATE_USABLE, which 3.80.2 queues to the end of the frame.
//
// 3.3.5's two refreshes (Offsets.h, FUN_ACTIONBAR_UPDATE_USABLE[_POWER])
// store the changed pairs and then fire ACTIONBAR_UPDATE_USABLE when any
// changed. Each is hooked to keep the pairs it starts from; the observer of
// ACTIONBAR_UPDATE_USABLE, which runs before that event's handlers, compares
// them with the stored pairs and fires this event with the differences.

#include "Game.h"
#include "Offsets.h"
#include "action/Slot.h"
#include "event/Custom.h"
#include "event/SignalHook.h"

#include <cstdint>

namespace Action::UsableChanged {

namespace {

constexpr const char *kEventName = "ACTION_USABLE_CHANGED";
const Event::Custom::AutoReserve _reserve{kEventName};

struct Pair {
    bool usable;
    bool noMana;
};

Pair g_before[Offsets::NUM_ACTION_SLOTS];
bool g_refreshing = false;

void Snapshot() {
    for (uint32_t slot = 0; slot < static_cast<uint32_t>(Offsets::NUM_ACTION_SLOTS); ++slot)
        g_before[slot] = {Slot::CachedUsable(slot), Slot::CachedNoMana(slot)};
}

void PushState(void *L, uint32_t slot, bool usable, bool noMana) {
    Game::Lua::CreateTable(L, 0, 3);
    Game::Lua::SetFieldNumber(L, "slot", static_cast<double>(slot + 1));
    Game::Lua::SetFieldBool(L, "usable", usable && !noMana);
    Game::Lua::SetFieldBool(L, "noMana", usable && noMana);
}

void OnUpdateUsable() {
    if (!g_refreshing)
        return;
    g_refreshing = false; // the handlers below may run another refresh
    const int eventID = Event::Custom::Lookup(kEventName);
    void *L = Game::Lua::State();
    if (!Event::Custom::HasListeners(eventID) || L == nullptr)
        return;
    Game::Lua::NewTable(L);
    int count = 0;
    for (uint32_t slot = 0; slot < static_cast<uint32_t>(Offsets::NUM_ACTION_SLOTS); ++slot) {
        const bool usable = Slot::CachedUsable(slot);
        const bool noMana = Slot::CachedNoMana(slot);
        if (usable == g_before[slot].usable && noMana == g_before[slot].noMana)
            continue;
        PushState(L, slot, usable, noMana);
        Game::Lua::RawSetI(L, -2, ++count);
    }
    Event::Custom::FireStack(eventID, L, 1);
}

using Refresh_t = void(__cdecl *)();

Refresh_t UpdateUsable_o = nullptr;
void __cdecl UpdateUsable_h() {
    Snapshot();
    g_refreshing = true;
    UpdateUsable_o();
    g_refreshing = false;
}

Refresh_t UpdateUsablePower_o = nullptr;
void __cdecl UpdateUsablePower_h() {
    Snapshot();
    g_refreshing = true;
    UpdateUsablePower_o();
    g_refreshing = false;
}

const Game::HookAutoRegister _hookUsable{Offsets::FUN_ACTIONBAR_UPDATE_USABLE,
                                         reinterpret_cast<void *>(&UpdateUsable_h),
                                         reinterpret_cast<void **>(&UpdateUsable_o)};
const Game::HookAutoRegister _hookUsablePower{Offsets::FUN_ACTIONBAR_UPDATE_USABLE_POWER,
                                              reinterpret_cast<void *>(&UpdateUsablePower_h),
                                              reinterpret_cast<void **>(&UpdateUsablePower_o)};
const Event::SignalHook::AutoObserve _observe{Offsets::EVENT_ACTIONBAR_UPDATE_USABLE, &OnUpdateUsable};

} // namespace

} // namespace Action::UsableChanged
