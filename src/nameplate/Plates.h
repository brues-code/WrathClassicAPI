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

#include "Offsets.h"
#include "object/Object.h"
#include "storm/List.h"

#include <cstdint>
#include <cstring>

namespace NamePlate {

// Calls `emit(plate, guid)` for every plate on the engine's shown list, in
// list order, whose unit still points back at it: the binding the engine
// itself reads (NamePlateClearAll walks the list the same way). Only in the
// world, where the object manager exists.
template <typename F>
void ForEachShown(F &&emit) {
    if (!Object::InWorld())
        return;
    constexpr int kMaxPlates = 1024; // a broken link must not spin forever
    uintptr_t node = *reinterpret_cast<const uintptr_t *>(static_cast<uintptr_t>(Offsets::VAR_NAMEPLATE_LIST_HEAD));
    for (int guard = 0; Storm::IsNode(node) && guard < kMaxPlates; ++guard) {
        const auto *plate = reinterpret_cast<const uint8_t *>(node);
        node = *reinterpret_cast<const uintptr_t *>(plate + Offsets::OFF_NAMEPLATE_LINK_NEXT);
        const uint64_t guid = *reinterpret_cast<const uint64_t *>(plate + Offsets::OFF_NAMEPLATE_GUID);
        const auto *unit = static_cast<const uint8_t *>(Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT));
        if (unit != nullptr && *reinterpret_cast<const uint8_t *const *>(unit + Offsets::OFF_UNIT_NAMEPLATE) == plate)
            emit(plate, guid);
    }
}

// The `nameplateN` tokens. A unit that gets a plate takes the lowest free N
// and keeps it until it loses the plate; the token names the unit from its
// NAME_PLATE_UNIT_ADDED to the end of its NAME_PLATE_UNIT_REMOVED.

// The unit `nameplate<index>` names, or 0.
uint64_t TokenGuid(int index);

// The N of the `nameplateN` token that names `guid`, or 0.
int TokenIndex(uint64_t guid);

// The plate frame `nameplate<index>` names, or null; same span as TokenGuid.
void *TokenPlate(int index);

// The highest N in use; tokens below it may name no one.
int TokenCount();

// Whether 3.80.2 lists the engine token `token` ahead of a unit's nameplateN
// when it names a unit (its GUID -> token order, FUN_141b8f7b0): player,
// vehicle, pet, partyN, partypetN, raidN, raidpetN.
inline bool RanksAheadOfToken(const char *token) {
    return _strnicmp(token, "player", 6) == 0 || _strnicmp(token, "vehicle", 7) == 0 ||
           _strnicmp(token, "pet", 3) == 0 || _strnicmp(token, "party", 5) == 0 || _strnicmp(token, "raid", 4) == 0;
}

} // namespace NamePlate
