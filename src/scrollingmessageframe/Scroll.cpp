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

// The 3.80.2 ScrollingMessageFrame scroll and fade methods: `GetScrollOffset`,
// `GetMaxScrollRange`, `ScrollByAmount`, `GetNumVisibleLines`,
// `GetPagingScrollAmount`, `ResetAllFadeTimes`, and `SetInsertMode` with the
// SCROLLING_MESSAGE_FRAME_INSERT_MODE_* numbers.
//
// 3.80.2's offset (Blizzard_SharedXML/ScrollingMessageFrame.lua) counts the
// lines the frame is scrolled up from the newest message, 0 at the bottom, up
// to GetMaxScrollRange() = max(GetNumMessages() - 1, 0), where the oldest
// message is the bottom line. The engine keeps the same offset as the ring
// distance from the newest record to the bottom one (Ring::ScrollOffset). Its
// GetCurrentScroll takes that distance modulo the count, which is wrong for a
// ring that is not full and has wrapped (as RemoveMessagesByAccessID leaves a
// full one), so GetScrollOffset reads the distance itself.
//
// 3.80.2's ScrollUp and ScrollDown are ScrollByAmount(1) and (-1). The engine
// has two scroll families: ScrollUp and PageUp stop once the oldest message is
// on screen (its top flag), and ScrollToTop and SetScrollOffset go on to the
// oldest record, where that message sits alone on the bottom line under empty
// space. Moving the offset straight to the clamped target would scroll a chat
// wheel built on ScrollByAmount into that space, so ScrollByAmount steps the
// engine's ScrollUp / ScrollDown, as its PageUp does, up to the target. The
// target still bounds the steps: a hidden frame never lays out, so its ScrollUp
// never finds the top. Each step shows the faded lines again; an amount that
// takes no step does that through RefreshMessages, as 3.80.2's
// ResetAllFadeTimes after its SetScrollOffset.

#include "Game.h"
#include "Offsets.h"
#include "scrollingmessageframe/Callbacks.h"
#include "scrollingmessageframe/Methods.h"
#include "scrollingmessageframe/Ring.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <iterator>

