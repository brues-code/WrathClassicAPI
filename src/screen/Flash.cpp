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

// `FlashClientIcon([briefly])`, as 3.80.2 has it (0x140ba0670): flashes the
// game's taskbar button when the EnableBlinkApplicationIcon cvar (default 1,
// registered as 3.80.2 registers it in FUN_140123570) is on.
//
//   - `briefly` false or omitted: flashes until the window comes to the
//     foreground, then Windows stops it.
//   - `briefly` true: three flashes, then it stops.
//
// Nothing happens when the window is already in the foreground. The window
// is read from the Gx device on every call, as the engine reads it, because
// the device recreates it.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"

#include <cstdint>

#include <windows.h>

namespace Screen::Flash {

namespace {

using DeviceWindow_t = HWND(__thiscall *)(void *device);

CVar::Handle g_enabled = nullptr;

HWND GameWindow() {
    void *device = *reinterpret_cast<void **>(Offsets::VAR_GX_DEVICE);
    if (device == nullptr)
        return nullptr;
    const auto *vtable = *reinterpret_cast<const uintptr_t *const *>(device);
    return reinterpret_cast<DeviceWindow_t>(vtable[Offsets::VTBL_GX_DEVICE_WINDOW / sizeof(uintptr_t)])(device);
}

int __cdecl Script_FlashClientIcon(void *L) {
    const bool briefly = Game::Lua::ToBoolean(L, 1) != 0;
    if (g_enabled == nullptr || CVar::Int(g_enabled) == 0)
        return 0;
    const HWND window = GameWindow();
    if (window == nullptr || window == GetForegroundWindow())
        return 0;
    FLASHWINFO info{};
    info.cbSize = sizeof(info);
    info.hwnd = window;
    info.dwFlags = briefly ? FLASHW_ALL : (FLASHW_ALL | FLASHW_TIMERNOFG);
    info.uCount = briefly ? 3 : 0;
    FlashWindowEx(&info);
    return 0;
}

void Register() {
    g_enabled = CVar::Register("EnableBlinkApplicationIcon",
                               "Allows the client to blink the application icon in the taskbar in Windows, or "
                               "bounce the application icon in the dock on macOS",
                               "1");
    Game::Lua::RegisterGlobalFunction("FlashClientIcon", &Script_FlashClientIcon);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Screen::Flash
