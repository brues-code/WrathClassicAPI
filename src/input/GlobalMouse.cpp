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

// `GLOBAL_MOUSE_DOWN(button)` / `GLOBAL_MOUSE_UP(button)` — as the 3.80.2
// client fires them.
//
// 3.80.2 fires them from the UI root's input-bus handlers, CSimpleTop's
// OnMouseDown (0x140563690) and OnMouseUp (0x140563920); the payload is the
// button's name (0x140597950, the names OnClick gets).
//   - DOWN, first thing, before the world filter and any frame's press: every
//     press the root sees fires it, on a frame, on the world, in mouse-look.
//   - UP, last, after every pressed frame's OnMouseUp. A press list per
//     button records who took the press: the frames, or the world frame when
//     the world filter (0x14169B130) took it in mouse-look. A release with a
//     list fires. One with an empty list goes to the filter, and fires unless
//     the filter takes it, which it does for any release in mouse-look. And a
//     release that ends a move or size a press started (a title region) fires
//     nothing.
// A click that never reaches the root (the loading screen, the console) fires
// neither.
//
// 3.3.5's CSimpleTop handlers (FUN_SIMPLETOP_ON_MOUSE_DOWN / _UP) have the
// same steps and the same filter (CGGameUI::FilterMouseDown), but one mouse
// capture in place of the lists, and its filter records nothing. So:
//   - a release with the capture set is a release with a list;
//   - with none, the filter runs; a release it does not take returns 1, so a
//     0 means it took it. Then UP fires only when this button's press went to
//     the filter in mouse-look, which a list would have recorded.

#include "input/GlobalMouse.h"

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "input/MouseButton.h"

#include <cstdint>

namespace Input::GlobalMouse {

namespace {

constexpr const char *kDown = "GLOBAL_MOUSE_DOWN";
constexpr const char *kUp = "GLOBAL_MOUSE_UP";
const Event::Custom::AutoReserve _reserveDown{kDown};
const Event::Custom::AutoReserve _reserveUp{kUp};

// The buttons whose press went to the world filter in mouse-look.
uint32_t g_mouselookPresses = 0;

template <typename T> T At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<const T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

uint32_t Button(const void *eventData) { return At<uint32_t>(eventData, Offsets::OFF_MOUSE_DATA_BUTTON); }
bool Captured(const void *top) { return At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_CAPTURE) != nullptr; }

void FireButton(const char *event, uint32_t button) {
    Event::Custom::Fire(Event::Custom::Lookup(event), "%s", MouseButton::Name(button));
}

} // namespace

void Press(const void *eventData, const void *top) {
    const uint32_t button = Button(eventData);
    FireButton(kDown, button);
    if (!Captured(top) && At<uint32_t>(eventData, Offsets::OFF_MOUSE_DATA_MODE) == Offsets::MOUSE_MODE_RELATIVE)
        g_mouselookPresses |= button;
    else
        g_mouselookPresses &= ~button;
}

Release::Release(const void *eventData, const void *top)
    : button_(Button(eventData)), endsMove_(false), captured_(Captured(top)),
      mouselookPress_((g_mouselookPresses & button_) != 0) {
    g_mouselookPresses &= ~button_;
    const int32_t reason = At<int32_t>(top, Offsets::OFF_SIMPLE_TOP_MOVE_RESIZE_REASON);
    endsMove_ = reason == Offsets::MOVE_RESIZE_REASON_LAYOUT || reason == Offsets::MOVE_RESIZE_REASON_TITLE;
}

void Release::Fire(int result) const {
    if (endsMove_)
        return;
    if (!captured_ && result == 0 && !mouselookPress_)
        return;
    FireButton(kUp, button_);
}

} // namespace Input::GlobalMouse
