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

// The engine's own events, seen and reshaped where they fire. Every event
// the engine fires reaches FUN_VFIRE_EVENT, whichever way it was raised (see
// the event-ID block in Offsets.h), so this module owns the one detour there.
//   - An observer runs before the event's script handlers, once per fire; it
//     takes no payload.
//   - A payload gives the event the arguments it fires with instead of the
//     engine's, after the observers ran. One per event.
//   - An after-observer runs once the event's script handlers have run, once
//     per fire, and reads the payload they got.
//
// Declare a file-scope
//   static const Event::SignalHook::AutoObserve _o{Offsets::EVENT_X, &OnX};
//   static const Event::SignalHook::AutoPayload _p{Offsets::EVENT_X, &PayloadX};
//   static const Event::SignalHook::AutoObserveAfter _a{Offsets::EVENT_X, &AfterX};

#include <cstdarg>

namespace Event::SignalHook {

struct AutoObserve {
    AutoObserve(int eventID, void (*fn)());
    int eventID;
    void (*fn)();
    AutoObserve *next;
};

// `fn` sets `*format` (FUN_VFIRE_EVENT's tokens) and `*args`, the values in
// that order as the engine's va_list reads them: on x86 a pointer to them.
// They must outlive the fire.
struct AutoPayload {
    using Fn = void (*)(const char **format, va_list *args);
    AutoPayload(int eventID, Fn fn);
    int eventID;
    Fn fn;
    AutoPayload *next;
};

// `fn` gets the fire's `format` and `args` (the payload's, if one replaced
// the engine's); read the values with va_arg, in format order.
struct AutoObserveAfter {
    using Fn = void (*)(const char *format, va_list args);
    AutoObserveAfter(int eventID, Fn fn);
    int eventID;
    Fn fn;
    AutoObserveAfter *next;
};

} // namespace Event::SignalHook
