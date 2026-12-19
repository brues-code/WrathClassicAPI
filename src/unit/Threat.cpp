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

// The threat-lead readers, as 3.80.2 has them, over the threat list the
// client keeps for each mob (CGUnit_C::m_threats, see Offsets.h):
//
//   UnitThreatPercentageOfLead(unit, mobGUID)   FUN_140E43BC0
//     `unit`'s threat as a percentage of the highest threat of any other
//     entry on the mob's list; 0 when no other entry has any. `unit`'s threat
//     counts only while the mob has a top-threat unit.
//   UnitThreatLeadSituation(unit, mobGUID)      FUN_140E43720
//     nil while the mob has no top-threat unit; 3 when `unit` is not it;
//     otherwise the highest status of any other entry, minus one, at least 0
//     (UnitThreatSituation's scale: how close the next unit is).
//
// Both answer nil when `mobGUID` names no unit in the world. Each argument is
// read as 3.80.2's unit-token reader (FUN_140B296B0) reads it: a string (or a
// number) resolved through the unit-token resolver; anything else, nil
// included, raises the function's usage error.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "storm/List.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Unit::Threat {

namespace {

constexpr const char *kLeadSituationUsage = "Usage: local result = UnitThreatLeadSituation(unit, mobGUID)";
constexpr const char *kPercentageOfLeadUsage = "Usage: local result = UnitThreatPercentageOfLead(unit, mobGUID)";

template <class T> T Field(uintptr_t base, int offset) {
    return *reinterpret_cast<const T *>(base + offset);
}

// Calls `fn(entry)` for each UnitThreat on `mob`'s list.
template <class Fn> void ForEachEntry(uintptr_t mob, Fn fn) {
    const int32_t linkOffset = Field<int32_t>(mob, Offsets::OFF_UNIT_THREAT_LINK_OFFSET);
    uintptr_t entry = Field<uintptr_t>(mob, Offsets::OFF_UNIT_THREAT_HEAD);
    while (Storm::IsNode(entry)) {
        fn(entry);
        entry = Field<uintptr_t>(entry, linkOffset + 4);
    }
}

// Reads `unit` and `mobGUID`, raising the usage error for an argument that is
// not a string. Returns the mob, or 0 when it names no unit in the world.
uintptr_t ReadArgs(void *L, const char *usage, uint64_t &unitGuid) {
    for (int arg = 1; arg <= 2; ++arg)
        if (!Game::Lua::IsString(L, arg))
            Game::Lua::Arg::Usage(L, arg, usage);
    unitGuid = Unit::GuidForToken(Game::Lua::ToString(L, 1));
    const uint64_t mobGuid = Unit::GuidForToken(Game::Lua::ToString(L, 2));
    if (mobGuid == 0)
        return 0;
    return reinterpret_cast<uintptr_t>(Guid::ResolveObject(Guid::Split(mobGuid), Offsets::OBJ_FLAGS_UNIT));
}

int __cdecl Script_UnitThreatPercentageOfLead(void *L) {
    uint64_t unitGuid = 0;
    const uintptr_t mob = ReadArgs(L, kPercentageOfLeadUsage, unitGuid);
    if (mob == 0)
        return 0;

    const bool hasTop = Field<uint64_t>(mob, Offsets::OFF_UNIT_HIGHEST_THREAT_GUID) != 0;
    int64_t threat = 0;
    int64_t lead = 0;
    ForEachEntry(mob, [&](uintptr_t entry) {
        const int64_t value = Field<int32_t>(entry, Offsets::OFF_UNITTHREAT_THREAT);
        if (Field<uint64_t>(entry, Offsets::OFF_UNITTHREAT_GUID) == unitGuid) {
            if (hasTop)
                threat = value;
        } else if (value > lead) {
            lead = value;
        }
    });

    Game::Lua::PushNumber(L, lead == 0 ? 0.0 : static_cast<double>(threat) / static_cast<double>(lead) * 100.0);
    return 1;
}

int __cdecl Script_UnitThreatLeadSituation(void *L) {
    uint64_t unitGuid = 0;
    const uintptr_t mob = ReadArgs(L, kLeadSituationUsage, unitGuid);
    if (mob == 0)
        return 0;

    const uint64_t top = Field<uint64_t>(mob, Offsets::OFF_UNIT_HIGHEST_THREAT_GUID);
    if (top == 0)
        return 0;
    if (unitGuid != top) {
        Game::Lua::PushNumber(L, 3);
        return 1;
    }

    uint8_t best = 1;
    ForEachEntry(mob, [&](uintptr_t entry) {
        if (Field<uint64_t>(entry, Offsets::OFF_UNITTHREAT_GUID) == unitGuid)
            return;
        const uint8_t status = Field<uint8_t>(entry, Offsets::OFF_UNITTHREAT_STATUS);
        if (status > best)
            best = status;
    });

    Game::Lua::PushNumber(L, best - 1);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("UnitThreatPercentageOfLead", &Script_UnitThreatPercentageOfLead);
    Game::Lua::RegisterGlobalFunction("UnitThreatLeadSituation", &Script_UnitThreatLeadSituation);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::Threat
