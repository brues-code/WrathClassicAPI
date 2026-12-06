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

// The client's query caches (DBCache<T>): item stats, quests and player names.
// Each holds a record per key once the server has answered a query for it.
//
// The engine's GetRecord sends a cache's query only when it creates the
// pending entry, and only when given a callback. Two things then go wrong
// without help, and Track handles both:
//
// - World gate. The server drops these queries (STATUS_LOGGEDIN) while the
//   player is not in the world: before login completes and behind every
//   loading screen. A request made outside the world waits here, unsent,
//   and goes out on the first frame in the world.
// - Lost query. A query sent just before a loading screen can reach the
//   server after it has taken the player out of the world, and the cache
//   never asks again for an entry it already has. On the first frame back
//   in the world, every sent key still not loaded is asked for again with a
//   bare query packet; the response fills the existing entry and runs its
//   callbacks.
//
// Rate is the engine's: the item and name caches throttle their own
// queries (Offsets.h), the quest cache has no limit.
namespace Cache {

enum Kind { KIND_ITEM, KIND_QUEST, KIND_PLAYER, KIND_COUNT };

// The cached record for `key` (an itemID, a questID, a player GUID), or null.
// Never queries.
const uint8_t *Record(Kind kind, uint64_t key);

// A tracked key resolved: `success` when the cache holds its record, false
// when the server refused it. `flags` is the OR of every Track call's flags
// made while it was pending, so one answer reports every kind of request.
using DoneFn = void (*)(uint64_t key, bool success, uint32_t flags);

// The module that owns a kind's completion events: one file-scope instance
// per kind. A kind with no client still loads; nothing is reported.
struct Client {
    Client(Kind kind, DoneFn done);
};

// Loads `key` into the kind's cache. Returns true when it is already cached:
// nothing is tracked and the DoneFn does not run, the way the engine's own
// lookups report a hit to nobody. Otherwise the DoneFn runs once, when the
// server answers, with `flags` ORed into the key's pending flags. A key
// already pending costs nothing more, so per-frame callers are cheap.
bool Track(Kind kind, uint64_t key, uint32_t flags);

} // namespace Cache
