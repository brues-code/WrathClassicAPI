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

// `C_Timer.After` / `NewTimer` / `NewTicker` as the 3.80.2 client has them
// (FUN_140e15210 / FUN_140e15800 / FUN_140e154a0; queue FUN_141bad100,
// FUN_141bad210, tick FUN_141bac9a0), ported from ClassicAPI.
//
//   - Arguments: seconds a finite number, the callback a Lua function or a
//     C_FunctionContainers container (else the usage error at its argument),
//     NewTicker's iterations an optional uint32.
//   - A negative duration or one over 4294967.295 seconds makes no timer and
//     raises "<Fn>(): <api> requires a non-negative duration" / "<api>
//     duration is too large", where <api> is "C_Timer.NewTicker" for NewTimer
//     too. 3.80.2 adds a "\nNo Lua Taint" line; there is no taint here.
//   - Deadlines are whole milliseconds: now + (seconds * 1000) truncated, on
//     GetTime's ms clock (Time::Clock) summed so it never wraps.
//   - A 0 ms timer waits until the clock has moved past the moment it was
//     made, then fires; a 0 ms ticker then fires every pass (3.80.2's pending
//     and every-frame lists). The every-frame timers fire first, then the
//     others by deadline.
//   - The callback holds a container (a plain function gets a new one).
//     After's callback gets no arguments; NewTimer's and NewTicker's get
//     their handle. Errors go to the error handler. A cancelled container
//     does not fire.
//   - Deviation: 3.80.2 boxes a new userdata for every fire and for the
//     return (FUN_140e2ddd0), equal to the others by __eq only. Here the
//     timer keeps one box (the container passed in, else the one it makes)
//     and passes it on every fire and returns it, so a ticker allocates
//     nothing per fire, and the handle is rawequal to the fire argument.
//   - NewTimer is a ticker of one iteration. A ticker that has fired is
//     dropped when its container is cancelled or its count is used up (the
//     container stays uncancelled, so IsCancelled() stays false), and
//     otherwise set to now + period: no catch-up after a long frame.
//   - NewTimer / NewTicker return the callback's container, so a container
//     passed in comes back equal to itself, and Cancel on either stops the
//     timer and anything else that holds it.
//   - Not ported: LimitedLuaResources' "Timer" cap (FUN_141b723c0), which only
//     binds tainted code.

#include "Game.h"
#include "event/FunctionContainer.h"
#include "tick/FrameTick.h"
#include "time/Clock.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace Timer {

