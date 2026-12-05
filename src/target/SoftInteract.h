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

namespace Target::SoftInteract {

// The `softinteract` GUID: the object the interact key would use, or 0 —
// the soft driver's last result.
uint64_t Get();

// The `softinteract` object can be used from where the player stands now
// (its cursor is not an Unable form).
bool Usable();

// The `anyinteract` GUID: the soft object, or a chosen (not loose) target
// when it is an interact candidate the player can use right now, or the
// target when there is no soft object.
uint64_t GetAny();

// The soft driver's (Target::SoftUnit) steps: the pick on a rebuild of the
// candidate list (`lockedFlags` the matched target's candidate flags), the
// check every frame, the clear, and the change event after the three sides
// are settled.
void Pick(uint32_t lockedFlags, uint64_t target);
void Validate();
void Clear();
void Notify();

} // namespace Target::SoftInteract
