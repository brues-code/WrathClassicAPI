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

// `UI_SCALE_CHANGED` (no payload) — as the 3.80.2 client fires it. Ported from
// ClassicAPI's src/ui/Scale.cpp.
//
// 3.80.2 fires it from one function (0x14169C3E0), after
// UPDATE_FLOATING_CHAT_WINDOWS and DISPLAY_SIZE_CHANGED, on every apply of the
// interface scale to UIParent (the uiScale and useUiScale cvars, a resolution
// change, a window resize), whether or not the scale changed, and at the end
// of CGGameUI::Initialize, at login and every reload.
//
// 3.3.5 applies the scale in CGGameUI::SetUIScale and ScaleToScreenSize, and
// each fires UPDATE_FLOATING_CHAT_WINDOWS right after, while UIParent exists;
// nothing else fires that event (see EVENT_UPDATE_FLOATING_CHAT_WINDOWS). So
// the event follows it. A resize (HandleDisplaySizeChanged) fires
// DISPLAY_SIZE_CHANGED after its apply when it fits the scale to the window;
// there the event waits for the handler to finish, so it comes after
// DISPLAY_SIZE_CHANGED as in 3.80.2. 3.3.5 fires DISPLAY_SIZE_CHANGED only on
// that path, and that stays as it is.
//
// The login / reload fire goes right before PLAYER_LOGIN, which fires once per
// interface after the addons have loaded; 3.3.5 applies no scale then.
//
// As in 3.80.2, Lua's UIParent:SetScale() fires nothing.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"

#include <cstdarg>

namespace UI::Scale {

namespace {

constexpr const char *kName = "UI_SCALE_CHANGED";
const Event::Custom::AutoReserve _reserve{kName};

bool g_inResize = false; // inside HandleDisplaySizeChanged
bool g_pending = false;  // applied during it

void Fire() { Event::Custom::Fire(Event::Custom::Lookup(kName), ""); }

void AfterScaleApplied(const char *, va_list) {
    if (g_inResize)
        g_pending = true;
    else
        Fire();
}

using HandleDisplaySizeChanged_t = int(__cdecl *)(const void *sizeEvent);
HandleDisplaySizeChanged_t g_original = nullptr;

int __cdecl HandleDisplaySizeChanged_h(const void *sizeEvent) {
    g_inResize = true;
    const int result = g_original(sizeEvent);
    g_inResize = false;
    if (g_pending) {
        g_pending = false;
        Fire();
    }
    return result;
}

const Game::HookAutoRegister _hook{Offsets::FUN_GAMEUI_HANDLE_DISPLAY_SIZE_CHANGED,
                                   reinterpret_cast<void *>(&HandleDisplaySizeChanged_h),
                                   reinterpret_cast<void **>(&g_original)};
const Event::SignalHook::AutoObserveAfter _applied{Offsets::EVENT_UPDATE_FLOATING_CHAT_WINDOWS,
                                                   &AfterScaleApplied};
const Event::SignalHook::AutoObserve _login{Offsets::EVENT_PLAYER_LOGIN, &Fire};

} // namespace

} // namespace UI::Scale
