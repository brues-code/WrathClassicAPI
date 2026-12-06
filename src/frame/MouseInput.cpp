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

// Mouse clicks and mouse motion as separate inputs, as 3.80 has them:
// `SetMouseClickEnabled`, `SetMouseMotionEnabled` (and `EnableMouseMotion`),
// `SetPropagateMouseClicks`, `SetPassThroughButtons`, their getters, and the
// XML attributes `enableMouseClicks`, `enableMouseMotion`,
// `propagateMouseInput`, `propagateMouseInputMask` and `passThroughButtons`.
// Ported from ClassicAPI's frame/MouseInput.cpp.
//
// Retail runs two walks over the frames under the cursor. Motion (OnEnter,
// OnLeave, GetMouseFocus) goes to the top frame whose motion is on. A press
// goes to the top frame whose clicks are on, whatever holds the motion: a
// click on a motion-only frame reaches the frame under it, and a click-only
// frame takes the press without ever taking the motion. A frame that
// propagates clicks passes the press on to the next click-enabled frame
// under the cursor; each gets the press and then the release, top first. A
// frame skips the press of a button it lets through.
//
// 3.3.5 has one mouse bit (m_enabledEventsBitmask, SIMPLE_EVENT_MOUSE), which
// puts the frame in the mouse lists. Here it means "clicks or motion"; a frame
// with one half off carries a flag of ours. EnableMouse, and every other
// path through EnableEvent / DisableEvent for the mouse, sets both halves.
// IsMouseEnabled answers 1 only when both halves are on.
//
// Motion: the focus walk asks each frame's OnLayerTrackUpdate, whose base
// answer is hooked: it is 0 for a frame whose motion is off, except for the
// capture's drag test that runs before the walk.
//
// Clicks: OnMouseDown targets the focus. While any frame uses one of these
// settings, the hook walks the mouse lists the same way for the click target
// and the frames the press propagates to, gives the engine the target as its
// focus for the call, and then presses each further frame. Without a target
// the engine sees no focus and the press reaches the world. A press while a
// button is held goes to the frames already pressed. The release goes to the
// pressed frame (the engine's), then to each further frame; each of them can
// start a drag on a mouse move, as the engine tests its pressed frame.
//
// Turning clicks off takes the frame out of the press, so it gets no
// release; turning motion off or on picks the focus again, so the frame gets
// OnLeave or OnEnter. The setters are protected, as EnableMouse is.

#include "Game.h"
#include "Offsets.h"
#include "frame/Lifetime.h"
#include "frame/Methods.h"
#include "frame/Protection.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <vector>

