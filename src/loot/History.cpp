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

// C_LootHistory, kept the way the 3.80.2 client keeps it. Ported from
// ClassicAPI's loot/History.cpp.
//
// 3.3.5 has no loot-history store, but it receives the group-loot roll traffic
// (SMSG_LOOT_START_ROLL, SMSG_LOOT_ROLL per player, SMSG_LOOT_ROLL_WON,
// SMSG_LOOT_ALL_PASSED), which the stock UI only turns into chat lines. We
// co-hook it and keep the store 3.80.2 keeps (WowClassicGM-China.exe):
//
// - Only a roll start adds an item (0x141A90AA0), and only while you are in a
//   party or raid. 3.80.2 adds it once the item's data is loaded (the start
//   handler 0x141539D60 waits for the item cache, then adds); here that is
//   LootRollCalculateReasons, which both of 3.3.5's start paths run at that
//   moment. An item already in the store for the same loot object and slot is
//   deleted first. The new item goes to the front (index 1 = newest), fires
//   FULL_UPDATE, then the store is trimmed.
// - Trim (0x141A90D00): while there are more than numItemsToSave items and
//   the oldest is at least secondsToSave old, drop it; one FULL_UPDATE if any
//   went. It runs only on an add and on SetExpiration; there is no timer. The
//   defaults are 10 items and 600 s.
// - At a roll start the item gets a row for every group member, in group
//   order, with no vote (0x141A900F0). The roll packet (0x141A90F30) finds the
//   row by GUID and stores the vote or the dice result; a GUID with no row
//   changes nothing. Each one fires ROLL_CHANGED(item, player).
// - The result (0x141A915E0; ROLL_WON, ALL_PASSED) is ignored once a winner is
//   set. It marks the item done, sets the winner and sorts the rows
//   (0x141A920F0): the winner, then by the rank table 0x143BB18B8 (need 2,
//   greed 1, pass and disenchant 0), then the higher roll, then group order.
//   The winner's row is not written from the won packet. Then ROLL_COMPLETE.
// - After the add, AUTO_SHOW(rollID, isMasterLoot) for an item that binds
//   when picked up (0x141539B10).
// - Name and class are looked up in the name cache when GetPlayerInfo is
//   called (0x141A91820), not stored with the row.
// - World teardown empties the store with no event.
//
// 3.80.2 marks an item master loot when its roll start carries loot method 2.
// A 3.3.5 server starts no roll under master loot, so isMasterLoot is always
// false, CanMasterLoot answers nothing and GiveMasterLoot does nothing; both
// still raise 3.80.2's usage errors.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "dbc/Store.h"
#include "event/Custom.h"
#include "net/DataStore.h"
#include "time/Clock.h"
#include "unit/Name.h"
#include "unit/Player.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>

namespace Loot::History {

namespace {

template <typename T>
T Read(const void *base, int off) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(base) + off);
}

// rollType values (GetPlayerInfo, LOOT_ROLL_TYPE_*).
constexpr int ROLL_PASS = 0;
constexpr int ROLL_NEED = 1;
constexpr int ROLL_GREED = 2;
constexpr int ROLL_DISENCHANT = 3;

constexpr int kMaxPlayers = Offsets::RAID_MEMBER_SLOTS;

struct PlayerRoll {
    uint64_t guid;
    int order;    // group order at the roll start, the last sort key
    int rollType; // ROLL_*
    int roll;     // dice result, 0 = none
    bool voted;
};

struct HistItem {
    int rollID; // the id START_LOOT_ROLL carries
    uint64_t lootGuid;
    uint32_t slot;
    uint32_t itemID;
    int32_t randomPropertyID;
    uint32_t randomSuffix;
    uint32_t addedMs;
    uint64_t winnerGuid;
    int winnerIdx; // 0-based row of the winner after the sort, -1 for none
    bool isDone;
    PlayerRoll players[kMaxPlayers];
    int playerCount;
};

