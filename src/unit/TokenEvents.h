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

namespace Unit::TokenEvents {

// Re-evaluates whether the engine watches `guid`'s unit for WrathClassicAPI's
// tokens. The owner of a token calls it after giving or taking it; 0, units
// out of range and non-units are no-ops (a unit coming into range is
// evaluated by the engine itself).
void Refresh(uint64_t guid);

} // namespace Unit::TokenEvents