namespace ScrollingMessageFrame::Scroll {

namespace {

using namespace ScrollingMessageFrame::Ring;

using Step_t = int(__fastcall *)(void *smf, void *);
using Smf_t = void(__fastcall *)(void *smf, void *);
using SetInsertMode_t = void(__fastcall *)(void *smf, void *, int mode);
using SStrCmpI_t = int(__stdcall *)(const char *, const char *, uint32_t);

constexpr int kInsertModeTop = 1;    // SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP
constexpr int kInsertModeBottom = 2; // SCROLLING_MESSAGE_FRAME_INSERT_MODE_BOTTOM
constexpr int kEngineInsertAtTop = 0;
constexpr int kEngineInsertAtBottom = 1;

// One step of the engine's ScrollUp / ScrollDown; false at their end.
bool StepUp(void *smf) { return reinterpret_cast<Step_t>(Offsets::FUN_SMF_SCROLL_UP)(smf, nullptr) != 0; }
bool StepDown(void *smf) { return reinterpret_cast<Step_t>(Offsets::FUN_SMF_SCROLL_DOWN)(smf, nullptr) != 0; }

// The engine's RefreshMessages: each shown line at full alpha, its fade from
// the start.
void RefreshMessages(void *smf) { reinterpret_cast<Smf_t>(Offsets::FUN_SMF_REFRESH_MESSAGES)(smf, nullptr); }

int MaxScrollRange(void *smf) { return Count(smf) > 1 ? Count(smf) - 1 : 0; }

int __cdecl Script_GetScrollOffset(void *L) {
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    Game::Lua::PushNumber(L, ScrollOffset(smf));
    return 1;
}

int __cdecl Script_GetMaxScrollRange(void *L) {
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    Game::Lua::PushNumber(L, MaxScrollRange(smf));
    return 1;
}

// `ScrollByAmount(amount)`, 3.80.2's: the offset plus `amount`, clamped to
// 0..GetMaxScrollRange() (NaN to 0), reached in steps of the engine's
// ScrollUp / ScrollDown.
int __cdecl Script_ScrollByAmount(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (!IsNumber(L, 2)) {
        Error(L, "Usage: %s:ScrollByAmount(amount)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const int offset = ScrollOffset(smf);
    const double wanted = offset + ToNumber(L, 2);
    const int max = MaxScrollRange(smf);
    const int target = wanted >= 0 ? (wanted < max ? static_cast<int>(wanted) : max) : 0;
    int steps = target - offset;
    const Callbacks::ScrollBatch batch{smf};
    if (steps == 0)
        RefreshMessages(smf);
    while (steps > 0 && StepUp(smf))
        --steps;
    while (steps < 0 && StepDown(smf))
        ++steps;
    return 0;
}

// `GetNumVisibleLines()`, 3.80.2's: the lines the last layout placed.
int __cdecl Script_GetNumVisibleLines(void *L) {
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    Game::Lua::PushNumber(L, NumDisplayed(smf));
    return 1;
}

// `GetPagingScrollAmount()`, 3.80.2's: one line less than a page, at least 1.
int __cdecl Script_GetPagingScrollAmount(void *L) {
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    const int lines = NumDisplayed(smf) - 1;
    Game::Lua::PushNumber(L, lines > 1 ? lines : 1);
    return 1;
}

// `ResetAllFadeTimes()`, 3.80.2's: the lines show at full alpha and start
// their fade again.
int __cdecl Script_ResetAllFadeTimes(void *L) {
    void *smf = Self(L);
    if (smf != nullptr)
        RefreshMessages(smf);
    return 0;
}

// `SetInsertMode(mode)`: the engine's (0x00973B10) with "TOP" or "BOTTOM" in
// any case, and also SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP (1) or _BOTTOM
// (2). A number is checked first, because lua_isstring is true for it, and
// the engine would read it as the text "1" or "2".
int __cdecl Script_SetInsertMode(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    const auto setMode = reinterpret_cast<SetInsertMode_t>(Offsets::FUN_SMF_SET_INSERT_MODE);
    if (Type(L, 2) == TYPE_NUMBER) {
        const double mode = ToNumber(L, 2);
        if (mode == kInsertModeTop || mode == kInsertModeBottom) {
            setMode(smf, nullptr, mode == kInsertModeTop ? kEngineInsertAtTop : kEngineInsertAtBottom);
            return 0;
        }
    }
    if (IsString(L, 2)) {
        const auto compare = reinterpret_cast<SStrCmpI_t>(Offsets::FUN_SSTR_CMP_I);
        const char *mode = ToString(L, 2);
        if (compare(mode, "TOP", Offsets::STORM_MAX_STR) == 0) {
            setMode(smf, nullptr, kEngineInsertAtTop);
            return 0;
        }
        if (compare(mode, "BOTTOM", Offsets::STORM_MAX_STR) == 0) {
            setMode(smf, nullptr, kEngineInsertAtBottom);
            return 0;
        }
    }
    Error(L, "Usage: %s:SetInsertMode(\"TOP\" or \"BOTTOM\")", UI::FrameObject::DisplayName(smf));
    return 0;
}

const Frame::Methods::Entry kMethods[] = {
    {"GetScrollOffset", &Script_GetScrollOffset},
    {"GetMaxScrollRange", &Script_GetMaxScrollRange},
    {"ScrollByAmount", &Script_ScrollByAmount},
    {"GetNumVisibleLines", &Script_GetNumVisibleLines},
    {"GetPagingScrollAmount", &Script_GetPagingScrollAmount},
    {"ResetAllFadeTimes", &Script_ResetAllFadeTimes},
    {"SetInsertMode", &Script_SetInsertMode},
};

const ScrollingMessageFrame::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

void RegisterLuaFunctions() {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    Game::Lua::SetGlobalNumber(L, "SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP", kInsertModeTop);
    Game::Lua::SetGlobalNumber(L, "SCROLLING_MESSAGE_FRAME_INSERT_MODE_BOTTOM", kInsertModeBottom);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace ScrollingMessageFrame::Scroll