// Front = newest = index 1.
std::deque<HistItem> g_items;

int g_numItemsToSave = 10;
int g_msToSave = 600000;

constexpr const char *kRollChanged = "LOOT_HISTORY_ROLL_CHANGED";
constexpr const char *kRollComplete = "LOOT_HISTORY_ROLL_COMPLETE";
constexpr const char *kFullUpdate = "LOOT_HISTORY_FULL_UPDATE";
constexpr const char *kAutoShow = "LOOT_HISTORY_AUTO_SHOW";
const Event::Custom::AutoReserve _evRollChanged{kRollChanged};
const Event::Custom::AutoReserve _evRollComplete{kRollComplete};
const Event::Custom::AutoReserve _evFullUpdate{kFullUpdate};
const Event::Custom::AutoReserve _evAutoShow{kAutoShow};

void FireFullUpdate() { Event::Custom::Fire(Event::Custom::Lookup(kFullUpdate), ""); }

// 1-based access, newest first.
HistItem *GetEntry(int index1Based) {
    if (index1Based < 1 || index1Based > static_cast<int>(g_items.size()))
        return nullptr;
    return &g_items[static_cast<size_t>(index1Based - 1)];
}

// The 1-based index of the item for (loot object, slot), or 0.
int Find(uint64_t lootGuid, uint32_t slot) {
    for (size_t i = 0; i < g_items.size(); ++i) {
        if (g_items[i].lootGuid == lootGuid && g_items[i].slot == slot)
            return static_cast<int>(i) + 1;
    }
    return 0;
}

// 0x141A90D00.
void Trim() {
    const uint32_t now = Time::Clock::NowMs();
    bool removed = false;
    while (static_cast<int64_t>(g_items.size()) > g_numItemsToSave &&
           static_cast<int64_t>(now - g_items.back().addedMs) >= g_msToSave) {
        g_items.pop_back();
        removed = true;
    }
    if (removed)
        FireFullUpdate();
}

// The current group, in group order: the raid roster (you included), or you
// and your party.
int CollectGroup(PlayerRoll *out) {
    int n = 0;
    auto add = [&](uint64_t guid) {
        if (guid == 0 || n >= kMaxPlayers)
            return;
        out[n] = PlayerRoll{};
        out[n].guid = guid;
        out[n].order = n;
        ++n;
    };
    const uint32_t raidCount =
        *reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_RAID_NUM_MEMBERS));
    if (raidCount > 0) {
        const auto *const *members = reinterpret_cast<const uint8_t *const *>(
            static_cast<uintptr_t>(Offsets::VAR_RAID_MEMBERS));
        for (uint32_t i = 0; i < raidCount && i < Offsets::RAID_MEMBER_SLOTS; ++i)
            if (members[i] != nullptr)
                add(Read<uint64_t>(members[i], 0));
        return n;
    }
    const auto *party =
        reinterpret_cast<const uint64_t *>(static_cast<uintptr_t>(Offsets::VAR_PARTY_MEMBER_GUIDS));
    bool inParty = false;
    for (int i = 0; i < Offsets::PARTY_MEMBER_SLOTS; ++i)
        inParty = inParty || party[i] != 0;
    if (!inParty)
        return 0;
    add(Unit::LocalPlayerGuid().value());
    for (int i = 0; i < Offsets::PARTY_MEMBER_SLOTS; ++i)
        add(party[i]);
    return n;
}