namespace Frame::MouseInput {

namespace {

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

uint8_t *Top() { return At<uint8_t *>(nullptr, Offsets::VAR_SIMPLE_TOP); }

uint32_t &Flags(const void *frame) { return At<uint32_t>(frame, Offsets::OFF_FRAME_FLAGS); }
bool Has(const void *frame, uint32_t flag) { return (Flags(frame) & flag) != 0; }
void SetFlag(void *frame, uint32_t flag, bool on) {
    if (on)
        Flags(frame) |= flag;
    else
        Flags(frame) &= ~flag;
}

bool MouseBit(const void *frame) {
    return (At<uint32_t>(frame, Offsets::OFF_FRAME_ENABLED_EVENTS) >> Offsets::SIMPLE_EVENT_MOUSE & 1) != 0;
}
bool ClickEnabled(const void *frame) { return MouseBit(frame) && !Has(frame, Offsets::FRAME_FLAG_CLICKS_OFF); }
bool MotionEnabled(const void *frame) { return MouseBit(frame) && !Has(frame, Offsets::FRAME_FLAG_MOTION_OFF); }
bool PropagatesClicks(const void *frame) {
    return Has(frame, Offsets::FRAME_FLAG_PROPAGATE_CLICKS) &&
           !Has(frame, Offsets::FRAME_FLAG_CLICKS_NEVER_PROPAGATE);
}

// Buttons each frame lets through (MOUSEBUTTON bits).
std::unordered_map<void *, uint32_t> g_passThrough;

uint32_t PassThrough(void *frame) {
    const auto it = g_passThrough.find(frame);
    return it != g_passThrough.end() ? it->second : 0;
}

// Frames using any of these settings; the click walk runs only while > 0.
int g_users = 0;

bool User(void *frame) {
    return Has(frame, Offsets::FRAME_FLAG_CLICKS_OFF | Offsets::FRAME_FLAG_MOTION_OFF |
                          Offsets::FRAME_FLAG_PROPAGATE_CLICKS) ||
           g_passThrough.count(frame) != 0;
}

// Runs `change` on the frame's settings, keeping g_users.
template <typename Fn> void Change(void *frame, Fn &&change) {
    const bool before = User(frame);
    change();
    g_users += static_cast<int>(User(frame)) - static_cast<int>(before);
}

void Repick() {
    if (uint8_t *top = Top())
        At<int32_t>(top, Offsets::OFF_SIMPLE_TOP_CHECK_FOCUS) = 1;
}

// "LeftButton" and the rest, as StringToMouseButton (0x007DC010) reads them.
uint32_t ButtonMask(const char *name) {
    if (name == nullptr || *name == '\0')
        return 0;
    if (_stricmp(name, "LeftButton") == 0)
        return 0x1;
    if (_stricmp(name, "MiddleButton") == 0)
        return 0x2;
    if (_stricmp(name, "RightButton") == 0)
        return 0x4;
    if (_strnicmp(name, "Button", 6) == 0) {
        char *end = nullptr;
        const long n = std::strtol(name + 6, &end, 10);
        if (end != name + 6 && *end == '\0' && n >= 4 && n <= 31)
            return 0x8u << (n - 4);
    }
    return 0;
}

// "LeftButton, RightButton".
uint32_t ButtonList(const char *list) {
    uint32_t mask = 0;
    Xml::ForEachName(list, [&](const char *name) { mask |= ButtonMask(name); });
    return mask;
}

// ---- the press ----------------------------------------------------------------------------

// A CMouseEvent the frame slots read, built as the handlers build theirs: the
// engine's fill puts the position in DDC, as the hit tests read it.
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

uint32_t Button(const void *eventData) { return At<uint32_t>(eventData, Offsets::OFF_MOUSE_DATA_BUTTON); }
uint32_t ButtonsDown(const void *eventData) {
    return At<uint32_t>(eventData, Offsets::OFF_MOUSE_DATA_BUTTONS_DOWN);
}

using Track_t = int(__fastcall *)(void *frame, void *edx, const MouseEvent *evt);
using Button_t = int(__fastcall *)(void *frame, void *edx, const MouseEvent *evt, const char *button);

int Track(void *frame, const MouseEvent &evt) {
    const void *vtable = At<const void *>(frame, 0);
    return At<Track_t>(vtable, Offsets::VTBL_FRAME_ON_LAYER_TRACK_UPDATE)(frame, nullptr, &evt);
}

// The frames past the first a held press went to.
std::vector<void *> g_extras;

// > 0 while the click walk runs: its hit tests answer for frames whose motion
// is off too.
int g_clickWalk = 0;

// The top click-enabled frame under the cursor that does not let `button`
// through, then the next ones while the last one taken propagates clicks.
std::vector<void *> ClickTargets(uint8_t *top, const MouseEvent &evt, uint32_t button) {
    std::vector<void *> out;
    ++g_clickWalk;
    for (int strata = Offsets::FRAME_STRATA_COUNT - 1; strata >= 0; --strata) {
        const uint8_t *queue = top + Offsets::OFF_SIMPLE_TOP_EVENT_QUEUES +
                               (Offsets::SIMPLE_EVENT_MOUSE * Offsets::FRAME_STRATA_COUNT + strata) *
                                   Offsets::EVENT_QUEUE_STRIDE;
        const uint32_t count = At<uint32_t>(queue, Offsets::OFF_EVENT_QUEUE_COUNT);
        void *const *priorities = At<void *const *>(queue, Offsets::OFF_EVENT_QUEUE_DATA);
        for (uint32_t i = 0; i < count; ++i) {
            void *frame = At<void *>(priorities[i], 0);
            if (!ClickEnabled(frame) || (PassThrough(frame) & button) != 0 || Track(frame, evt) == 0)
                continue;
            out.push_back(frame);
            if (!PropagatesClicks(frame)) {
                --g_clickWalk;
                return out;
            }
        }
    }
    --g_clickWalk;
    return out;
}

// Each further frame's button slot; one a script takes out is skipped.
void RunExtras(uintptr_t slot, const MouseEvent &evt) {
    const std::vector<void *> extras = g_extras;
    for (void *frame : extras) {
        if (std::find(g_extras.begin(), g_extras.end(), frame) == g_extras.end())
            continue;
        const void *vtable = At<const void *>(frame, 0);
        At<Button_t>(vtable, slot)(frame, nullptr, &evt, nullptr);
    }
}

void Forget(void *frame) { g_extras.erase(std::remove(g_extras.begin(), g_extras.end(), frame), g_extras.end()); }

using Handler_t = int(__cdecl *)(const void *eventData, void *top);
Handler_t g_origDown = nullptr;
Handler_t g_origUp = nullptr;
Handler_t g_origMove = nullptr;

int __cdecl OnMouseDown_h(const void *eventData, void *topArg) {
    auto *top = static_cast<uint8_t *>(topArg);
    if (g_users == 0 && g_extras.empty())
        return g_origDown(eventData, top);
    const MouseEvent evt(eventData, Offsets::EVENT_MOUSE_DOWN);
    if (At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_CAPTURE) != nullptr) {
        const int result = g_origDown(eventData, top);
        RunExtras(Offsets::VTBL_FRAME_ON_LAYER_MOUSE_DOWN, evt);
        return result;
    }
    const std::vector<void *> targets = ClickTargets(top, evt, Button(eventData));
    void *const target = targets.empty() ? nullptr : targets.front();
    void *&focus = At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_FOCUS);
    void *const saved = focus;
    focus = target;
    const int result = g_origDown(eventData, top);
    // The motion focus back, unless the engine changed it during the press or
    // a script took the frame out of the mouse lists (hid it, turned its mouse
    // off); then the next update picks the focus again.
    if (focus == target) {
        const bool listed = saved != nullptr && At<uint32_t>(saved, Offsets::OFF_FRAME_IS_VISIBLE) != 0 &&
                            MotionEnabled(saved);
        focus = listed ? saved : nullptr;
        if (focus != saved)
            Repick();
    }
    g_extras.clear();
    if (target != nullptr && At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_CAPTURE) == target) {
        g_extras.assign(targets.begin() + 1, targets.end());
        RunExtras(Offsets::VTBL_FRAME_ON_LAYER_MOUSE_DOWN, evt);
    }
    return result;
}

