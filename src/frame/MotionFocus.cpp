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

// The motion focus as a list, as 3.80 has it: `SetPropagateMouseMotion`,
// `CanPropagateMouseMotion`, `IsMouseMotionFocus`, `GetMouseFoci` and the
// "Motion" half of the `propagateMouseInput` / `propagateMouseInputMask` XML
// attributes. Ported from ClassicAPI's frame/MotionFocus.cpp.
//
// The motion walk goes over the mouse lists top first and takes the first
// frame under the cursor, then keeps going while the last frame taken
// propagates motion: the next frame taken is the next one under the cursor,
// not the parent. Every frame in the list has the focus. A frame that stays in
// the list across a change gets neither OnLeave nor OnEnter; the frames that
// drop out leave, then the frames that join enter, each top first.
// m_mouseFocus holds the list's first frame, so GetMouseFocus, the press
// target and the world pick see what they always saw.
//
// The hook takes over CSimpleTop::OnMouseMove and does all it does (Offsets.h
// has the steps), with the list in place of the one frame; without frames
// that propagate, the list is the engine's one frame. The walk passes over a
// frame whose motion is off (Frame::MouseInput).
//
// CSimpleTop::UnregisterForEvent takes a frame out of the mouse lists (hidden,
// mouse turned off): the hook takes it out of the list too. The engine leaves
// m_mouseFocus with OnLeave(false); any other frame of the list leaves the
// same way here. m_mouseFocus passes to the next frame of the list, and the
// focus is picked again, since frames under the removed one may now be
// reached.

#include "frame/MotionFocus.h"

#include "Game.h"
#include "Offsets.h"
#include "frame/Lifetime.h"
#include "frame/Methods.h"
#include "frame/MouseInput.h"
#include "frame/Protection.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

namespace Frame::MotionFocus {

namespace {

using MouseInput::MouseEvent;

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

uint8_t *Top() { return At<uint8_t *>(nullptr, Offsets::VAR_SIMPLE_TOP); }

void *&Focus(uint8_t *top) { return At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_FOCUS); }

uint32_t &Flags(const void *frame) { return At<uint32_t>(frame, Offsets::OFF_FRAME_FLAGS); }
bool Has(const void *frame, uint32_t flag) { return (Flags(frame) & flag) != 0; }
void SetFlag(void *frame, uint32_t flag, bool on) {
    if (on)
        Flags(frame) |= flag;
    else
        Flags(frame) &= ~flag;
}

bool Propagates(const void *frame) {
    return Has(frame, Offsets::FRAME_FLAG_PROPAGATE_MOTION) &&
           !Has(frame, Offsets::FRAME_FLAG_MOTION_NEVER_PROPAGATE);
}

// The motion focus, top first; its first frame is m_mouseFocus.
std::vector<void *> g_foci;

bool Contains(const std::vector<void *> &list, const void *frame) {
    return std::find(list.begin(), list.end(), frame) != list.end();
}

// The leave and enter lists of each change in progress: a frame destroyed
// meanwhile is not notified, and one taken out of the mouse lists before its
// enter neither enters nor leaves.
std::vector<std::vector<void *> *> g_leaving;
std::vector<std::vector<void *> *> g_entering;

struct Pending {
    Pending(std::vector<std::vector<void *> *> &lists, std::vector<void *> *list) : lists(lists) {
        lists.push_back(list);
    }
    ~Pending() { lists.pop_back(); }
    std::vector<std::vector<void *> *> &lists;
};

// Clears the frame from the lists; true when it was in one.
bool Drop(std::vector<std::vector<void *> *> &lists, void *frame) {
    bool found = false;
    for (std::vector<void *> *list : lists)
        for (void *&f : *list)
            if (f == frame) {
                f = nullptr;
                found = true;
            }
    return found;
}

void Enter(void *frame, int motion) {
    using Enter_t = void(__fastcall *)(void *frame, void *edx, int motion);
    At<Enter_t>(At<const void *>(frame, 0), Offsets::VTBL_FRAME_ON_ENTER)(frame, nullptr, motion);
}

void Leave(void *frame, int motion, int removal) {
    using Leave_t = void(__fastcall *)(void *frame, void *edx, int motion, int removal);
    At<Leave_t>(At<const void *>(frame, 0), Offsets::VTBL_FRAME_ON_LEAVE)(frame, nullptr, motion, removal);
}

// Makes `list` the motion focus. The new state is in place before any script
// runs; then the frames that drop out leave and the frames that join enter.
void Commit(uint8_t *top, std::vector<void *> list, int motion) {
    std::vector<void *> left;
    std::vector<void *> entered;
    for (void *f : g_foci)
        if (!Contains(list, f))
            left.push_back(f);
    for (void *f : list)
        if (!Contains(g_foci, f))
            entered.push_back(f);
    g_foci = std::move(list);
    Focus(top) = First();

    const Pending leaving(g_leaving, &left);
    const Pending entering(g_entering, &entered);
    for (void *f : left)
        if (f != nullptr)
            Leave(f, motion, 0);
    for (void *f : entered)
        if (f != nullptr)
            Enter(f, motion);
}

// The frames under the cursor that take motion, top first, one at a time.
// The index lives in the queue's own cursor, as the engine's walk keeps it,
// so a frame a script takes out meanwhile does not throw it off.
class Walk {
  public:
    Walk(uint8_t *top, const MouseEvent &evt) : top_(top), evt_(evt) {}

