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

// What 3.3.5's bag-slot actions (PickupContainerItem, SplitContainerItem,
// UseContainerItem) share.
namespace Container::Action {

// The gate on the pickups and the equip: VAR_PLAYER_HAS_CONTROL is set, or the
// player is on a taxi.
bool HasControl(const void *player);

// A click on `item` with the repair cursor at a merchant who repairs: repairs
// it, or says the player cannot pay. False, doing nothing, for any other click.
bool Repair(void *player, const uint8_t *item);

} // namespace Container::Action
