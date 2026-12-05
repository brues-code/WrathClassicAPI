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

// `C_CombatLog.GetCurrentEventInfo()` / `CombatLogGetCurrentEventInfo()` —
// returns the fields of the combat-log event currently being processed, in 3.80's
// order: timestamp, subEvent, hideCaster, sourceGUID, sourceName, sourceFlags,
// sourceRaidFlags, destGUID, destName, destFlags, destRaidFlags, followed by the
// sub-event-specific values (spell id/name/school, amounts, and so on).
//
// COMBAT_LOG_EVENT_UNFILTERED's own arguments keep 3.3.5's order (no hideCaster
// and no raid flags), which the stock combat log reads. The accessor inserts the
// three: hideCaster is false, and each raid-flags value is the raid target icon
// bits of the matching unit flags, shifted to 3.80's 0x01..0x80.
//
// The engine builds the payload straight onto the Lua stack for each combat-log
// entry (FUN_CLEU_BUILD_ARGS) and keeps no record to read afterward, so we
// post-hook the builder and copy the values it just pushed into one persistent
// table in the Lua registry; the accessor replays that table. Capture reuses the
// same table every entry (no per-event allocation) and leaves the engine's stack
// exactly as the builder left it, so the values are always current when a
// COMBAT_LOG_EVENT_UNFILTERED handler calls the accessor. The builder's other
// caller, CombatLogGetCurrentEntry (the combat log's cursor), is not captured.

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace CombatLog::CurrentEventInfo {

namespace {

// Registry slot holding the most recently captured payload (a single table,
// reused each capture).
constexpr const char *kRegistryKey = "WrathClassicAPI::CombatLogCurrentEvent";

// Number of values in the last captured payload.
int g_argCount = 0;

// Non-zero while CombatLogGetCurrentEntry runs: its payload is not an event.
int g_cursorDepth = 0;

// The 3.3.5 payload's fixed head: timestamp, subEvent, sourceGUID, sourceName,
// sourceFlags, destGUID, destName, destFlags. The accessor adds three values.
constexpr int kHeadCount = 8;
constexpr int kAddedCount = 3;

// The engine's combat-log argument builder, `int __thiscall(entry, L)`, hooked
// via __fastcall with the customary unused-EDX slot (see Offsets.h).
using BuildArgs_t = int(__fastcall *)(void *entry, void *edx, void *L);
BuildArgs_t BuildArgs_o = nullptr;

using CFunction_t = int(__cdecl *)(void *L);
CFunction_t GetCurrentEntry_o = nullptr;

// The raid-flags value for the unit flags at stack index `idx`.
double RaidFlags(void *L, int idx) {
    const auto flags = static_cast<uint32_t>(static_cast<int64_t>(Game::Lua::ToNumber(L, idx)));
    return static_cast<double>((flags & Offsets::CLEU_RAID_TARGET_MASK) >> Offsets::CLEU_RAID_TARGET_SHIFT);
}

// Copy the top `count` values on `L` — the payload the builder just pushed — into
// the persistent registry table in 3.80's order, without disturbing the stack
// the engine still needs in order to dispatch them.
void Capture(void *L, int count) {
    if (count < kHeadCount) {
        g_argCount = 0;
        return;
    }
    const int top = Game::Lua::GetTop(L);
    if (top < count) { // defensive: the builder always leaves >= count values
        g_argCount = 0;
        return;
    }

    Game::Lua::GetField(L, Game::Lua::REGISTRY_INDEX, kRegistryKey); // push table | nil
    if (Game::Lua::Type(L, -1) != Game::Lua::TYPE_TABLE) {
        Game::Lua::SetTop(L, top); // drop the nil probe
        Game::Lua::CreateTable(L, count + kAddedCount, 0);
        Game::Lua::PushValue(L, -1);
        Game::Lua::SetField(L, Game::Lua::REGISTRY_INDEX, kRegistryKey); // registry[key] = table
    }
    const int tableIdx = Game::Lua::GetTop(L); // the table, now on top
    const int base = top - count;               // payload value i is at base + i
    int out = 0;
    for (int i = 1; i <= count; ++i) {
        Game::Lua::PushValue(L, base + i);        // dup payload value i
        Game::Lua::RawSetI(L, tableIdx, ++out);   // table[out] = value (pops it)
        if (i == 2) {                             // after subEvent: hideCaster
            Game::Lua::PushBool(L, false);
            Game::Lua::RawSetI(L, tableIdx, ++out);
        } else if (i == 5 || i == 8) {            // after each unit's flags
            Game::Lua::PushNumber(L, RaidFlags(L, base + i));
            Game::Lua::RawSetI(L, tableIdx, ++out);
        }
    }
    Game::Lua::SetTop(L, top); // pop the table; restore the payload for the engine
    g_argCount = count + kAddedCount;
}

int __fastcall BuildArgs_h(void *entry, void *edx, void *L) {
    const int count = BuildArgs_o(entry, edx, L);
    if (g_cursorDepth == 0)
        Capture(L, count);
    return count;
}

int __cdecl GetCurrentEntry_h(void *L) {
    ++g_cursorDepth;
    const int n = GetCurrentEntry_o(L);
    --g_cursorDepth;
    return n;
}

int __cdecl Script_CombatLogGetCurrentEventInfo(void *L) {
    const int count = g_argCount;
    if (count <= 0)
        return 0;
    Game::Lua::GetField(L, Game::Lua::REGISTRY_INDEX, kRegistryKey); // push table | nil
    if (Game::Lua::Type(L, -1) != Game::Lua::TYPE_TABLE) {
        Game::Lua::SetTop(L, -2); // pop the non-table
        return 0;
    }
    const int tableIdx = Game::Lua::GetTop(L);
    for (int i = 1; i <= count; ++i)
        Game::Lua::RawGetI(L, tableIdx, i); // push table[i]
    Game::Lua::Remove(L, tableIdx);         // drop the table from beneath the results
    return count;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_CombatLog", "GetCurrentEventInfo",
                                     &Script_CombatLogGetCurrentEventInfo);
    Game::Lua::RegisterGlobalFunction("CombatLogGetCurrentEventInfo",
                                      &Script_CombatLogGetCurrentEventInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::HookAutoRegister _hook{
    Offsets::FUN_CLEU_BUILD_ARGS, reinterpret_cast<void *>(&BuildArgs_h),
    reinterpret_cast<void **>(&BuildArgs_o)};
const Game::HookAutoRegister _cursorHook{
    Offsets::FUN_SCRIPT_COMBAT_LOG_GET_CURRENT_ENTRY, reinterpret_cast<void *>(&GetCurrentEntry_h),
    reinterpret_cast<void **>(&GetCurrentEntry_o)};

} // namespace

} // namespace CombatLog::CurrentEventInfo
