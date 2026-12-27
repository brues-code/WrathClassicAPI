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

#include <cstdint>
#include <vector>

// Aura instance IDs, as 3.80's `auraInstanceID`. Ported from ClassicAPI's
// aura/Instance. 3.3.5 keeps a unit's auras in slots (the aura entries at
// CGUnit + OFF_CGUNIT_AURA_INLINE_BASE) and nothing that tells one
// application from the next; this module numbers each aura when it lands in a
// slot and keeps the number until it leaves, so every getter reads the same ID
// for it, and an aura removed and applied again gets a new one. IDs are never
// reused.
//
// The aura entries change only in CGUnit_C::OnAuraUpdate (the aura packets):
// after it (OnAuraUpdate below), each slot is compared with what was recorded
// for it, in the engine's own terms. The getters compare first too, since the
// engine's own UNIT_AURA fires inside it. A slot whose spell is gone or changed is a
// removal, a slot newly live an addition, and a live slot whose entry changed
// otherwise (stacks, duration, expiration, caster, flags) an update in place.
//
// While recording is on, each unit also collects the change set since the
// last `Drain`: what `UNIT_AURA_DELTA` reports. A unit first seen, or whose
// object was rebuilt, reports a full update instead.
namespace Aura::Instance {

// Compares `unit`'s slots with what was recorded for them. Aura::Update runs it
// after every CGUnit_C::OnAuraUpdate.
void OnAuraUpdate(const uint8_t *unit);

// The instance ID of the live aura in `slot` on `unit`, or 0 when the slot
// holds none.
uint32_t IDForSlot(const uint8_t *unit, int slot);

// The slot holding instance `id` on `unit`, or -1 when no aura on the unit has
// that ID.
int SlotForID(const uint8_t *unit, uint32_t id);

// One unit's changes since the last `Drain`. With `fullUpdate` set the lists
// are empty: every aura must be read again.
struct Delta {
    uint64_t guid = 0;
    bool fullUpdate = false;
    std::vector<uint32_t> added;
    std::vector<uint32_t> updated;
    std::vector<uint32_t> removed;
};

// Turns change collection on or off. Off, no change set is kept, and turning
// it off drops what was collected. IDs are assigned either way.
void SetRecording(bool on);

// Hands each unit with changes to `fn` and clears them. The change sets are
// taken out first, so `fn` may run Lua; changes made meanwhile wait for the
// next `Drain`.
void Drain(void (*fn)(const Delta &delta));

} // namespace Aura::Instance
