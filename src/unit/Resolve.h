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

// Shared unit-token resolution for any module that reads a unit by token. Every
// `unit/*` (and several other) modules otherwise re-declare the same resolver
// typedef and repeat the descriptor null-check; these two inline wrappers are
// the single definition.

namespace Unit {

// Resolves a unit token ("player", "target", "partyN", "raidN", "mouseover", …)
// to its CGUnit object, or nullptr when the token is null / unresolvable / the
// unit is outside the client's object-sync range. The engine's resolver returns
// null (it does not raise) for tokens it can't resolve, so a bad token degrades
// cleanly.
inline void *ResolveToken(const char *token) {
    if (token == nullptr)
        return nullptr;
    using Fn = void *(__cdecl *)(const char *);
    return reinterpret_cast<Fn>(Offsets::FUN_RESOLVE_UNIT_TOKEN)(token);
}

// The engine's Script_GetGUIDFromToken: false when `token` names no unit, else
// the GUID in `out`. With `defaultToTarget` (the engine's own flag, which
// IsItemInRange and UseItemByName pass), a null or empty token names the
// current target; without it, it names nothing.
inline bool TokenToGuid(const char *token, uint64_t &out, bool defaultToTarget) {
    out = 0;
    using Fn = char(__cdecl *)(const char *token, uint64_t *out, char defaultToTarget);
    return reinterpret_cast<Fn>(Offsets::FUN_TOKEN_TO_GUID)(token, &out, defaultToTarget ? 1 : 0) != 0;
}

// The GUID a unit token names, or 0 — the engine's Script_GetGUIDFromToken.
// Unlike ResolveToken it also names a group member outside the client's
// object-sync range, from the group roster.
inline uint64_t GuidForToken(const char *token) {
    uint64_t guid = 0;
    TokenToGuid(token, guid, false);
    return guid;
}

// The unit's UpdateField descriptor (`obj + OFF_UNIT_DESCRIPTOR`) — the block the
// per-field reads (race/class bytes, health, …) index into — or nullptr if `obj`
// is null or its descriptor isn't populated yet (e.g. mid engine-init at first
// login).
inline const uint8_t *Descriptor(const void *obj) {
    if (obj == nullptr)
        return nullptr;
    return *reinterpret_cast<const uint8_t *const *>(
        static_cast<const uint8_t *>(obj) + Offsets::OFF_UNIT_DESCRIPTOR);
}

// Resolve a raw {lo, hi} GUID pair to the unit token that currently refers to it
// ("player", "target", "partyN", "raidN", "arenaN", "pet", "vehicle", "focus",
// "mouseover", "npc", …), or nullptr if no live token maps to it. For
// party/raid/arena tokens the result is a shared engine scratch buffer — copy it
// (e.g. push straight to Lua) before the next engine call. Single-token resolver
// — does NOT see custom tokens other mods inject; use GuidToTokens for those.
inline const char *GuidToToken(const uint32_t guid[2]) {
    using Fn = const char *(__cdecl *)(const uint32_t *guidPair);
    return reinterpret_cast<Fn>(Offsets::FUN_GUID_TO_UNIT_TOKEN)(guid);
}

// All unit-token keywords currently naming `guid`, written into a shared static
// buffer; sets *outCount and returns the token array (or nullptr if the local
// player isn't in world). This is the engine's authoritative list — the same one
// it walks to name a unit when firing UNIT_* events — so the tokens
// Unit::TokenEvents adds there ("nameplateN", the soft tokens) appear here too.
// Copy any entry (push to Lua) before the next engine call.
inline const char *const *GuidToTokens(const uint32_t guid[2], int *outCount) {
    using Fn = const char *const *(__cdecl *)(const uint32_t *guidPair, int *count);
    return reinterpret_cast<Fn>(Offsets::FUN_GUID_TO_UNIT_KEYWORDS)(guid, outCount);
}

// Where a unit's synced stats come from. `Object` = the live in-world object
// (read via its descriptor); `Party`/`Raid` = the group-roster stat cache for a
// member outside the client's object-sync range; `None` = unresolvable.
enum class MemberSource { None, Object, Party, Raid };

struct Member {
    MemberSource source = MemberSource::None;
    // For `Object`, the unit's descriptor (already dereferenced). For `Party` /
    // `Raid`, the roster record. Field layouts differ per source, so the caller
    // reads the stat it wants off `data` using the offsets matching `source`.
    const uint8_t *data = nullptr;
    // For `Object`, the CGUnit itself (for the engine's own stat getters).
    const void *object = nullptr;
};

// Resolve a token to its stats source, walking the same fallthrough the engine's
// per-stat accessors (UnitHealth, UnitPower, …) all repeat: the live object's
// descriptor if the unit is in the client's sync range, else the party then raid
// roster record, else `None`. Lets a feature read a unit's stats whether or not
// the client currently holds a live object for it (e.g. a raid member across the
// zone) off one resolve + roster lookup.
inline Member ResolveMember(const char *token) {
    if (token == nullptr)
        return {};
    void *object = ResolveToken(token);
    if (const uint8_t *desc = Descriptor(object))
        return {MemberSource::Object, desc, object};

    const uint64_t guid = GuidForToken(token);

    using RosterByGuid_t = const uint8_t *(__cdecl *)(const uint64_t *guid);
    if (const uint8_t *rec =
            reinterpret_cast<RosterByGuid_t>(Offsets::FUN_PARTY_ROSTER_BY_GUID)(&guid))
        return {MemberSource::Party, rec};
    if (const uint8_t *rec =
            reinterpret_cast<RosterByGuid_t>(Offsets::FUN_RAID_ROSTER_BY_GUID)(&guid))
        return {MemberSource::Raid, rec};
    return {};
}

} // namespace Unit
