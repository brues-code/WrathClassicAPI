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

// Ported from ClassicAPI's src/event/SignalHook.cpp. 1.12 routes its no-payload
// events through one fastcall helper; 3.3.5 raises events several ways, and
// all of them end in vFireEvent, so the detour sits there.

#include "event/SignalHook.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdarg>

namespace Event::SignalHook {

namespace {

// Chained at static-init time, before DllMain; zero-initialized ahead of any
// dynamic init, so the head is valid when observers link in.
AutoObserve *g_observers = nullptr;
AutoPayload *g_payloads = nullptr;
AutoObserveAfter *g_afterObservers = nullptr;

using vFireEvent_t = void(__cdecl *)(int eventID, const char *format, va_list args);
vFireEvent_t g_orig = nullptr;

void __cdecl Hook(int eventID, const char *format, va_list args) {
    for (const AutoObserve *o = g_observers; o != nullptr; o = o->next)
        if (o->eventID == eventID)
            o->fn();
    for (const AutoPayload *p = g_payloads; p != nullptr; p = p->next)
        if (p->eventID == eventID)
            p->fn(&format, &args);
    g_orig(eventID, format, args);
    for (const AutoObserveAfter *a = g_afterObservers; a != nullptr; a = a->next)
        if (a->eventID == eventID)
            a->fn(format, args);
}

const Game::HookAutoRegister _hook{Offsets::FUN_VFIRE_EVENT, reinterpret_cast<void *>(&Hook),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

AutoObserve::AutoObserve(int id, void (*f)()) : eventID(id), fn(f), next(g_observers) {
    g_observers = this;
}

AutoPayload::AutoPayload(int id, Fn f) : eventID(id), fn(f), next(g_payloads) {
    g_payloads = this;
}

AutoObserveAfter::AutoObserveAfter(int id, Fn f) : eventID(id), fn(f), next(g_afterObservers) {
    g_afterObservers = this;
}

} // namespace Event::SignalHook
