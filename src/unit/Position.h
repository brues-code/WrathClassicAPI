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
#include "dbc/Store.h"
#include "unit/Resolve.h"

#include <cstdint>

// Shared world-position read for any CGObject-derived unit. The position comes
// from the object's `GetPosition` virtual (vtable slot at
// OFF_CGOBJECT_VTBL_GET_POSITION) — the same one `CheckInteractDistance` uses.
// For a group member the client holds no object for, `ReadUnit` falls back to
// the position the group roster keeps. Header-only so callers (UnitPosition,
// UnitDistanceSquared) don't each re-derive the vtable-slot math.

namespace Unit::Position {

using GetPosition_t = float *(__thiscall *)(void *self, float out[3]);

// Calls the position virtual at vtable byte offset `slot` into `out[3]`; the
// returned float* may be `out` (object filled it) or an internal cached
// field, so copy from whichever it hands back.
inline bool ReadVirtual(void *obj, uintptr_t slot, float out[3]) {
    if (obj == nullptr)
        return false;
    auto **vtable = *reinterpret_cast<void ***>(obj);
    const float *p = reinterpret_cast<GetPosition_t>(vtable[slot / 4])(obj, out);
    if (p == nullptr)
        return false;
    if (p != out) {
        out[0] = p[0];
        out[1] = p[1];
        out[2] = p[2];
    }
    return true;
}

// Reads `obj`'s world position into `out[3]` — engine C3Vector order
// {x = north, y = west, z = up}. Returns false for a null object or a unit
// with no known position yet.
inline bool Read(void *obj, float out[3]) { return ReadVirtual(obj, Offsets::OFF_CGOBJECT_VTBL_GET_POSITION, out); }

// Reads `obj`'s position in the space of the transport it rides (its world
// position when it rides none) into `out[3]`.
inline bool ReadLocal(void *obj, float out[3]) {
    return ReadVirtual(obj, Offsets::OFF_CGOBJECT_VTBL_GET_RAW_POSITION, out);
}

// The GUID of the transport `obj` rides (a ship, a zeppelin, a vehicle), or 0.
inline uint64_t TransportGuid(void *obj) {
    if (obj == nullptr)
        return 0;
    auto **vtable = *reinterpret_cast<void ***>(obj);
    using GetTransportGuid_t = uint64_t(__thiscall *)(void *self);
    return reinterpret_cast<GetTransportGuid_t>(vtable[Offsets::OFF_CGOBJECT_VTBL_GET_TRANSPORT_GUID / 4])(obj);
}

// Resolves `token` and reads its world position into `out[3]` and its Map.dbc
// id into `mapID`. A unit the client holds an object for is in the player's
// map. Otherwise a connected party, raid or arena member reads from the group
// roster: whole-yard X/Y, Z = 0, and the map of the zone it reports. Returns
// false when neither has a position.
inline bool ReadUnit(const char *token, float out[3], int &mapID) {
    if (token == nullptr)
        return false;
    if (Read(Unit::ResolveToken(token), out)) {
        mapID = *reinterpret_cast<const int *>(static_cast<uintptr_t>(Offsets::VAR_CURRENT_MAP_ID));
        return true;
    }

    const uint64_t guid = Unit::GuidForToken(token);
    if (guid == 0)
        return false;
    using MemberByGuid_t = const uint8_t *(__cdecl *)(const uint64_t *guid);
    const uint8_t *state = reinterpret_cast<MemberByGuid_t>(Offsets::FUN_PARTY_ROSTER_BY_GUID)(&guid);
    if (state == nullptr)
        return false;
    const uint16_t flags = *reinterpret_cast<const uint16_t *>(state + Offsets::OFF_PARTY_MEMBER_FLAGS);
    if (!(flags & Offsets::PARTY_MEMBER_FLAG_CONNECTED) || (flags & Offsets::PARTY_MEMBER_FLAG_NO_POSITION))
        return false;
    const uint8_t *area = DBC::Record(Offsets::VAR_AREATABLE_DBC_MIN_INDEX, Offsets::VAR_AREATABLE_DBC_MAX_INDEX,
                                      Offsets::VAR_AREATABLE_DBC_INDEX_TABLE,
                                      *reinterpret_cast<const uint16_t *>(state + Offsets::OFF_PARTY_MEMBER_ZONE_ID));
    if (area == nullptr)
        return false;
    mapID = *reinterpret_cast<const int32_t *>(area + Offsets::OFF_AREATABLE_CONTINENT_ID);
    out[0] = *reinterpret_cast<const int16_t *>(state + Offsets::OFF_PARTY_MEMBER_POS_X);
    out[1] = *reinterpret_cast<const int16_t *>(state + Offsets::OFF_PARTY_MEMBER_POS_Y);
    out[2] = 0.0f;
    return true;
}

} // namespace Unit::Position
