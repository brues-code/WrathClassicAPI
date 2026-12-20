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

// `button:SetEnabled([enabled])` as 3.80.2 has it (FUN_140ACBDE0, "Usage:
// self:SetEnabled([enabled])"): the button's Enable slot with the truth of
// `enabled` (none is false), after the protected-frame check, which reports the
// blocked action (ADDON_ACTION_BLOCKED) instead. That is 3.3.5's own Enable /
// Disable (Script 0x00977090 / 0x00977100) with the argument in place of 1 / 0,
// so CheckButton's override, and the OnEnable / OnDisable script the slot runs
// on a change, behave as they do for the stock methods. Ported from
// ClassicAPI's frame/SetEnabled.cpp.

#include "Game.h"
#include "Offsets.h"
#include "button/Methods.h"
#include "frame/Protection.h"
#include "ui/FrameObject.h"

#include <cstdint>

namespace Button::SetEnabled {

namespace {

int __cdecl Script_SetEnabled(void *L) {
    void *button = UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_BUTTON_OBJECT_TYPE));
    if (button == nullptr)
        return 0;
    const int enabled = Game::Lua::ToBoolean(L, 2) != 0 ? 1 : 0;
    if (!Frame::Protection::Allowed(button))
        return 0;
    using Enable_t = void(__thiscall *)(void *button, int enabled);
    const auto *vtable = *static_cast<const uintptr_t *const *>(button);
    reinterpret_cast<Enable_t>(vtable[Offsets::VTBL_BUTTON_ENABLE / sizeof(uintptr_t)])(button, enabled);
    return 0;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetEnabled", &Script_SetEnabled},
};

const Button::Methods::AutoRegister _methods{kMethods, 1};

} // namespace

} // namespace Button::SetEnabled
