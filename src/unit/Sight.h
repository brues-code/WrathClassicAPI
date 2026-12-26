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

namespace Unit::Sight {

// An object's loaded model box times its render scale: the half width about
// the position, and the bottom and the height above it. False while the
// model loads.
struct Box {
    float radius;
    float base;
    float height;
};
bool ReadBox(void *object, Box &box);

// Whether `viewer` (the player, or what the player drives) has the object
// `guid` in line of sight, as 3.80.2 tests it (FUN_1405f48b0). With
// `orCamera`, true also when the camera has it in line of sight. The answers
// are kept for 50 to 55 ms. False for an object whose model is not loaded.
bool Sees(uint64_t guid, void *viewer, bool orCamera);

} // namespace Unit::Sight
