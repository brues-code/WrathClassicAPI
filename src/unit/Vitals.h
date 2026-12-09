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

// A unit's current and maximum health and power, read natively from whichever
// source the client has (Unit::ResolveMember): the live object in sync range,
// else the party, then raid roster cache for a group member out of range.
namespace Unit::Vitals {

// The unit's active power type, the default of UnitPower.
constexpr int kActivePowerType = -1;

struct Reading {
    uint32_t current = 0;
    uint32_t max = 0;
};

// Health. `predicted` reads the current value as UnitHealth does
// (FUN_UNIT_GET_HEALTH: the client's prediction while the predictedHealth
// CVar is on); otherwise it is the server's value. The roster has no
// prediction. False for an unknown unit.
bool Health(const char *token, bool predicted, Reading &out);

// Power of `type` (kActivePowerType, or 0 to 6: mana, rage, focus, energy,
// happiness, runes, runic power), divided per side by the power's display
// divisor as UnitPower does (rage and runic power are stored x10) unless
// `unmodified`. `predicted` reads the current value as UnitPower does
// (FUN_UNIT_GET_POWER). The roster caches only the active type. False for an
// unknown unit or a type it has no reading of.
bool Power(const char *token, int type, bool unmodified, bool predicted, Reading &out);

} // namespace Unit::Vitals
