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

// Observers of the engine's own events. Every event the engine fires reaches
// FUN_VFIRE_EVENT, whichever way it was raised (see the event-ID block in
// Offsets.h), so one detour there sees them all. An observer runs before the
// event's script handlers, once per fire; it takes no payload.
//
// Declare a file-scope
//   static const Event::SignalHook::AutoObserve _o{Offsets::EVENT_X, &OnX};

namespace Event::SignalHook {

struct AutoObserve {
    AutoObserve(int eventID, void (*fn)());
    int eventID;
    void (*fn)();
    AutoObserve *next;
};

} // namespace Event::SignalHook