// 0x141A90AA0, from a started roll whose item is cached. Returns whether an
// item was added.
bool Add(const void *roll) {
    HistItem e{};
    e.playerCount = CollectGroup(e.players);
    if (e.playerCount == 0) // not in a group
        return false;
    e.rollID = Read<int32_t>(roll, Offsets::OFF_LOOTROLL_ID);
    e.lootGuid = Read<uint64_t>(roll, Offsets::OFF_LOOTROLL_LOOT_GUID);
    e.slot = Read<uint32_t>(roll, Offsets::OFF_LOOTROLL_SLOT);
    e.itemID = Read<uint32_t>(roll, Offsets::OFF_LOOTROLL_ITEM_ID);
    e.randomPropertyID = Read<int32_t>(roll, Offsets::OFF_LOOTROLL_RANDOM_PROPERTY_ID);
    e.randomSuffix = Read<uint32_t>(roll, Offsets::OFF_LOOTROLL_RANDOM_SUFFIX);
    e.addedMs = Time::Clock::NowMs();
    e.winnerIdx = -1;

    if (const int old = Find(e.lootGuid, e.slot); old > 0)
        g_items.erase(g_items.begin() + (old - 1));
    g_items.push_front(e);
    return true;
}

// Sorts the rows the way 0x141A920F0 does, by the rank table 0x143BB18B8.
void SortPlayers(HistItem *e) {
    auto rank = [](int rollType) {
        switch (rollType) {
        case ROLL_NEED:
            return 2;
        case ROLL_GREED:
            return 1;
        default:
            return 0;
        }
    };
    const uint64_t winner = e->winnerGuid;
    std::sort(e->players, e->players + e->playerCount,
              [&](const PlayerRoll &a, const PlayerRoll &b) {
                  const bool aWon = winner != 0 && a.guid == winner;
                  const bool bWon = winner != 0 && b.guid == winner;
                  if (aWon != bWon)
                      return aWon;
                  if (rank(a.rollType) != rank(b.rollType))
                      return rank(a.rollType) > rank(b.rollType);
                  if (a.roll != b.roll)
                      return a.roll > b.roll;
                  return a.order < b.order;
              });
    e->winnerIdx = -1;
    for (int i = 0; winner != 0 && i < e->playerCount; ++i) {
        if (e->players[i].guid == winner) {
            e->winnerIdx = i;
            break;
        }
    }
}

// SMSG_LOOT_ROLL. 0x141A90F30. Returns the 1-based item index and writes the
// 1-based row index, or returns 0 when nothing changed.
int RecordRoll(void *msg, int *outPlayerIdx) {
    const uint64_t lootGuid = Net::DataStore::ReadU64(msg);
    const uint32_t slot = Net::DataStore::ReadU32(msg);
    const uint64_t roller = Net::DataStore::ReadU64(msg);
    Net::DataStore::ReadU32(msg); // itemId
    Net::DataStore::ReadU32(msg); // randomSuffix
    Net::DataStore::ReadU32(msg); // randomPropertyId
    const auto rollNumber = static_cast<int8_t>(Net::DataStore::ReadU8(msg));
    const int rollType = Net::DataStore::ReadU8(msg);
    if (Net::DataStore::Overrun(msg))
        return 0;

    const int itemIdx = Find(lootGuid, slot);
    if (itemIdx == 0)
        return 0;
    HistItem *e = GetEntry(itemIdx);
    int row = -1;
    for (int i = 0; i < e->playerCount; ++i) {
        if (e->players[i].guid == roller) {
            row = i;
            break;
        }
    }
    if (row < 0)
        return 0;

    // The cases the engine's own roll chat line (RolledStatsAndName
    // 0x006FA840) tells apart: a negative number is a vote (greed for type 2,
    // disenchant for type 3, else pass); a non-negative number with type 0 is
    // a need vote; anything else is a dice result of that type.
    PlayerRoll &p = e->players[row];
    if (rollNumber < 0) {
        p.rollType = rollType == ROLL_GREED || rollType == ROLL_DISENCHANT ? rollType : ROLL_PASS;
        p.roll = 0;
    } else if (rollType == 0) {
        p.rollType = ROLL_NEED;
        p.roll = 0;
    } else {
        p.rollType = rollType == ROLL_GREED || rollType == ROLL_DISENCHANT ? rollType : ROLL_NEED;
        p.roll = rollNumber;
    }
    p.voted = true;
    *outPlayerIdx = row + 1;
    return itemIdx;
}

