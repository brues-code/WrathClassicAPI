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

// The UI units Lua passes and the layout units (DDC) frames keep, as Script
// SetWidth / SetHeight (0x0049D480) convert one to the other on both axes:
// layout = ui * VAR_DDC_WIDTH_SCALE / (VAR_ASPECT_COMPENSATION * 1024).
namespace UI::Units {

inline float Global(uintptr_t address) { return *reinterpret_cast<const float *>(address); }

// The layout length SetWidth stores for `ui`, before the frame's scale.
inline float ToLayout(float ui) {
    return ui * Global(Offsets::VAR_DDC_WIDTH_SCALE) / (Global(Offsets::VAR_ASPECT_COMPENSATION) * 1024.0f);
}

// The UI length GetWidth returns for a stored layout length.
inline float ToUi(float layout) {
    return layout * Global(Offsets::VAR_ASPECT_COMPENSATION) * 1024.0f / Global(Offsets::VAR_DDC_WIDTH_SCALE);
}

// Whether the screen's scales are known yet: both read 0 before the first
// display setup.
inline bool Ready() {
    return Global(Offsets::VAR_DDC_WIDTH_SCALE) != 0.0f && Global(Offsets::VAR_ASPECT_COMPENSATION) != 0.0f;
}

} // namespace UI::Units
