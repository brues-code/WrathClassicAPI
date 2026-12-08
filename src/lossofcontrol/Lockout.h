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

namespace LossOfControl {

// The loss-of-control effect on the player that blocks casting `spellID`,
// if any: writes its start and end (ms on the GetTime() clock) and returns
// true. As 3.80.2's FUN_14197f180 walks its list: an effect whose timer has
// run out is skipped; a blocking effect with no timer answers at once with
// start = end = now; otherwise the blocking effect that ends last wins.
// False for an unknown spell or when nothing blocks it.
//
// Which effects block which spells is the client's own cast check:
//   SCHOOL_INTERRUPT                → spells of a locked school
//   STUN / FEAR / CONFUSE           → every spell without that state's
//                                     allow attribute
//   CHARM / POSSESS                 → every spell
//   SILENCE / PACIFY                → spells of that PreventionType
//   PACIFYSILENCE                   → both of those
//   ROOT / DISARM                   → nothing
// and a spell that would end the effect is not blocked by it.
bool LockoutForSpell(int spellID, uint32_t *startMs, uint32_t *endMs);

} // namespace LossOfControl
