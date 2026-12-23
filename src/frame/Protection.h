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

#pragma once

#include "Offsets.h"

#include <cstdint>

namespace Frame::Protection {

// InCombatLockdown (Script_InCombatLockdown 0x00511CC0): protected actions
// are not allowed.
inline bool InCombatLockdown() {
    const auto *top =
        *reinterpret_cast<const uint8_t *const *>(static_cast<uintptr_t>(Offsets::VAR_SIMPLE_TOP));
    return top == nullptr || *reinterpret_cast<const int *>(top + Offsets::OFF_SIMPLE_TOP_ALLOW_PROTECTED) == 0;
}

// True when the running code may change `frame` (CScriptRegion::
// ProtectedFunctionsAllowed: the frame is not protected, the code is not
// tainted, or protected actions are allowed). Otherwise reports the blocked
// action (ADDON_ACTION_BLOCKED), as the engine's protected frame methods do
// (Show, EnableMouse), and returns false.
inline bool Allowed(void *frame) {
    using CanChange_t = bool(__fastcall *)(void *region);
    if (reinterpret_cast<CanChange_t>(Offsets::FUN_REGION_CAN_CHANGE_PROTECTED_STATE)(frame))
        return true;
    const auto *top =
        *reinterpret_cast<const uint8_t *const *>(static_cast<uintptr_t>(Offsets::VAR_SIMPLE_TOP));
    using Blocked_t = void(__cdecl *)(void *frame);
    const auto blocked = *reinterpret_cast<const Blocked_t *>(top + Offsets::OFF_SIMPLE_TOP_ACTION_BLOCKED);
    if (blocked != nullptr)
        blocked(frame);
    return false;
}

} // namespace Frame::Protection
