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

#include "unit/FactionGroup.h"

#include "Offsets.h"
#include "dbc/Store.h"
#include "object/Object.h"

#include <cstdint>

namespace Unit {

const char *PlayerFactionGroup() {
    const uint8_t *race =
        DBC::Record(Offsets::VAR_CHRRACES_DBC_MIN_INDEX, Offsets::VAR_CHRRACES_DBC_MAX_INDEX,
                    Offsets::VAR_CHRRACES_DBC_INDEX_TABLE, Object::ReadGlobal<uint8_t>(Offsets::VAR_LOCAL_PLAYER_RACE_BYTE));
    if (race == nullptr)
        return nullptr;
    const uint8_t *faction = DBC::Record(
        Offsets::VAR_FACTIONTEMPLATE_DBC_MIN_INDEX, Offsets::VAR_FACTIONTEMPLATE_DBC_MAX_INDEX,
        Offsets::VAR_FACTIONTEMPLATE_DBC_INDEX_TABLE, Object::Read<int32_t>(race, Offsets::OFF_CHRRACES_FACTION_TEMPLATE));
    if (faction == nullptr)
        return nullptr;
    const uint32_t mask = Object::Read<uint32_t>(faction, Offsets::OFF_FACTIONTEMPLATE_FACTION_GROUP);
    const uint32_t count = Object::ReadGlobal<uint32_t>(Offsets::VAR_FACTIONGROUP_DBC_COUNT);
    auto *rows = Object::ReadGlobal<const uint8_t *>(Offsets::VAR_FACTIONGROUP_DBC_RECORDS);
    for (uint32_t i = 0; rows != nullptr && i < count; ++i) {
        const uint8_t *row = rows + i * Offsets::FACTIONGROUP_RECORD_SIZE;
        const char *name = Object::Read<const char *>(row, Offsets::OFF_FACTIONGROUP_NAME);
        if ((mask & (1u << (Object::Read<uint32_t>(row, Offsets::OFF_FACTIONGROUP_MASK_ID) & 31))) != 0 &&
            name != nullptr && *name != '\0')
            return Object::Read<const char *>(row, Offsets::OFF_FACTIONGROUP_INTERNAL_NAME);
    }
    return nullptr;
}

} // namespace Unit
