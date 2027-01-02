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

// `ADDONS_UNLOADING(closingClient)` — as the 3.80.2 client fires it.
// ClassicAPI has the same event (src/addons/Unloading.cpp), after
// PLAYER_LOGOUT; 3.80.2 fires it before.
//
// 3.80.2's world UI unload (0x141692FD0) fires ADDONS_UNLOADING and then,
// at once, PLAYER_LOGOUT, before it saves anything. closingClient is its
// argument: the reload (0x14169F620) passes false, the world teardown
// (0x141693A90, from 0x1402096C0) passes !resumeGlue, and its logout-complete
// handler asks not to resume the glue when a /quit is logging out. So it is
// true when the client closes or a /quit finishes, false for a /reload, a
// logout and a disconnect.
//
// 3.3.5's CGGameUI::Shutdown signals PLAYER_LOGOUT at the same point, for the
// reload and the teardown alike (EVENT_PLAYER_LOGOUT), so a before-observer on
// it fires the event. The teardown is FUN_CLIENT_DESTROY_GAME; its logout
// complete always resumes the glue and quits after, on the connection's
// quit-after-logout byte, which is already set.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"

#include <cstdint>

namespace AddOns::Unloading {

namespace {

constexpr const char *kName = "ADDONS_UNLOADING";
const Event::Custom::AutoReserve _reserve{kName};

// Set while ClientDestroyGame tears the world down for a client that closes.
bool g_closing = false;

bool QuitAfterLogout() {
    const uint8_t *connection =
        *reinterpret_cast<const uint8_t *const *>(static_cast<uintptr_t>(Offsets::VAR_CLIENT_CURRENT_CONNECTION));
    return connection != nullptr && connection[Offsets::OFF_CLIENT_CONNECTION_QUIT_AFTER_LOGOUT] != 0;
}

using DestroyGame_t = void(__cdecl *)(int charSelect, int resumeGlue, int worldLogin);
DestroyGame_t g_original = nullptr;

void __cdecl DestroyGame_h(int charSelect, int resumeGlue, int worldLogin) {
    g_closing = resumeGlue == 0 || (charSelect != 0 && QuitAfterLogout());
    g_original(charSelect, resumeGlue, worldLogin);
    g_closing = false;
}

const Game::HookAutoRegister _hook{Offsets::FUN_CLIENT_DESTROY_GAME, reinterpret_cast<void *>(&DestroyGame_h),
                                   reinterpret_cast<void **>(&g_original)};

void OnLogout() { Event::Custom::Fire(Event::Custom::Lookup(kName), "%b", g_closing ? 1 : 0); }

const Event::SignalHook::AutoObserve _logout{Offsets::EVENT_PLAYER_LOGOUT, &OnLogout};

} // namespace

} // namespace AddOns::Unloading
