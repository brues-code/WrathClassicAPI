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

#include <cstddef>
#include <cstdint>

// What Frame::MotionFocus, which owns the mouse move, needs of the click and
// motion halves.
namespace Frame::MouseInput {

// A CMouseEvent the frame slots read, built as the top's handlers build
// theirs: the engine's fill puts the position in DDC, as the hit tests read it.
struct MouseEvent {
    const void *vtable = reinterpret_cast<const void *>(Offsets::VTBL_MOUSE_EVENT);
    uint32_t refCount = 0;
    uint32_t id = 0;
    void *param = nullptr;
    uint8_t data[Offsets::MOUSE_EVENT_DATA_SIZE] = {};
    MouseEvent(const void *eventData, uint32_t eventId) {
        using Fill_t = MouseEvent *(__fastcall *)(MouseEvent *event, void *edx, const void *eventData);
        reinterpret_cast<Fill_t>(Offsets::FUN_MOUSE_EVENT_FILL)(this, nullptr, eventData);
        id = eventId;
    }
};
static_assert(offsetof(MouseEvent, id) == Offsets::OFF_MOUSE_EVENT_ID);
static_assert(offsetof(MouseEvent, data) == Offsets::OFF_MOUSE_EVENT_DATA);

// The frame takes mouse motion: in the mouse lists, its motion half on.
bool MotionEnabled(const void *frame);

// The frame's OnLayerTrackUpdate: its drag test, then whether the cursor is
// over it.
int Track(void *frame, const MouseEvent &evt);

// The drag test of the frames a held press propagated to, on a mouse move.
void TrackPressed(const MouseEvent &evt);

} // namespace Frame::MouseInput
