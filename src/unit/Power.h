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

namespace Unit::Power {

// The power-type token UnitPowerType returns second ("MANA", "RAGE", ...) for
// powerType 0..6, else null.
inline const char *TypeToken(int powerType) {
    switch (powerType) {
        case 0: return "MANA";
        case 1: return "RAGE";
        case 2: return "FOCUS";
        case 3: return "ENERGY";
        case 4: return "HAPPINESS";
        case 5: return "RUNES";
        case 6: return "RUNIC_POWER";
        default: return nullptr;
    }
}

} // namespace Unit::Power
