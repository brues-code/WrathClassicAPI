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

// The notInterruptible of UnitCastingInfo and UnitChannelInfo, kept current
// for every unit. Contract in NotInterruptible.cpp.
namespace Spell::NotInterruptible {

// `unit`'s auras have just changed: checks again the cast or channel it is
// in, and fires UNIT_SPELLCAST_NOT_INTERRUPTIBLE or
// UNIT_SPELLCAST_INTERRUPTIBLE when the answer changed. Aura::Update calls it
// after every CGUnit_C::OnAuraUpdate.
void OnAuraUpdate(uint8_t *unit);

} // namespace Spell::NotInterruptible
