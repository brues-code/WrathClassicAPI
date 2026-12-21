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

// `HEARTHSTONE_BOUND` (no payload) — fires each time the player binds their
// hearthstone, including a rebind at the same inn. Addons re-read
// `GetBindLocation()` on it. Ported from ClassicAPI's
// src/player/HearthstoneBound.cpp.
//
// The trigger is SMSG_PLAYERBOUND, not the SMSG_BINDPOINTUPDATE ClassicAPI
// hooks: the server re-sends the bind point at every login and map change,
// but sends SMSG_PLAYERBOUND only from the bind spell effect, right after
// the bind-point update that carries the new location. So nothing needs
// filtering, and GetBindLocation() already answers with the new inn when
// the event fires. net/PlayerPacket.cpp owns the hook on its handler.

#include "player/HearthstoneBound.h"

#include "event/Custom.h"

namespace Player::HearthstoneBound {

namespace {

const char *const kHearthstoneBound = "HEARTHSTONE_BOUND";
const Event::Custom::AutoReserve _reserveHearthstoneBound{kHearthstoneBound};

} // namespace

void OnPlayerBoundPacket() { Event::Custom::Fire(Event::Custom::Lookup(kHearthstoneBound), ""); }

} // namespace Player::HearthstoneBound