int __cdecl OnMouseUp_h(const void *eventData, void *top) {
    const int result = g_origUp(eventData, top);
    if (!g_extras.empty()) {
        RunExtras(Offsets::VTBL_FRAME_ON_LAYER_MOUSE_UP, MouseEvent(eventData, Offsets::EVENT_MOUSE_UP));
        if (ButtonsDown(eventData) == 0)
            g_extras.clear();
    }
    return result;
}

// While the focus walk runs: > 0, and the capture whose drag test comes first.
int g_move = 0;
void *g_moveProbe = nullptr;

int __cdecl OnMouseMove_h(const void *eventData, void *topArg) {
    if (g_users == 0 && g_extras.empty())
        return g_origMove(eventData, topArg);
    auto *top = static_cast<uint8_t *>(topArg);
    void *const savedProbe = g_moveProbe;
    g_moveProbe = At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_CAPTURE);
    ++g_move;
    const int result = g_origMove(eventData, top);
    --g_move;
    g_moveProbe = savedProbe;
    if (!g_extras.empty()) {
        const MouseEvent evt(eventData, Offsets::EVENT_MOUSE_MOVE);
        const std::vector<void *> extras = g_extras;
        for (void *frame : extras)
            if (std::find(g_extras.begin(), g_extras.end(), frame) != g_extras.end())
                Track(frame, evt);
    }
    return result;
}

const Game::HookAutoRegister _downHook{Offsets::FUN_SIMPLETOP_ON_MOUSE_DOWN, reinterpret_cast<void *>(&OnMouseDown_h),
                                       reinterpret_cast<void **>(&g_origDown)};
const Game::HookAutoRegister _upHook{Offsets::FUN_SIMPLETOP_ON_MOUSE_UP, reinterpret_cast<void *>(&OnMouseUp_h),
                                     reinterpret_cast<void **>(&g_origUp)};
const Game::HookAutoRegister _moveHook{Offsets::FUN_SIMPLETOP_ON_MOUSE_MOVE, reinterpret_cast<void *>(&OnMouseMove_h),
                                       reinterpret_cast<void **>(&g_origMove)};

Track_t g_origTrack = nullptr;

int __fastcall Track_h(void *frame, void *edx, const MouseEvent *evt) {
    const int hit = g_origTrack(frame, edx, evt);
    if (hit == 0 || g_move == 0 || g_clickWalk != 0 || !Has(frame, Offsets::FRAME_FLAG_MOTION_OFF))
        return hit;
    if (frame == g_moveProbe) { // the capture's drag test, before the walk
        g_moveProbe = nullptr;
        return hit;
    }
    return 0;
}

