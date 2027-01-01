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

#include <cstdint>

namespace Input::MouseButton {

// The engine's StringToMouseButton (FUN_STRING_TO_MOUSE_BUTTON): the button's
// bit, or 0 for a name that is no button. LeftButton 1, MiddleButton 2,
// RightButton 4, Button4..Button31 8..0x40000000; case-insensitive.
uint32_t FromName(const char *name);

// The engine's GetMouseButtonName (FUN_MOUSE_BUTTON_TO_STRING): the name of a
// button's bit, the one OnClick receives, or "UNKNOWN".
const char *Name(uint32_t button);

} // namespace Input::MouseButton
