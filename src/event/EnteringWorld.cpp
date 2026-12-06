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

// `PLAYER_ENTERING_WORLD(isInitialLogin, isReloadingUi)` — the 8.0.1
// payload, backported. Ported from ClassicAPI's src/event/EnteringWorld.cpp.
//
// The engine fires PEW with no payload from CGGameUI::EnterWorld, through
// the variadic dispatcher vFrameScript_SignalEvent. Event::SignalHook, which
// owns that dispatcher's detour, fires it with the two booleans instead (`%b`,
// so they arrive as real true/false).
//
// Both flags come from the engine's own state:
//   - isReloadingUi: CGGameUI::m_currentlyReloadingUI, set for the whole
//     /reload UI rebuild that fires PEW.
//   - isInitialLogin: EnterWorld fires PLAYER_LOGIN just before PEW when
//     the UI was freshly built — a character login or a /reload — so a
//     PLAYER_LOGIN that isn't part of a reload marks a fresh login.
// A loading screen fires neither, so both are false.

#include "Offsets.h"
#include "event/SignalHook.h"

#include <cstdarg>
#include <cstdint>

namespace Event::EnteringWorld {

namespace {

// PLAYER_LOGIN fired since the last PLAYER_ENTERING_WORLD.
bool g_loginFired = false;
// The fire reads the payload during the call; nothing nests a second PEW.
int g_payload[2] = {0, 0};

void OnLogin() { g_loginFired = true; }

void Payload(const char **format, va_list *args) {
    const bool isReloadingUi =
        *reinterpret_cast<const volatile uint8_t *>(static_cast<uintptr_t>(Offsets::VAR_UI_CURRENTLY_RELOADING)) !=
        0;
    const bool isInitialLogin = g_loginFired && !isReloadingUi;
    g_loginFired = false;
    g_payload[0] = isInitialLogin ? 1 : 0;
    g_payload[1] = isReloadingUi ? 1 : 0;
    *format = "%b%b";
    *args = reinterpret_cast<va_list>(g_payload);
}

const Event::SignalHook::AutoObserve _login{Offsets::EVENT_PLAYER_LOGIN, &OnLogin};
const Event::SignalHook::AutoPayload _payload{Offsets::EVENT_PLAYER_ENTERING_WORLD, &Payload};

} // namespace

} // namespace Event::EnteringWorld
