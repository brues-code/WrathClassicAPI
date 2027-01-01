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

// `GLOBAL_MOUSE_DOWN(button)` / `GLOBAL_MOUSE_UP(button)`. Frame::MouseInput
// owns the hooks on CSimpleTop::OnMouseDown / OnMouseUp and calls these.

namespace Input::GlobalMouse {

// First thing in OnMouseDown: fires GLOBAL_MOUSE_DOWN.
void Press(const void *eventData, const void *top);

// One release: made before the engine's OnMouseUp runs; Fire, with the
// handler's result, once every frame has had its OnMouseUp.
class Release {
public:
    Release(const void *eventData, const void *top);
    void Fire(int result) const;

private:
    uint32_t button_;
    bool endsMove_;
    bool captured_;
    bool mouselookPress_;
};

} // namespace Input::GlobalMouse
