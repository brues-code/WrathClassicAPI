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

// `UNIT_CONNECTION(unitTarget, isConnected)` — as the 3.80.2 client fires it.
// ClassicAPI has the same event (src/group/MemberEvents.cpp).
//
// 3.80.2 fires it when a group member's online bit flips, once for each token
// naming the member, with the new bit: from its partial stats packet
// (0x141449FF0), after the packet's other unit events; and from its group list
// (0x1417FDAF0), for the members it already had, once the whole roster is
// stored. Its full stats packet and its record refreshes only store the bit.
//
// 3.3.5 keeps the bit in the member's record (FUN_PARTY_ROSTER_BY_GUID), which
// UnitIsConnected reads for a member out of sight:
//   - the stats packet (FUN_PACKET_PARTY_MEMBER_STATS) stores the new record,
//     then hands the old and new ones to FUN_DISPATCH_PARTY_MEMBER_STATS_CHANGES;
//     a post-hook there fires on a flip while the partial packet runs;
//   - the group list (FUN_PACKET_SMSG_GROUP_LIST) rewrites every record; the
//     bits of the members it had before are compared with theirs after it.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "unit/Tokens.h"

#include <cstdint>
#include <vector>

namespace Group::Connection {

namespace {

constexpr const char *kName = "UNIT_CONNECTION";
const Event::Custom::AutoReserve _reserve{kName};

template <typename T> T At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<const T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

// The member's record: party, then raid, then arena; null for anyone else.
const uint8_t *Record(uint64_t guid) {
    using Fn = const uint8_t *(__cdecl *)(const uint64_t *guid);
    return reinterpret_cast<Fn>(Offsets::FUN_PARTY_ROSTER_BY_GUID)(&guid);
}

bool Connected(const uint8_t *record) {
    return (At<uint16_t>(record, Offsets::OFF_PARTY_MEMBER_FLAGS) & Offsets::PARTY_MEMBER_FLAG_CONNECTED) != 0;
}

void Fire(uint64_t guid, bool connected) {
    const int eventID = Event::Custom::Lookup(kName);
    if (eventID < 0)
        return;
    const Unit::Tokens tokens = Unit::CopyTokens(guid);
    for (int i = 0; i < tokens.count; ++i)
        Event::Custom::Fire(eventID, "%s%b", tokens.text[i], connected ? 1 : 0);
}

using Packet_t = int(__cdecl *)(void *param, int msgID, uint32_t time, void *msg);

// ---- the stats packet ---------------------------------------------------------------------

bool g_partialStats = false;
Packet_t g_origStats = nullptr;

int __cdecl Stats_h(void *param, int msgID, uint32_t time, void *msg) {
    g_partialStats = msgID == Offsets::SMSG_PARTY_MEMBER_STATS;
    const int result = g_origStats(param, msgID, time, msg);
    g_partialStats = false;
    return result;
}

using Dispatch_t = void(__cdecl *)(const uint64_t *guid, uint32_t changes, const uint8_t *oldRecord,
                                   const uint8_t *newRecord);
Dispatch_t g_origDispatch = nullptr;

void __cdecl Dispatch_h(const uint64_t *guid, uint32_t changes, const uint8_t *oldRecord, const uint8_t *newRecord) {
    g_origDispatch(guid, changes, oldRecord, newRecord);
    const bool connected = Connected(newRecord);
    if (g_partialStats && connected != Connected(oldRecord) && Record(*guid) != nullptr)
        Fire(*guid, connected);
}

const Game::HookAutoRegister _statsHook{Offsets::FUN_PACKET_PARTY_MEMBER_STATS, reinterpret_cast<void *>(&Stats_h),
                                        reinterpret_cast<void **>(&g_origStats)};
const Game::HookAutoRegister _dispatchHook{Offsets::FUN_DISPATCH_PARTY_MEMBER_STATS_CHANGES,
                                           reinterpret_cast<void *>(&Dispatch_h),
                                           reinterpret_cast<void **>(&g_origDispatch)};

// ---- the group list -----------------------------------------------------------------------

struct Bit {
    uint64_t guid;
    bool connected;
};

// Every party and raid member that has a record, with its bit.
std::vector<Bit> Members() {
    std::vector<Bit> out;
    auto add = [&](uint64_t guid) {
        if (guid == 0)
            return;
        for (const Bit &bit : out)
            if (bit.guid == guid)
                return;
        if (const uint8_t *record = Record(guid))
            out.push_back({guid, Connected(record)});
    };
    const auto *party = reinterpret_cast<const uint64_t *>(static_cast<uintptr_t>(Offsets::VAR_PARTY_MEMBER_GUIDS));
    for (int i = 0; i < Offsets::PARTY_MEMBER_SLOTS; ++i)
        add(party[i]);
    const uint32_t raidCount = At<uint32_t>(nullptr, Offsets::VAR_RAID_NUM_MEMBERS);
    const auto *const *raid =
        reinterpret_cast<const uint8_t *const *>(static_cast<uintptr_t>(Offsets::VAR_RAID_MEMBERS));
    for (uint32_t i = 0; i < raidCount && i < Offsets::RAID_MEMBER_SLOTS; ++i)
        if (raid[i] != nullptr)
            add(At<uint64_t>(raid[i], 0));
    return out;
}

Packet_t g_origGroupList = nullptr;

int __cdecl GroupList_h(void *param, int msgID, uint32_t time, void *msg) {
    const std::vector<Bit> before = Members();
    const int result = g_origGroupList(param, msgID, time, msg);
    for (const Bit &bit : before) {
        const uint8_t *record = Record(bit.guid);
        if (record != nullptr && Connected(record) != bit.connected)
            Fire(bit.guid, !bit.connected);
    }
    return result;
}

const Game::HookAutoRegister _groupListHook{Offsets::FUN_PACKET_SMSG_GROUP_LIST,
                                            reinterpret_cast<void *>(&GroupList_h),
                                            reinterpret_cast<void **>(&g_origGroupList)};

} // namespace

} // namespace Group::Connection