    void *Next() {
        for (; strata_ >= 0; --strata_, started_ = false) {
            uint8_t *queue = top_ + Offsets::OFF_SIMPLE_TOP_EVENT_QUEUES +
                             (Offsets::SIMPLE_EVENT_MOUSE * Offsets::FRAME_STRATA_COUNT + strata_) *
                                 Offsets::EVENT_QUEUE_STRIDE;
            uint32_t &cursor = At<uint32_t>(queue, Offsets::OFF_EVENT_QUEUE_CURSOR);
            if (!started_) {
                cursor = 0;
                started_ = true;
            }
            while (cursor < At<uint32_t>(queue, Offsets::OFF_EVENT_QUEUE_COUNT)) {
                void *const *priorities = At<void *const *>(queue, Offsets::OFF_EVENT_QUEUE_DATA);
                void *frame = At<void *>(priorities[cursor++], 0);
                if (MouseInput::MotionEnabled(frame) && MouseInput::Track(frame, evt_) != 0)
                    return frame;
            }
        }
        return nullptr;
    }

  private:
    uint8_t *top_;
    const MouseEvent &evt_;
    int strata_ = Offsets::FRAME_STRATA_COUNT - 1;
    bool started_ = false;
};

// The hook does all the original does; the trampoline is never called.
using Handler_t = int(__cdecl *)(const void *eventData, void *top);
Handler_t g_origMove = nullptr;

// CSimpleTop::OnMouseMove, with the list. 0 when the UI took the move.
int __cdecl OnMouseMove_h(const void *eventData, void *topArg) {
    auto *top = static_cast<uint8_t *>(topArg);
    using Callback_t = int(__cdecl *)(const MouseEvent *evt);
    const auto callback = At<Callback_t>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_MOVE_CALLBACK);
    const MouseEvent evt(eventData, Offsets::EVENT_MOUSE_MOVE);
    uint8_t *const position = top + Offsets::OFF_SIMPLE_TOP_MOUSE_DATA;
    const int motion = eventData != position ? 1 : 0;
    if (motion != 0) {
        if (At<float>(eventData, Offsets::OFF_MOUSE_DATA_X) == At<float>(position, Offsets::OFF_MOUSE_DATA_X) &&
            At<float>(eventData, Offsets::OFF_MOUSE_DATA_Y) == At<float>(position, Offsets::OFF_MOUSE_DATA_Y))
            return 0;
        At<uint32_t>(nullptr, Offsets::VAR_MOUSE_EVENT_TIME) = At<uint32_t>(eventData, Offsets::OFF_MOUSE_DATA_TIME);
        std::memcpy(position, eventData, Offsets::MOUSE_EVENT_DATA_SIZE);
    }
    if (At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOVING_FRAME) != nullptr) {
        using MoveFrame_t = void(__fastcall *)(void *top, void *edx, const MouseEvent *evt);
        const MouseEvent moving(eventData, 0xFFFFFFFFu);
        reinterpret_cast<MoveFrame_t>(Offsets::FUN_SIMPLETOP_MOVE_FRAME)(top, nullptr, &moving);
        return 0;
    }
    if (callback != nullptr && callback(&evt) != 0)
        return 0;
    if (void *capture = At<void *>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_CAPTURE))
        MouseInput::Track(capture, evt); // its drag test
    std::vector<void *> list;
    Walk walk(top, evt);
    for (void *frame = walk.Next(); frame != nullptr; frame = walk.Next()) {
        list.push_back(frame);
        if (!Propagates(frame))
            break;
    }
    const bool taken = !list.empty();
    Commit(top, std::move(list), motion);
    MouseInput::TrackPressed(evt);
    return taken ? 0 : 1;
}

const Game::HookAutoRegister _moveHook{Offsets::FUN_SIMPLETOP_ON_MOUSE_MOVE, reinterpret_cast<void *>(&OnMouseMove_h),
                                       reinterpret_cast<void **>(&g_origMove)};

using Unregister_t = void(__fastcall *)(void *top, void *edx, void *frame, int type, int reposition);
Unregister_t g_origUnregister = nullptr;