// SMSG_LOOT_ROLL_WON / SMSG_LOOT_ALL_PASSED (winner 0). 0x141A915E0. Returns
// the 1-based item index, or 0 when nothing changed.
int RecordComplete(uint64_t lootGuid, uint32_t slot, uint64_t winner) {
    const int itemIdx = Find(lootGuid, slot);
    if (itemIdx == 0)
        return 0;
    HistItem *e = GetEntry(itemIdx);
    if (e->winnerGuid != 0)
        return 0;
    e->isDone = true;
    e->winnerGuid = winner;
    SortPlayers(e);
    return itemIdx;
}

// ---- Engine co-hooks -------------------------------------------------------
// The packet handlers' fields are read with the cursor saved and restored,
// before the original runs. Events fire after it.

using PacketHandler_t = int(__cdecl *)(void *msg);
using CalculateReasons_t = void(__cdecl *)(void *roll, const void *stats);

PacketHandler_t g_origRolled = nullptr;
PacketHandler_t g_origWon = nullptr;
PacketHandler_t g_origAllPassed = nullptr;
CalculateReasons_t g_origCalculateReasons = nullptr;

void __cdecl CalculateReasons_h(void *roll, const void *stats) {
    g_origCalculateReasons(roll, stats);
    if (roll == nullptr || !Add(roll))
        return;
    FireFullUpdate();
    Trim();
    // 0x141539B10: AUTO_SHOW for an item that binds when picked up.
    if (stats != nullptr && Read<uint32_t>(stats, Offsets::OFF_ITEMSTATS_BONDING) == 1)
        Event::Custom::Fire(Event::Custom::Lookup(kAutoShow), "%d%b",
                            Read<int32_t>(roll, Offsets::OFF_LOOTROLL_ID), 0);
}

int __cdecl Rolled_h(void *msg) {
    uint32_t &cursor = Net::DataStore::Cursor(msg);
    const uint32_t saved = cursor;
    int playerIdx = 0;
    const int itemIdx = RecordRoll(msg, &playerIdx);
    cursor = saved;
    const int result = g_origRolled(msg);
    if (itemIdx > 0)
        Event::Custom::Fire(Event::Custom::Lookup(kRollChanged), "%d%d", itemIdx, playerIdx);
    return result;
}

int OnComplete(void *msg, bool won, PacketHandler_t original) {
    uint32_t &cursor = Net::DataStore::Cursor(msg);
    const uint32_t saved = cursor;
    const uint64_t lootGuid = Net::DataStore::ReadU64(msg);
    const uint32_t slot = Net::DataStore::ReadU32(msg);
    uint64_t winner = 0;
    if (won) {
        Net::DataStore::ReadU32(msg); // itemId
        Net::DataStore::ReadU32(msg); // randomSuffix
        Net::DataStore::ReadU32(msg); // randomPropertyId
        winner = Net::DataStore::ReadU64(msg);
    }
    const int itemIdx = Net::DataStore::Overrun(msg) ? 0 : RecordComplete(lootGuid, slot, winner);
    cursor = saved;
    const int result = original(msg);
    if (itemIdx > 0)
        Event::Custom::Fire(Event::Custom::Lookup(kRollComplete), "");
    return result;
}

int __cdecl Won_h(void *msg) { return OnComplete(msg, true, g_origWon); }
int __cdecl AllPassed_h(void *msg) { return OnComplete(msg, false, g_origAllPassed); }

const Game::HookAutoRegister _hookCalculateReasons{
    Offsets::FUN_LOOT_ROLL_CALCULATE_REASONS, reinterpret_cast<void *>(&CalculateReasons_h),
    reinterpret_cast<void **>(&g_origCalculateReasons)};
