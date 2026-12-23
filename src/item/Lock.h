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

namespace Item::Lock {

// Locks or unlocks the item with this GUID through CGGameUI::LockItem /
// UnlockItem, as the client's own moves do: ITEM_LOCK_CHANGED fires and the
// item greys out. A GUID that names no loaded item changes nothing.
void Set(uint64_t guid, bool locked);

} // namespace Item::Lock
