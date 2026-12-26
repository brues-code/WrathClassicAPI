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

// A frame's bounds: the engine's own CSimpleFrame::GetBoundsRect (a virtual,
// 0x004913C0), and what the frame draws, measured as the 3.80.2 client
// measures a nameplate: its GetBoundsRect walk (0x140588BA0) with a filter
// (0x1405911E0) that lets through only font strings with text and textures
// with an image, and no frame's own rect.
//
// That walk is 3.3.5's GetBoundsRect with the filter: resolve a pending
// layout, add each shown region's rect, then each shown child's bounds;
// CSimpleScrollFrame's override (0x0096B9D0) leaves out the scroll child,
// whose content is drawn clipped.

#include "frame/BoundsRect.h"

#include "Offsets.h"
#include "storm/List.h"
#include "ui/FrameObject.h"

#include <cfloat>
#include <cstdint>

namespace Frame::BoundsRect {

namespace {

using Frame::Layout::Rect;

template <typename T>
T At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(object) + offset);
}

// Whether a region draws: a font string with text or a texture with an image
// (a solid colour is one).
bool HasContent(void *region) {
    if (UI::FrameObject::IsA(region, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE))) {
        const char *text = At<const char *>(region, Offsets::OFF_FONTSTRING_TEXT);
        return text != nullptr && *text != '\0';
    }
    return UI::FrameObject::IsA(region, UI::FrameObject::TypeId(Offsets::VAR_SIMPLETEXTURE_OBJECT_TYPE)) &&
           At<void *>(region, Offsets::OFF_SIMPLETEXTURE_HTEXTURE) != nullptr;
}

void Grow(Rect &rect, const Rect &own) {
    rect.left = own.left < rect.left ? own.left : rect.left;
    rect.right = own.right > rect.right ? own.right : rect.right;
    rect.bottom = own.bottom < rect.bottom ? own.bottom : rect.bottom;
    rect.top = own.top > rect.top ? own.top : rect.top;
}

void AddContent(void *frame, Rect &rect) {
    const uintptr_t link = At<uint32_t>(frame, Offsets::OFF_FRAME_REGIONS_LINK);
    for (uintptr_t node = At<uintptr_t>(frame, Offsets::OFF_FRAME_REGIONS_HEAD); Storm::IsNode(node);
         node = At<uintptr_t>(reinterpret_cast<void *>(node), link + 4)) {
        void *region = reinterpret_cast<void *>(node);
        Rect own;
        if ((At<uint8_t>(region, Offsets::OFF_REGION_SHOWN_FLAGS) & Offsets::REGION_SHOWN_BIT) != 0 &&
            HasContent(region) && Frame::Layout::GetResolvedRect(region, own))
            Grow(rect, own);
    }
    const void *scrollChild =
        UI::FrameObject::IsA(frame, UI::FrameObject::TypeId(Offsets::VAR_SCROLLFRAME_OBJECT_TYPE))
            ? At<void *>(frame, Offsets::OFF_SCROLLFRAME_SCROLL_CHILD)
            : nullptr;
    for (uintptr_t node = At<uintptr_t>(frame, Offsets::OFF_FRAME_CHILDREN_HEAD); Storm::IsNode(node);
         node = At<uintptr_t>(reinterpret_cast<void *>(node), Offsets::OFF_FRAME_CHILD_NODE_NEXT)) {
        void *child = At<void *>(reinterpret_cast<void *>(node), Offsets::OFF_FRAME_CHILD_NODE_FRAME);
        if (child != nullptr && child != scrollChild && At<uint32_t>(child, Offsets::OFF_SIMPLEFRAME_IS_SHOWN) != 0)
            AddContent(child, rect);
    }
}

} // namespace

bool Of(void *frame, Rect &rect) {
    rect = {FLT_MAX, FLT_MAX, 0.0f, 0.0f};
    using GetBoundsRect_t = bool(__thiscall *)(void *frame, Rect &rect);
    const auto *vtable = *static_cast<const uintptr_t *const *>(frame);
    return reinterpret_cast<GetBoundsRect_t>(vtable[Offsets::VTBL_FRAME_GET_BOUNDS_RECT / sizeof(uintptr_t)])(frame,
                                                                                                         rect);
}

bool OfContent(void *frame, Rect &rect) {
    rect = {FLT_MAX, FLT_MAX, 0.0f, 0.0f};
    AddContent(frame, rect);
    return rect.top > rect.bottom && rect.right > rect.left;
}

} // namespace Frame::BoundsRect