namespace {

using Event::FunctionContainer::Container;

constexpr double kMaxSeconds = 4294967.295;

enum class Kind { After, NewTimer, NewTicker };

struct Entry {
    int id;
    uint64_t deadline;   // ms on C_Timer's clock
    uint32_t period;     // ms; a ticker's interval
    bool ticker;         // NewTimer / NewTicker; else After
    bool zero;           // a 0 ms duration
    bool armed;          // a zero timer that has come due: due every pass from here on
    bool counted;        // iterations given (NewTimer: 1)
    uint32_t remaining;  // fires left after the next one, while counted
    bool done;
    Container *callback; // one reference, owned by the entry
    int box;             // NewTimer / NewTicker: registry ref to the handle userdata; else -1
};

std::vector<Entry> g_timers;
int g_nextID = 1;

// Drops what a live entry owns: its handle's registry ref, then its reference
// to the container (the handle's own reference outlives it until collected).
void Drop(const Entry &t) {
    void *L = Game::Lua::State();
    if (L != nullptr && t.box != -1)
        Game::Lua::Unref(L, Game::Lua::REGISTRY_INDEX, t.box);
    Event::FunctionContainer::Release(t.callback);
}

// The earliest moment a live timer can be due: a pass before it has nothing
// to fire and returns at once. Scheduling lowers it; the sweep at the end of
// a firing pass recomputes it.
uint64_t g_nextDue = UINT64_MAX;

struct Due {
    bool zero;
    uint64_t deadline;
    int id;
};
std::vector<Due> g_due; // kept for its capacity

// ----- Clock -------------------------------------------------------------

uint64_t g_nowMs = 0;
uint32_t g_lastTick = 0;
bool g_clockStarted = false;

// GetTime's ms clock summed from its wrap-safe steps.
uint64_t Now() {
    const uint32_t tick = Time::Clock::NowMs();
    if (g_clockStarted)
        g_nowMs += tick - g_lastTick;
    g_clockStarted = true;
    g_lastTick = tick;
    return g_nowMs;
}

// ----- Queue ---------------------------------------------------------------

Entry *FindByID(int id) {
    for (auto &t : g_timers) {
        if (t.id == id)
            return &t;
    }
    return nullptr;
}

// The first moment `t` can be due.
uint64_t FirstDue(const Entry &t) {
    if (t.zero)
        return t.armed ? 0 : t.deadline + 1;
    return t.deadline;
}

bool IsDue(const Entry &t, uint64_t now) { return !t.done && now >= FirstDue(t); }

void FireDue(uint64_t now) {
    if (g_timers.empty())
        return;
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;

    // Pass 1: the due timers, every-frame ones first, then by deadline.
    // Timers made while these fire wait for a later pass.
    g_due.clear();
    for (const auto &t : g_timers) {
        if (IsDue(t, now))
            g_due.push_back({t.zero, t.deadline, t.id});
    }
    std::sort(g_due.begin(), g_due.end(), [](const Due &a, const Due &b) {
        if (a.zero != b.zero)
            return a.zero;
        if (!a.zero && a.deadline != b.deadline)
            return a.deadline < b.deadline;
        return a.id < b.id;
    });

    // Pass 2: fire each. Re-find it each time, as a callback may have made or
    // dropped timers.
    for (const Due &due : g_due) {
        Entry *t = FindByID(due.id);
        if (t == nullptr || t->done)
            continue;
        if (t->zero)
            t->armed = true;
        Container *c = t->callback;
        const bool ticker = t->ticker;
        const int box = t->box;
        Event::FunctionContainer::Retain(c); // a callback may drop the entry
        const int top = Game::Lua::GetTop(L);
        const int errfunc = Game::Lua::PushErrorHandler(L);
        if (Event::FunctionContainer::PushFunction(L, c)) {
            int nargs = 0;
            if (ticker) {
                Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, box);
                nargs = 1;
            }
            Game::Lua::PCall(L, nargs, 0, errfunc);
        }
        Game::Lua::SetTop(L, top);

        t = FindByID(due.id);
        if (t != nullptr) {
            if (!ticker || Event::FunctionContainer::IsCancelled(c) || (t->counted && t->remaining == 0)) {
                t->done = true;
            } else {
                if (t->counted)
                    --t->remaining;
                t->deadline = now + t->period;
            }
        }
        Event::FunctionContainer::Release(c);
    }

    // Pass 3: drop finished timers and those whose container was cancelled,
    // in one compacting pass, and find the next moment among the rest.
    size_t keep = 0;
    g_nextDue = UINT64_MAX;
    for (const Entry &t : g_timers) {
        if (t.done || Event::FunctionContainer::IsCancelled(t.callback)) {
            Drop(t);
            continue;
        }
        g_nextDue = (std::min)(g_nextDue, FirstDue(t));
        g_timers[keep++] = t;
    }
    g_timers.resize(keep);
}

void Tick() {
    const uint64_t now = Now();
    if (now < g_nextDue)
        return;
    FireDue(now);
}

void Schedule(Container *c, int box, uint64_t now, uint32_t durationMs, bool ticker, bool counted,
              uint32_t remaining) {
    Entry e{};
    e.id = g_nextID++;
    e.deadline = now + durationMs;
    e.period = durationMs;
    e.ticker = ticker;
    e.zero = durationMs == 0;
    e.counted = counted;
    e.remaining = remaining;
    e.callback = c;
    e.box = box;
    g_timers.push_back(e);
    g_nextDue = (std::min)(g_nextDue, FirstDue(e));
}

// ----- Lua surface -------------------------------------------------------

