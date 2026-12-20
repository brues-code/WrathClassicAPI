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

namespace Spell::IsPlayerSpell {

// True if the local player knows `spellID` from any source — the engine's
// per-spellID known-spell bitmap, which also covers profession recipes the
// spellbook arrays leave out.
bool PlayerKnowsSpell(int spellID);

// True if the local player can equip a weapon in the off hand: the engine's
// dual-wield latch (Offsets::VAR_DUAL_WIELD_GRANT_SPELL_ID).
bool CanDualWield();

} // namespace Spell::IsPlayerSpell
