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

#include "input/MouseButton.h"

#include "Offsets.h"

namespace Input::MouseButton {

// The parser takes the name in ESI and returns the bit in EAX.
uint32_t FromName(const char *name) {
    const uint32_t fn = Offsets::FUN_STRING_TO_MOUSE_BUTTON;
    uint32_t button;
    __asm {
        mov esi, name
        call fn
        mov button, eax
    }
    return button;
}

// The namer takes the bit in EAX and returns the name in EAX.
const char *Name(uint32_t button) {
    const uint32_t fn = Offsets::FUN_MOUSE_BUTTON_TO_STRING;
    const char *name;
    __asm {
        mov eax, button
        call fn
        mov name, eax
    }
    return name;
}

} // namespace Input::MouseButton