const Game::HookAutoRegister _hookRolled{Offsets::FUN_LOOT_ROLL_ROLLED,
                                         reinterpret_cast<void *>(&Rolled_h),
                                         reinterpret_cast<void **>(&g_origRolled)};
const Game::HookAutoRegister _hookWon{Offsets::FUN_LOOT_ROLL_WON, reinterpret_cast<void *>(&Won_h),
                                      reinterpret_cast<void **>(&g_origWon)};
const Game::HookAutoRegister _hookAllPassed{Offsets::FUN_LOOT_ROLL_ALL_PASSED,
                                            reinterpret_cast<void *>(&AllPassed_h),
                                            reinterpret_cast<void **>(&g_origAllPassed)};

// World teardown empties the store with no event: a return to the glue
// screens is the end of the world session.
void ClearOnGlueEntry() { g_items.clear(); }

const Game::GlueEntryAutoRegister _glueEntry{&ClearOnGlueEntry};

// ---- Lua surface -----------------------------------------------------------

int __cdecl Script_GetNumItems(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(g_items.size()));
    return 1;
}

// rollID, itemLink, numPlayers, isDone, winnerIdx, isMasterLoot, isCurrency
// (0x141A916D0). Nothing for an index out of range.
int __cdecl Script_GetItem(void *L) {
    if (!Game::Lua::IsNumber(L, 1)) {
        Game::Lua::Error(L, "Usage: GetItem(itemIdx)");
        return 0;
    }
    const HistItem *e = GetEntry(static_cast<int>(Game::Lua::ToNumber(L, 1)));
    if (e == nullptr)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(e->rollID));
    const uint8_t *stats = Cache::Record(Cache::KIND_ITEM, e->itemID);
    if (stats != nullptr) {
        using Hyperlink_t = const char *(__cdecl *)(uint32_t itemID, uint32_t quality,
                                                    int32_t enchant, int32_t randomPropertyID,
                                                    uint32_t seed);
        Game::Lua::PushString(
            L, reinterpret_cast<Hyperlink_t>(Offsets::FUN_ITEM_HYPERLINK_FROM_ID)(
                   e->itemID, Read<uint32_t>(stats, Offsets::OFF_ITEMSTATS_QUALITY), 0,
                   e->randomPropertyID, e->randomSuffix));
    } else {
        Game::Lua::PushNil(L);
    }
    Game::Lua::PushNumber(L, static_cast<double>(e->playerCount));
    Game::Lua::PushBool(L, e->isDone);
    if (e->isDone && e->winnerIdx >= 0)
        Game::Lua::PushNumber(L, static_cast<double>(e->winnerIdx + 1));
    else
        Game::Lua::PushNil(L);
    Game::Lua::PushBool(L, false); // isMasterLoot
    Game::Lua::PushBool(L, false); // isCurrency
    return 7;
}

