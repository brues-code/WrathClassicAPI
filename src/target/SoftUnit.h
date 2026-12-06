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
// unit while there is no target, it is the target, or the target is loose;
// else the target when it is a candidate of the side, or the soft unit.
uint64_t GetAny(Side side);

// The `anytarget` GUID: a chosen target; with none or a loose one, the soft
// enemy, else the soft friend, else (with none) the soft interact, else the
// target.
uint64_t AnyTarget();

// SoftTargetWithLocked: 0 no soft targets while there is a target, 1 soft
// targets beside it, 2 also the target and the open interaction.
int WithLocked();

// The side is on: SoftTarget<Side> 2 or 3 and a range above 0. A side that is
// off can still hold the target (SoftTargetMatchLocked).
bool Enabled(Side side);

// SoftTarget<Side>Arc: 0 directly in front, 1 the front cone, 2 anywhere.
int Arc(Side side);

} // namespace Target::SoftUnit