void __fastcall Unregister_h(void *topArg, void *edx, void *frame, int type, int reposition) {
    const auto it = std::find(g_foci.begin(), g_foci.end(), frame);
    if (type != Offsets::SIMPLE_EVENT_MOUSE || reposition != 0 || it == g_foci.end()) {
        g_origUnregister(topArg, edx, frame, type, reposition);
        return;
    }
    auto *top = static_cast<uint8_t *>(topArg);
    const bool engineLeaves = Focus(top) == frame;
    g_foci.erase(it);
    const bool entering = Drop(g_entering, frame);
    g_origUnregister(topArg, edx, frame, type, reposition);
    if (engineLeaves) { // the engine cleared m_mouseFocus, asked for a re-pick and left it
        Focus(top) = First();
        return;
    }
    At<int32_t>(top, Offsets::OFF_SIMPLE_TOP_CHECK_FOCUS) = 1;
    if (!entering && At<int32_t>(frame, Offsets::OFF_FRAME_OBJECT_STATE) != Offsets::FRAME_OBJECT_STATE_DESTROYING)
        Leave(frame, 0, 1);
}

const Game::HookAutoRegister _unregisterHook{Offsets::FUN_SIMPLETOP_UNREGISTER_FOR_EVENT,
                                             reinterpret_cast<void *>(&Unregister_h),
                                             reinterpret_cast<void **>(&g_origUnregister)};

void OnFrameDestroyed(void *frame) {
    Drop(g_leaving, frame);
    Drop(g_entering, frame);
    const auto it = std::find(g_foci.begin(), g_foci.end(), frame);
    if (it == g_foci.end())
        return;
    g_foci.erase(it);
    if (uint8_t *top = Top(); top != nullptr && Focus(top) == frame) {
        Focus(top) = First();
        At<int32_t>(top, Offsets::OFF_SIMPLE_TOP_CHECK_FOCUS) = 1;
    }
}

const Frame::Lifetime::OnDestroyed _destroyed{&OnFrameDestroyed};

bool Word(const char *value, const char *a, const char *b) {
    return value != nullptr && (_stricmp(value, a) == 0 || _stricmp(value, b) == 0);
}

// `propagateMouseInput="Motion"` (or "Both") propagates motion;
// `propagateMouseInputMask` with the same values keeps it from propagating.
// Frame::MouseInput reads the click half.
void OnFrameNode(void *frame, const void *node, void * /*status*/) {
    if (Word(Xml::Attr(node, "propagateMouseInput"), "Motion", "Both"))
        SetFlag(frame, Offsets::FRAME_FLAG_PROPAGATE_MOTION, true);
    if (Word(Xml::Attr(node, "propagateMouseInputMask"), "Motion", "Both"))
        SetFlag(frame, Offsets::FRAME_FLAG_MOTION_NEVER_PROPAGATE, true);
}

const Xml::FrameLoad::AutoSubscribe _xml{&OnFrameNode};

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
}

// The argument is required. The focus changes at the next pick.
int __cdecl Script_SetPropagateMouseMotion(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    if (Game::Lua::Type(L, 2) <= Game::Lua::TYPE_NIL) {
        Game::Lua::Error(L, "Usage: self:SetPropagateMouseMotion(propagate)");
        return 0;
    }
    if (Frame::Protection::Allowed(frame))
        SetFlag(frame, Offsets::FRAME_FLAG_PROPAGATE_MOTION, Game::Lua::ToBoolean(L, 2) != 0);
    return 0;
}

int __cdecl Script_CanPropagateMouseMotion(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, Propagates(frame));
    return 1;
}

int __cdecl Script_IsMouseMotionFocus(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, Contains(g_foci, frame));
    return 1;
}

// The frames that take mouse motion at the cursor, top first.
int __cdecl Script_GetMouseFoci(void *L) {
    const std::vector<void *> foci = g_foci;
    Game::Lua::CreateTable(L, static_cast<int>(foci.size()), 0);
    for (size_t i = 0; i < foci.size(); ++i) {
        UI::FrameObject::Push(L, foci[i]);
        Game::Lua::RawSetI(L, -2, static_cast<int>(i + 1));
    }
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetPropagateMouseMotion", &Script_SetPropagateMouseMotion},
    {"CanPropagateMouseMotion", &Script_CanPropagateMouseMotion},
    {"IsMouseMotionFocus", &Script_IsMouseMotionFocus},
};

const Frame::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

void RegisterLuaFunctions() { Game::Lua::RegisterGlobalFunction("GetMouseFoci", &Script_GetMouseFoci); }

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

void *First() { return g_foci.empty() ? nullptr : g_foci.front(); }

} // namespace Frame::MotionFocus