const Game::HookAutoRegister _trackHook{Offsets::FUN_SIMPLEFRAME_ON_LAYER_TRACK_UPDATE,
                                        reinterpret_cast<void *>(&Track_h),
                                        reinterpret_cast<void **>(&g_origTrack)};

// ---- the halves ---------------------------------------------------------------------------

// EnableMouse and every other change of the mouse bit set both halves.
void ResetHalves(void *frame) {
    if (!Has(frame, Offsets::FRAME_FLAG_CLICKS_OFF | Offsets::FRAME_FLAG_MOTION_OFF))
        return;
    Change(frame, [&] { SetFlag(frame, Offsets::FRAME_FLAG_CLICKS_OFF | Offsets::FRAME_FLAG_MOTION_OFF, false); });
    Repick();
}

using EnableEvent_t = void(__fastcall *)(void *frame, void *edx, int type, int priority);
using DisableEvent_t = void(__fastcall *)(void *frame, void *edx, int type);
EnableEvent_t g_origEnableEvent = nullptr;
DisableEvent_t g_origDisableEvent = nullptr;

void __fastcall EnableEvent_h(void *frame, void *edx, int type, int priority) {
    if (type == Offsets::SIMPLE_EVENT_MOUSE)
        ResetHalves(frame);
    g_origEnableEvent(frame, edx, type, priority);
}

void __fastcall DisableEvent_h(void *frame, void *edx, int type) {
    if (type == Offsets::SIMPLE_EVENT_MOUSE)
        ResetHalves(frame);
    g_origDisableEvent(frame, edx, type);
}

const Game::HookAutoRegister _enableHook{Offsets::FUN_SIMPLEFRAME_ENABLE_EVENT,
                                         reinterpret_cast<void *>(&EnableEvent_h),
                                         reinterpret_cast<void **>(&g_origEnableEvent)};
const Game::HookAutoRegister _disableHook{Offsets::FUN_SIMPLEFRAME_DISABLE_EVENT,
                                          reinterpret_cast<void *>(&DisableEvent_h),
                                          reinterpret_cast<void **>(&g_origDisableEvent)};

// Takes the frame out of the press in progress: it gets no release.
void CancelPress(void *frame) {
    Forget(frame);
    if (uint8_t *top = Top()) {
        void *&capture = At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_CAPTURE);
        if (capture == frame)
            capture = nullptr;
    }
}

void SetHalves(void *frame, bool click, bool motion) {
    const bool wasClick = ClickEnabled(frame);
    const bool wasMotion = MotionEnabled(frame);
    const bool bit = click || motion;
    if (bit != MouseBit(frame)) {
        if (bit)
            reinterpret_cast<EnableEvent_t>(Offsets::FUN_SIMPLEFRAME_ENABLE_EVENT)(frame, nullptr,
                                                                                Offsets::SIMPLE_EVENT_MOUSE, -1);
        else
            reinterpret_cast<DisableEvent_t>(Offsets::FUN_SIMPLEFRAME_DISABLE_EVENT)(frame, nullptr,
                                                                                  Offsets::SIMPLE_EVENT_MOUSE);
    }
    Change(frame, [&] {
        SetFlag(frame, Offsets::FRAME_FLAG_CLICKS_OFF, bit && !click);
        SetFlag(frame, Offsets::FRAME_FLAG_MOTION_OFF, bit && !motion);
    });
    if (wasClick && !click)
        CancelPress(frame);
    if (MotionEnabled(frame) != wasMotion)
        Repick();
}

void SetPassThrough(void *frame, uint32_t mask) {
    Change(frame, [&] {
        if (mask != 0)
            g_passThrough[frame] = mask;
        else
            g_passThrough.erase(frame);
    });
}

void OnFrameDestroyed(void *frame) {
    if (User(frame))
        --g_users;
    g_passThrough.erase(frame);
    Forget(frame);
}

const Frame::Lifetime::OnDestroyed _destroyed{&OnFrameDestroyed};

bool Word(const char *value, const char *a, const char *b) {
    return value != nullptr && (_stricmp(value, a) == 0 || _stricmp(value, b) == 0);
}

