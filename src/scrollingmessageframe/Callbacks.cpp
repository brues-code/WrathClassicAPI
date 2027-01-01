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

// The 3.80.2 ScrollingMessageFrame callbacks: `AddOnDisplayRefreshedCallback`
// and `SetOnScrollChangedCallback` / `GetOnScrollChangedCallback`.
//
// 3.80.2's mixin (Blizzard_SharedXML/ScrollingMessageFrame.lua) marks its
// display dirty on each change (a message, a scroll, a colour, a clear, the
// line limit, a fade reset) and refreshes in its OnPostUpdate, then runs the
// display-refreshed callbacks in the order they were added, each under the
// error handler (secureexecuterange), and clears the mark. So they run once
// per update of a shown frame that changed, and a change a callback makes (a
// scroll bar setting the offset) does not run them again.
//
// The engine makes those changes in five functions, each hooked here to mark
// the frame: the layout (ScrollMessages; every scroll, resize, font change and
// the add at the bottom), AddMessage (a message added while scrolled up moves
// the offset and the range and lays nothing out), RefreshMessages (the fade
// reset), Clear and SetMaxLines. BackFillMessage marks the frame itself when it
// lays nothing out. The callbacks run after the frame's own update
// (OnLayerUpdate: the OnUpdate script, then the fade), where 3.80.2's
// OnPostUpdate runs.
//
// 3.80.2 calls the scroll-changed callback as callback(frame, offset) from its
// SetScrollOffset, whenever the offset changes; every scroll goes through it,
// and AddMessage while scrolled up scrolls up one line to keep the view. The
// engine moves the offset in the same five functions, so each compares the
// offset with the last one the callback saw, at once. A scroll the engine
// makes in steps (PageUp, PageDown, ScrollByAmount) holds the callback until
// its last step (ScrollBatch), so it runs once, with the final offset. The engine's layout runs
// on showing a frame and on resizes, where no Lua caller could take an error,
// so the callback runs under the error handler; an error in 3.80.2's goes to
// the caller of SetScrollOffset.
//
// The callbacks live in the Lua registry (Store.h). The C++ side keeps, for
// each frame that has one, whether a refresh is pending and the offset last
// seen, so frames without callbacks cost one empty-map test.

#include "scrollingmessageframe/Callbacks.h"

#include "Game.h"
#include "Offsets.h"
#include "scrollingmessageframe/Methods.h"
#include "scrollingmessageframe/Ring.h"
#include "scrollingmessageframe/Store.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <iterator>
#include <unordered_map>

