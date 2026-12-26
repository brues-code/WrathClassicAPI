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

namespace Frame::Layout {

// The engine's CRect as CLayoutFrame::GetRect writes it: y up, in layout units.
struct Rect {
    float bottom, left, top, right;
};

// The rect of a frame or a region (both keep their CLayoutFrame at the same
// offset), as Script GetRect reads it: a pending layout is resolved first,
// with the read-time flag, so a hidden object resolves too. False while the
// object has no rect.
inline bool GetResolvedRect(void *object, Rect &rect) {
    using IsDirty_t = uint32_t(__fastcall *)(void *layout);
    using Resolve_t = void(__thiscall *)(void *layout, int now);
    using GetRect_t = int(__thiscall *)(void *layout, Rect *rect);
    void *layout = static_cast<uint8_t *>(object) + Offsets::OFF_REGION_LAYOUT;
    if (reinterpret_cast<IsDirty_t>(Offsets::FUN_LAYOUT_IS_DIRTY)(layout) != 0)
        reinterpret_cast<Resolve_t>(Offsets::FUN_LAYOUT_RESOLVE)(layout, 1);
    return reinterpret_cast<GetRect_t>(Offsets::FUN_LAYOUT_GET_RECT)(layout, &rect) != 0;
}

} // namespace Frame::Layout
