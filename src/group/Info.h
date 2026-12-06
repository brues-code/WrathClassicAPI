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

// The player's two group memberships, as IsInGroup(LE_PARTY_CATEGORY_HOME) and
// IsInGroup(LE_PARTY_CATEGORY_INSTANCE) answer them.

namespace Group::Info {

constexpr int LE_PARTY_CATEGORY_HOME = 1;
constexpr int LE_PARTY_CATEGORY_INSTANCE = 2;

// In your own party or raid.
bool InHomeGroup();

// In a battleground or arena group.
bool InInstanceGroup();

} // namespace Group::Info
