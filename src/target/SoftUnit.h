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

namespace Target::SoftUnit {

enum class Side { Enemy, Friend };

// The `softenemy` / `softfriend` GUID, or 0: the frame tick's last result.
uint64_t Get(Side side);

// The `anyenemy` / `anyfriend` GUID: with no soft unit, the target; the soft
// unit while there is no target or it is the target; else the target when it
// is a candidate of the side, or the soft unit.
uint64_t GetAny(Side side);

// The `anytarget` GUID: the target; with none, the soft enemy, else the soft
// friend, else the soft interact.
uint64_t AnyTarget();

// The current target (CGGameUI's locked target), or 0.
uint64_t Selection();

// SoftTargetWithLocked: 0 no soft targets while there is a target, 1 soft
// targets beside it, 2 also the target and the open interaction.
int WithLocked();

// The side is on: SoftTarget<Side> 2 or 3 and a range above 0. A side that is
// off can still hold the target (SoftTargetMatchLocked).
bool Enabled(Side side);

} // namespace Target::SoftUnit
