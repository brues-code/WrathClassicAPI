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

namespace Spell::GroundTarget {

using Script_t = int(__cdecl *)(void *L);

// Runs `use`, a cast or use function whose argument 2 is its target, and
// lands the ground spell it leaves waiting: at the cursor for "cursor" (the
// target dropped from the stack first), or at the unit the target names. A
// target that names no unit goes through untouched. CastSpellByName,
// CastSpellByID, UseItemByName, UseInventoryItem and C_Item.UseItemByName
// run through it.
int Run(void *L, Script_t use);

} // namespace Spell::GroundTarget
