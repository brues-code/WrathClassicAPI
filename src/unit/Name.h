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

#include "Guid.h"
#include "Offsets.h"
#include "cache/Cache.h"

#include <cstdint>

// The name the client knows for a GUID, from the two sources the engine's own
// `UnitName` (FUN_0060E740) uses:
//   * the player name cache (the store `GetPlayerInfoByGUID` reads) — any
//     cached player (group, chat, combat, /who), in view or not; name + realm.
//   * the live CGUnit — any player or creature in the object manager; name,
//     realm null for creatures.
// FromGuid is a pure lookup; Request asks the server.

namespace Unit::Name {

// Asks the server for a player the name cache does not hold, as 3.80's
// GetPlayerInfoByGUID does: the call that misses still answers from what the
// client has, and a later call finds the record once the answer has arrived.
// Only player GUIDs are asked for. No event fires for it.
inline void Request(Guid::Pair guid) {
    if (guid.IsPlayer())
        Cache::Track(Cache::KIND_PLAYER, guid.value(), 0);
}

// Fills `*name` (and `*realm`, possibly null or empty) and returns true, or
// returns false when the client has no name for `guid`. The strings belong to
// the engine; copy them before the next call into it.
inline bool FromGuid(Guid::Pair guid, const char **name, const char **realm) {
    if (const uint8_t *rec = Cache::Record(Cache::KIND_PLAYER, guid.value())) {
        *name = reinterpret_cast<const char *>(rec + Offsets::OFF_PLAYER_NAME_REC_NAME);
        *realm = reinterpret_cast<const char *>(rec + Offsets::OFF_PLAYER_NAME_REC_REALM);
        return true;
    }
    void *unit = Guid::ResolveObject(guid, Offsets::OBJ_FLAGS_UNIT);
    if (unit == nullptr)
        return false;
    using UnitNameFromObject_t = const char *(__thiscall *)(void *unit, const char **realmOut,
                                                            int flag);
    *realm = nullptr;
    *name = reinterpret_cast<UnitNameFromObject_t>(Offsets::FUN_UNIT_NAME_FROM_OBJECT)(unit, realm,
                                                                                       1);
    return *name != nullptr;
}

} // namespace Unit::Name
