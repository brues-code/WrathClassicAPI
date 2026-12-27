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

#include <cstdint>

// A unit's cast and channel, as UnitCastingInfo and UnitChannelInfo read them.
namespace Spell::Cast {

// The unit's fields for one of the two: the spell ID, and its start and end on
// OsGetAsyncTimeMs's clock.
struct Slot {
    unsigned spellID, startMs, endMs;
};

constexpr Slot kCast{Offsets::OFF_UNIT_CASTING_SPELL_ID, Offsets::OFF_UNIT_CAST_START_MS,
                     Offsets::OFF_UNIT_CAST_END_MS};
constexpr Slot kChannel{Offsets::OFF_UNIT_CHANNEL_SPELL_ID, Offsets::OFF_UNIT_CHANNEL_START_MS,
                        Offsets::OFF_UNIT_CHANNEL_END_MS};

// Whether UnitCastingInfo (kCast) or UnitChannelInfo (kChannel) reports the
// spell in `slot` of `unit`, as the engine's Script_UnitCastingInfo
// (0x00611DF0) and Script_UnitChannelInfo (0x00612090) decide it: the spell's
// record exists, and is copied into `record` (Offsets::SPELL_DBC_RECORD_SIZE
// bytes), and its end has not passed.
bool Reported(const void *unit, const Slot &slot, uint8_t *record);

inline uint32_t Field(const void *unit, unsigned offset) {
    return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(unit) + offset);
}

} // namespace Spell::Cast