// name, class, rollType, roll, isWinner, isMe (0x141A91820). Nothing for an
// index out of range.
int __cdecl Script_GetPlayerInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::Error(L, "Usage: GetPlayerInfo(itemIdx, playerIdx)");
        return 0;
    }
    const HistItem *e = GetEntry(static_cast<int>(Game::Lua::ToNumber(L, 1)));
    if (e == nullptr)
        return 0;
    const int p = static_cast<int>(Game::Lua::ToNumber(L, 2)) - 1;
    if (p < 0 || p >= e->playerCount)
        return 0;
    const PlayerRoll &r = e->players[p];

    // Both nil on a name-cache miss; Name-Realm for a player from another
    // realm.
    const Guid::Pair guid = Guid::Split(r.guid);
    if (const uint8_t *rec = Cache::Record(Cache::KIND_PLAYER, r.guid)) {
        const char *name = reinterpret_cast<const char *>(rec + Offsets::OFF_PLAYER_NAME_REC_NAME);
        const char *realm = reinterpret_cast<const char *>(rec + Offsets::OFF_PLAYER_NAME_REC_REALM);
        if (realm[0] != '\0')
            Game::Lua::PushString(L, (std::string(name) + "-" + realm).c_str());
        else
            Game::Lua::PushString(L, name);
        const uint8_t *classRec = DBC::Record(
            Offsets::VAR_CHRCLASSES_DBC_MIN_INDEX, Offsets::VAR_CHRCLASSES_DBC_MAX_INDEX,
            Offsets::VAR_CHRCLASSES_DBC_INDEX_TABLE,
            Read<int32_t>(rec, Offsets::OFF_PLAYER_NAME_REC_CLASS));
        const char *classFile =
            classRec != nullptr ? Read<const char *>(classRec, Offsets::OFF_CHRCLASSES_FILENAME)
                                : nullptr;
        if (classFile != nullptr && classFile[0] != '\0')
            Game::Lua::PushString(L, classFile);
        else
            Game::Lua::PushNil(L);
    } else {
        Unit::Name::Request(guid);
        Game::Lua::PushNil(L);
        Game::Lua::PushNil(L);
    }

    // No vote: nil while the roll is open, pass once it is decided.
    if (r.voted)
        Game::Lua::PushNumber(L, static_cast<double>(r.rollType));
    else if (e->isDone)
        Game::Lua::PushNumber(L, static_cast<double>(ROLL_PASS));
    else
        Game::Lua::PushNil(L);
    // The dice result shows only once the roll is decided.
    if (r.voted && r.roll >= 1 && e->isDone)
        Game::Lua::PushNumber(L, static_cast<double>(r.roll));
    else
        Game::Lua::PushNil(L);
    Game::Lua::PushBool(L, p == e->winnerIdx);
    Game::Lua::PushBool(L, r.guid == Unit::LocalPlayerGuid().value());
    return 6;
}

// 0x141A91B50: no range check, then an immediate trim.
int __cdecl Script_SetExpiration(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsNumber(L, 2)) {
        Game::Lua::Error(L, "Usage: SetExpiration(numItemsToSave, secondsToSave)");
        return 0;
    }
    g_numItemsToSave = static_cast<int>(Game::Lua::ToNumber(L, 1));
    g_msToSave = static_cast<int>(Game::Lua::ToNumber(L, 2) * 1000.0);
    Trim();
    return 0;
}

// 0x141A91BE0.
int __cdecl Script_GetExpiration(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(g_numItemsToSave));
    Game::Lua::PushNumber(L, static_cast<double>(g_msToSave) / 1000.0);
    return 2;
}

// 0x141A91D80 / 0x141A91C30: no item here is master loot, so after the usage
// check CanMasterLoot answers nothing and GiveMasterLoot does nothing.
int __cdecl Script_CanMasterLoot(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsNumber(L, 2))
        Game::Lua::Error(L, "Usage: CanMasterLoot(itemIdx, playerIdx)");
    return 0;
}

int __cdecl Script_GiveMasterLoot(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsNumber(L, 2))
        Game::Lua::Error(L, "Usage: GiveMasterLoot(itemIdx, playerIdx)");
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_LootHistory", "GetNumItems", &Script_GetNumItems);
    Game::Lua::RegisterTableFunction("C_LootHistory", "GetItem", &Script_GetItem);
    Game::Lua::RegisterTableFunction("C_LootHistory", "GetPlayerInfo", &Script_GetPlayerInfo);
    Game::Lua::RegisterTableFunction("C_LootHistory", "SetExpiration", &Script_SetExpiration);
    Game::Lua::RegisterTableFunction("C_LootHistory", "GetExpiration", &Script_GetExpiration);
    Game::Lua::RegisterTableFunction("C_LootHistory", "CanMasterLoot", &Script_CanMasterLoot);
    Game::Lua::RegisterTableFunction("C_LootHistory", "GiveMasterLoot", &Script_GiveMasterLoot);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Loot::History