// `enableMouseClicks="true"` and `enableMouseMotion="true"` add their half;
// `enableMouse="true"`, which the engine has applied by now, holds both.
// `propagateMouseInput="Clicks"` (or "Both") propagates clicks;
// `propagateMouseInputMask` with the same values keeps them from
// propagating. `passThroughButtons="LeftButton, RightButton"`.
void OnFrameNode(void *frame, const void *node, void * /*status*/) {
    using StringToBool_t = int(__cdecl *)(const char *);
    const auto toBool = reinterpret_cast<StringToBool_t>(Offsets::FUN_STRING_TO_BOOL);
    const char *clicks = Xml::Attr(node, "enableMouseClicks");
    const char *motion = Xml::Attr(node, "enableMouseMotion");
    const bool addClick = clicks != nullptr && toBool(clicks) != 0;
    const bool addMotion = motion != nullptr && toBool(motion) != 0;
    if (addClick || addMotion)
        SetHalves(frame, addClick || ClickEnabled(frame), addMotion || MotionEnabled(frame));
    if (Word(Xml::Attr(node, "propagateMouseInput"), "Clicks", "Both"))
        Change(frame, [&] { SetFlag(frame, Offsets::FRAME_FLAG_PROPAGATE_CLICKS, true); });
    if (Word(Xml::Attr(node, "propagateMouseInputMask"), "Clicks", "Both"))
        SetFlag(frame, Offsets::FRAME_FLAG_CLICKS_NEVER_PROPAGATE, true);
    if (const char *buttons = Xml::Attr(node, "passThroughButtons"))
        SetPassThrough(frame, ButtonList(buttons));
}

const Xml::FrameLoad::AutoSubscribe _xml{&OnFrameNode};

// ---- the methods --------------------------------------------------------------------------

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
}

// 3.80 reads a missing flag as false.
bool Flag(void *L) { return Game::Lua::ToBoolean(L, 2) != 0; }

int __cdecl Script_IsMouseEnabled(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    if (ClickEnabled(frame) && MotionEnabled(frame))
        Game::Lua::PushNumber(L, 1.0);
    else
        Game::Lua::PushNil(L);
    return 1;
}

int __cdecl Script_SetMouseClickEnabled(void *L) {
    void *frame = Self(L);
    if (frame != nullptr && Frame::Protection::Allowed(frame))
        SetHalves(frame, Flag(L), MotionEnabled(frame));
    return 0;
}

int __cdecl Script_SetMouseMotionEnabled(void *L) {
    void *frame = Self(L);
    if (frame != nullptr && Frame::Protection::Allowed(frame))
        SetHalves(frame, ClickEnabled(frame), Flag(L));
    return 0;
}

int __cdecl Script_IsMouseClickEnabled(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, ClickEnabled(frame));
    return 1;
}

int __cdecl Script_IsMouseMotionEnabled(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, MotionEnabled(frame));
    return 1;
}

int __cdecl Script_SetPropagateMouseClicks(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    if (Game::Lua::Type(L, 2) <= Game::Lua::TYPE_NIL) {
        Game::Lua::Error(L, "Usage: self:SetPropagateMouseClicks(propagate)");
        return 0;
    }
    if (Frame::Protection::Allowed(frame)) {
        const bool on = Flag(L);
        Change(frame, [&] { SetFlag(frame, Offsets::FRAME_FLAG_PROPAGATE_CLICKS, on); });
    }
    return 0;
}

int __cdecl Script_CanPropagateMouseClicks(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, PropagatesClicks(frame));
    return 1;
}

// Replaces the list; no names clears it. A name that is not a button adds
// nothing; an argument that is not a string raises the usage error.
int __cdecl Script_SetPassThroughButtons(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    uint32_t mask = 0;
    const int top = Game::Lua::GetTop(L);
    for (int i = 2; i <= top; ++i) {
        if (Game::Lua::Type(L, i) != Game::Lua::TYPE_STRING) {
            Game::Lua::Error(L, "Usage: self:SetPassThroughButtons(buttons)");
            return 0;
        }
        mask |= ButtonMask(Game::Lua::ToString(L, i));
    }
    if (Frame::Protection::Allowed(frame))
        SetPassThrough(frame, mask);
    return 0;
}

const Frame::Methods::Entry kMethods[] = {
    {"IsMouseEnabled", &Script_IsMouseEnabled},
    {"SetMouseClickEnabled", &Script_SetMouseClickEnabled},
    {"SetMouseMotionEnabled", &Script_SetMouseMotionEnabled},
    {"EnableMouseMotion", &Script_SetMouseMotionEnabled},
    {"IsMouseClickEnabled", &Script_IsMouseClickEnabled},
    {"IsMouseMotionEnabled", &Script_IsMouseMotionEnabled},
    {"SetPropagateMouseClicks", &Script_SetPropagateMouseClicks},
    {"CanPropagateMouseClicks", &Script_CanPropagateMouseClicks},
    {"SetPassThroughButtons", &Script_SetPassThroughButtons},
};

const Frame::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace Frame::MouseInput