// The body of C_Timer.After / NewTimer / NewTicker. `usage` is the "Usage:
// ..." text of argument errors, `api` the name in a duration error. Returns
// the count of Lua results.
int Script(void *L, Kind kind, const char *usage, const char *api) {
    if (Game::Lua::Type(L, 1) <= Game::Lua::TYPE_NIL)
        return Game::Lua::ArgError(L, 1, usage);
    const double seconds = Game::Lua::IsNumber(L, 1) ? Game::Lua::ToNumber(L, 1) : NAN;
    char detail[256];
    if (!std::isfinite(seconds)) {
        std::snprintf(detail, sizeof(detail), "must be a finite number - %s", usage);
        return Game::Lua::ArgError(L, 1, detail);
    }
    if (!Event::FunctionContainer::IsCallbackArg(L, 2))
        return Game::Lua::ArgError(L, 2, usage);
    bool counted = kind == Kind::NewTimer;
    uint32_t iterations = 1;
    if (kind == Kind::NewTicker && Game::Lua::Type(L, 3) > Game::Lua::TYPE_NIL) {
        const double v = Game::Lua::IsNumber(L, 3) ? Game::Lua::ToNumber(L, 3) : NAN;
        if (!(v >= 0.0 && v <= 4294967295.0)) {
            std::snprintf(detail, sizeof(detail), "outside of expected range 0 to 4294967295 - %s", usage);
            return Game::Lua::ArgError(L, 3, detail);
        }
        iterations = static_cast<uint32_t>(v);
        counted = true;
    }
    if (seconds < 0.0 || seconds > kMaxSeconds) {
        static constexpr const char *kFn[] = {"After", "NewTimer", "NewTicker"};
        return Game::Lua::Error(L, "%s(): %s %s", kFn[static_cast<int>(kind)], api,
                                seconds < 0.0 ? "requires a non-negative duration" : "duration is too large");
    }

    Container *c = Event::FunctionContainer::FromCallbackArg(L, 2);
    // The handle: the container userdata passed in, else a new one. The entry
    // anchors it, so every fire passes this same object.
    int box = -1;
    if (kind != Kind::After) {
        if (Game::Lua::Type(L, 2) == Game::Lua::TYPE_USERDATA)
            Game::Lua::PushValue(L, 2);
        else
            Event::FunctionContainer::Push(L, c);
        Game::Lua::PushValue(L, -1);
        box = Game::Lua::Ref(L, Game::Lua::REGISTRY_INDEX);
    }
    // The count after the first fire: 1 iteration is 0 more, and 0 wraps to
    // 0xFFFFFFFF, practically forever, as 3.80.2's stored iterations - 1 does.
    Schedule(c, box, Now(), static_cast<uint32_t>(seconds * 1000.0), kind != Kind::After, counted,
             iterations - 1);
    return kind == Kind::After ? 0 : 1;
}

int __cdecl Script_C_Timer_After(void *L) {
    return Script(L, Kind::After, "Usage: C_Timer.After(seconds, callback)", "C_Timer.After");
}

int __cdecl Script_C_Timer_NewTimer(void *L) {
    return Script(L, Kind::NewTimer, "Usage: local cbObject = C_Timer.NewTimer(seconds, callback)",
                  "C_Timer.NewTicker");
}

int __cdecl Script_C_Timer_NewTicker(void *L) {
    return Script(L, Kind::NewTicker,
                  "Usage: local cbObject = C_Timer.NewTicker(seconds, callback [, iterations])",
                  "C_Timer.NewTicker");
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Timer", "After", &Script_C_Timer_After);
    Game::Lua::RegisterTableFunction("C_Timer", "NewTimer", &Script_C_Timer_NewTimer);
    Game::Lua::RegisterTableFunction("C_Timer", "NewTicker", &Script_C_Timer_NewTicker);
}

// A /reload (or logout) resets the Lua state: drop every timer, as their
// callbacks die with it. The handles' registry refs die with the state too.
void PrepareForReload() {
    for (const Entry &t : g_timers)
        Event::FunctionContainer::Release(t.callback);
    g_timers.clear();
    g_nextID = 1;
    g_nextDue = UINT64_MAX;
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::ReloadAutoRegister _reloadReg{&PrepareForReload};
const Tick::FrameTick::AutoSubscribe _tick{&Tick};

} // namespace
} // namespace Timer