namespace ScrollingMessageFrame::Callbacks {

namespace {

using namespace ScrollingMessageFrame::Ring;

constexpr const char *kStoreKey = "WrathClassicAPI.ScrollingMessageFrame.callbacks";

struct FrameState {
    bool refreshed = false;     // has display-refreshed callbacks
    bool dirty = false;         // their run is pending
    bool scrollChanged = false; // has a scroll-changed callback
    int lastOffset = 0;         // the offset that callback last saw
    int batches = 0;            // live ScrollBatch guards: the callback waits
};

// Frames with a callback. Keyed by frame address, so it is emptied whenever a
// new Lua state starts (ForgetFrames): the frames of the old one are gone.
std::unordered_map<void *, FrameState> g_frames;

FrameState *Find(void *smf) {
    if (g_frames.empty())
        return nullptr;
    const auto it = g_frames.find(smf);
    return it == g_frames.end() ? nullptr : &it->second;
}

// Pushes the frame's Lua object and its callback table (nil when it has
// none); returns the object's stack slot.
int PushFrameAndTable(void *L, void *smf) {
    UI::FrameObject::Push(L, smf);
    const int frame = Game::Lua::GetTop(L);
    Store::PushFrameTable(L, kStoreKey, frame, false);
    return frame;
}

// callback(frame) for each display-refreshed callback, in order, each under
// the engine's error handler.
void RunRefreshed(void *smf) {
    using namespace Game::Lua;
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    const int top = GetTop(L);
    CheckStack(L, 8);
    const int frame = PushFrameAndTable(L, smf);
    if (Type(L, -1) == TYPE_TABLE) {
        GetField(L, -1, "refreshed");
        const int list = GetTop(L);
        if (Type(L, list) == TYPE_TABLE) {
            for (int i = 1;; ++i) {
                CheckStack(L, 3);
                const int errfunc = PushErrorHandler(L);
                RawGetI(L, list, i);
                if (Type(L, -1) == TYPE_NIL)
                    break;
                PushValue(L, frame);
                PCall(L, 1, 0, errfunc);
                SetTop(L, list);
            }
        }
    }
    SetTop(L, top);
}

// callback(frame, offset) when the offset moved since the callback last saw it.
void CheckScroll(void *smf) {
    using namespace Game::Lua;
    FrameState *state = Find(smf);
    if (state == nullptr || !state->scrollChanged || state->batches > 0)
        return;
    const int offset = ScrollOffset(smf);
    if (offset == state->lastOffset)
        return;
    state->lastOffset = offset;
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    const int top = GetTop(L);
    CheckStack(L, 8);
    const int frame = PushFrameAndTable(L, smf);
    const int table = GetTop(L);
    if (Type(L, table) == TYPE_TABLE) {
        const int errfunc = PushErrorHandler(L);
        GetField(L, table, "scrollChanged");
        if (Type(L, -1) == TYPE_FUNCTION) {
            PushValue(L, frame);
            PushNumber(L, offset);
            PCall(L, 2, 0, errfunc);
        }
    }
    SetTop(L, top);
}

void Changed(void *smf) {
    MarkDisplayDirty(smf);
    CheckScroll(smf);
}

// ---- The engine's display changes -------------------------------------------------

using ScrollMessages_t = void(__fastcall *)(void *smf, void *, int scroll);
using AddMessage_t = void(__fastcall *)(void *smf, void *, const char *text, const uint32_t *color, int typeID,
                                        int addToTop, int accessID, int extraData);
using Smf_t = void(__fastcall *)(void *smf, void *);
using SetMaxLines_t = void(__fastcall *)(void *smf, void *, int maxLines);
using OnLayerUpdate_t = void(__fastcall *)(void *smf, void *, float elapsed);

ScrollMessages_t g_scrollMessages = nullptr;
AddMessage_t g_addMessage = nullptr;
Smf_t g_refreshMessages = nullptr;
Smf_t g_clear = nullptr;
SetMaxLines_t g_setMaxLines = nullptr;
OnLayerUpdate_t g_onLayerUpdate = nullptr;
Smf_t g_pageUp = nullptr;
Smf_t g_pageDown = nullptr;

void __fastcall ScrollMessages_h(void *smf, void *edx, int scroll) {
    g_scrollMessages(smf, edx, scroll);
    Changed(smf);
}

void __fastcall AddMessage_h(void *smf, void *edx, const char *text, const uint32_t *color, int typeID, int addToTop,
                             int accessID, int extraData) {
    g_addMessage(smf, edx, text, color, typeID, addToTop, accessID, extraData);
    Changed(smf);
}

void __fastcall RefreshMessages_h(void *smf, void *edx) {
    g_refreshMessages(smf, edx);
    MarkDisplayDirty(smf);
}

void __fastcall Clear_h(void *smf, void *edx) {
    const bool had = Count(smf) > 0;
    g_clear(smf, edx);
    if (had)
        MarkDisplayDirty(smf);
    CheckScroll(smf);
}

void __fastcall SetMaxLines_h(void *smf, void *edx, int maxLines) {
    g_setMaxLines(smf, edx, maxLines);
    Changed(smf);
}

// PageUp / PageDown step ScrollUp / ScrollDown a page, then one line back;
// 3.80.2's is one SetScrollOffset, so one callback.
void __fastcall PageUp_h(void *smf, void *edx) {
    const ScrollBatch batch{smf};
    g_pageUp(smf, edx);
}

void __fastcall PageDown_h(void *smf, void *edx) {
    const ScrollBatch batch{smf};
    g_pageDown(smf, edx);
}

void __fastcall OnLayerUpdate_h(void *smf, void *edx, float elapsed) {
    g_onLayerUpdate(smf, edx, elapsed);
    const FrameState *state = Find(smf);
    if (state == nullptr || !state->dirty)
        return;
    RunRefreshed(smf);
    if (FrameState *again = Find(smf)) // a callback can add frames to the map
        again->dirty = false;
}

const Game::HookAutoRegister _scrollMessagesHook{Offsets::FUN_SMF_SCROLL_MESSAGES,
                                                 reinterpret_cast<void *>(&ScrollMessages_h),
                                                 reinterpret_cast<void **>(&g_scrollMessages)};
const Game::HookAutoRegister _addMessageHook{Offsets::FUN_SMF_ADD_MESSAGE, reinterpret_cast<void *>(&AddMessage_h),
                                             reinterpret_cast<void **>(&g_addMessage)};
const Game::HookAutoRegister _refreshMessagesHook{Offsets::FUN_SMF_REFRESH_MESSAGES,
                                                  reinterpret_cast<void *>(&RefreshMessages_h),
                                                  reinterpret_cast<void **>(&g_refreshMessages)};
const Game::HookAutoRegister _clearHook{Offsets::FUN_SMF_CLEAR, reinterpret_cast<void *>(&Clear_h),
                                        reinterpret_cast<void **>(&g_clear)};
const Game::HookAutoRegister _setMaxLinesHook{Offsets::FUN_SMF_SET_MAX_LINES, reinterpret_cast<void *>(&SetMaxLines_h),
                                              reinterpret_cast<void **>(&g_setMaxLines)};
const Game::HookAutoRegister _pageUpHook{Offsets::FUN_SMF_PAGE_UP, reinterpret_cast<void *>(&PageUp_h),
                                          reinterpret_cast<void **>(&g_pageUp)};
const Game::HookAutoRegister _pageDownHook{Offsets::FUN_SMF_PAGE_DOWN, reinterpret_cast<void *>(&PageDown_h),
                                           reinterpret_cast<void **>(&g_pageDown)};
const Game::HookAutoRegister _onLayerUpdateHook{Offsets::FUN_SMF_ON_LAYER_UPDATE,
                                                reinterpret_cast<void *>(&OnLayerUpdate_h),
                                                reinterpret_cast<void **>(&g_onLayerUpdate)};

// ---- The methods -------------------------------------------------------------------

// `AddOnDisplayRefreshedCallback(callback)`, 3.80.2's: appends `callback` to
// the frame's list. There is no way to remove one, as in 3.80.2.
int __cdecl Script_AddOnDisplayRefreshedCallback(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (Type(L, 2) != TYPE_FUNCTION) {
        Error(L, "Usage: %s:AddOnDisplayRefreshedCallback(callback)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    Store::PushFrameTable(L, kStoreKey, 1, true);
    const int table = GetTop(L);
    GetField(L, table, "refreshed");
    if (Type(L, -1) != TYPE_TABLE) {
        SetTop(L, table);
        NewTable(L);
        PushValue(L, -1);
        SetField(L, table, "refreshed");
    }
    const int list = GetTop(L);
    PushValue(L, 2);
    RawSetI(L, list, static_cast<int>(ObjLen(L, list)) + 1);
    SetTop(L, table - 1);
    g_frames[smf].refreshed = true;
    return 0;
}

// `SetOnScrollChangedCallback(callback)`, 3.80.2's: callback(frame, offset)
// each time the scroll offset changes; nil removes it.
int __cdecl Script_SetOnScrollChangedCallback(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    const int type = Type(L, 2);
    if (type != TYPE_FUNCTION && type != TYPE_NIL && type != TYPE_NONE) {
        Error(L, "Usage: %s:SetOnScrollChangedCallback(callback)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    Store::PushFrameTable(L, kStoreKey, 1, true);
    if (type == TYPE_FUNCTION)
        PushValue(L, 2);
    else
        PushNil(L);
    SetField(L, -2, "scrollChanged");
    SetTop(L, -2);
    FrameState &state = g_frames[smf];
    state.scrollChanged = type == TYPE_FUNCTION;
    state.lastOffset = ScrollOffset(smf);
    return 0;
}

int __cdecl Script_GetOnScrollChangedCallback(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    Store::PushFrameTable(L, kStoreKey, 1, false);
    if (Type(L, -1) == TYPE_TABLE) {
        GetField(L, -1, "scrollChanged");
        Remove(L, -2);
    }
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"AddOnDisplayRefreshedCallback", &Script_AddOnDisplayRefreshedCallback},
    {"SetOnScrollChangedCallback", &Script_SetOnScrollChangedCallback},
    {"GetOnScrollChangedCallback", &Script_GetOnScrollChangedCallback},
};

const ScrollingMessageFrame::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

// A new Lua state, in game or at the login screen: the old frames are gone.
void ForgetFrames() { g_frames.clear(); }

const Game::ModuleAutoRegister _inGame{&ForgetFrames};
const Game::GlueEntryAutoRegister _glue{&ForgetFrames};

} // namespace

void MarkDisplayDirty(void *smf) {
    if (FrameState *state = Find(smf); state != nullptr && state->refreshed)
        state->dirty = true;
}

ScrollBatch::ScrollBatch(void *smf) : m_smf(smf) {
    if (FrameState *state = Find(smf))
        ++state->batches;
}

ScrollBatch::~ScrollBatch() {
    FrameState *state = Find(m_smf);
    if (state == nullptr || state->batches == 0 || --state->batches > 0)
        return;
    CheckScroll(m_smf);
}

} // namespace ScrollingMessageFrame::Callbacks
