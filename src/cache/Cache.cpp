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

#include "cache/Cache.h"

#include "Game.h"
#include "Offsets.h"
#include "net/Packet.h"
#include "tick/FrameTick.h"

#include <unordered_map>
#include <vector>

namespace Cache {

namespace {

// Load callback — `__cdecl(id, guid, param, success)`, 4 args / 16 bytes,
// caller-cleaned (DBCache::AddItem / DenyItem dispatch). `id` is the key
// folded to 32 bits, so a GUID key's high dword is lost; `guid` is the GUID
// stored on the callback node by GetRecord. `success` is a C++ bool, so only
// its low byte is defined.
using LoadCallback = void(__cdecl *)(int32_t id, const uint64_t *guid, void *param, int success);

// DBCache<T, int32_t>::GetRecord —
// `__thiscall(this, key, const WOWGUID *guid, callback, param, bool unique)`.
using GetIntRecord_t = const uint8_t *(__thiscall *)(void *cache, uint32_t key,
                                                     const uint64_t *guid, LoadCallback callback,
                                                     void *param, int unique);
// DBCache<NameCache, uint64_t>::GetRecord — the same with the 8-byte key on
// the stack as two dwords.
using GetGuidRecord_t = const uint8_t *(__thiscall *)(void *cache, uint32_t keyLo, uint32_t keyHi,
                                                      const uint64_t *guid, LoadCallback callback,
                                                      void *param, int unique);

struct KindInfo {
    uintptr_t getRecord;
    uintptr_t cache;
    uint32_t queryOpcode; // payload: the key
    bool guidKey;
};

constexpr KindInfo kKinds[KIND_COUNT] = {
    {Offsets::FUN_DBCACHE_ITEMSTATS_GET_RECORD, Offsets::VAR_ITEMDB_CACHE,
     Offsets::OPCODE_CMSG_ITEM_QUERY_SINGLE, false},
    {Offsets::FUN_DBCACHE_QUEST_GET_RECORD, Offsets::VAR_QUEST_CACHE,
     Offsets::OPCODE_CMSG_QUEST_QUERY, false},
    {Offsets::FUN_PLAYER_NAME_CACHE_GET, Offsets::VAR_PLAYER_NAME_CACHE,
     Offsets::OPCODE_CMSG_NAME_QUERY, true},
};

// GetRecord on the kind's cache. With `callback == nullptr`, only the lookup.
// With one, also attaches it to the entry (once: `unique` skips a
// callback/param pair already attached) and, for a new entry, sends the
// query. `param` carries the kind back to the callback. A GUID key goes in as
// the node's GUID too, so the callback gets the whole key back; no cache here
// sends the node's GUID to the server (sendRequester = false).
const uint8_t *GetRecord(Kind kind, uint64_t key, LoadCallback callback) {
    const KindInfo &info = kKinds[kind];
    void *cache = reinterpret_cast<void *>(info.cache);
    void *param = reinterpret_cast<void *>(static_cast<uintptr_t>(kind));
    if (info.guidKey)
        return reinterpret_cast<GetGuidRecord_t>(info.getRecord)(
            cache, static_cast<uint32_t>(key), static_cast<uint32_t>(key >> 32), &key, callback,
            param, /*unique=*/1);
    const uint64_t none = 0;
    return reinterpret_cast<GetIntRecord_t>(info.getRecord)(cache, static_cast<uint32_t>(key),
                                                            &none, callback, param, /*unique=*/1);
}

bool InWorld() {
    return *reinterpret_cast<const volatile uint8_t *>(
               static_cast<uintptr_t>(Offsets::VAR_IN_WORLD)) != 0;
}

struct Request {
    uint32_t flags = 0;
    bool sent = false; // our callback is attached and the cache has the query
};

std::unordered_map<uint64_t, Request> g_requests[KIND_COUNT];
DoneFn g_done[KIND_COUNT] = {};
bool g_wasInWorld = false;

// Reports and forgets `key`, if tracked. Erases before reporting, so a
// handler that asks for the key again starts fresh.
void Complete(Kind kind, uint64_t key, bool success) {
    auto &requests = g_requests[kind];
    const auto it = requests.find(key);
    if (it == requests.end())
        return;
    const uint32_t flags = it->second.flags;
    requests.erase(it);
    if (g_done[kind] != nullptr)
        g_done[kind](key, success, flags);
}

void __cdecl OnLoaded(int32_t id, const uint64_t *guid, void *param, int success) {
    const auto kind = static_cast<Kind>(reinterpret_cast<uintptr_t>(param));
    const uint64_t key = kKinds[kind].guidKey ? *guid : static_cast<uint32_t>(id);
    Complete(kind, key, (success & 0xFF) != 0);
}

void Send(Kind kind, uint64_t key) {
    g_requests[kind][key].sent = true;
    // Loaded between the request and now (a response that was already on its
    // way): the cache won't call back for a loaded entry.
    if (GetRecord(kind, key, &OnLoaded) != nullptr)
        Complete(kind, key, true);
}

void SendQuery(Kind kind, uint64_t key) {
    const KindInfo &info = kKinds[kind];
    if (info.guidKey)
        Net::Packet::SendUint64(info.queryOpcode, key);
    else
        Net::Packet::SendUint32(info.queryOpcode, static_cast<uint32_t>(key));
}

std::vector<uint64_t> Keys(Kind kind, bool sent) {
    std::vector<uint64_t> keys;
    for (const auto &[key, request] : g_requests[kind])
        if (request.sent == sent)
            keys.push_back(key);
    return keys;
}

// On the first frame in the world: re-ask for queries a loading screen
// swallowed, then send everything that waited.
void OnTick() {
    const bool inWorld = InWorld();
    const bool entered = inWorld && !g_wasInWorld;
    g_wasInWorld = inWorld;
    if (!entered)
        return;
    for (int k = 0; k < KIND_COUNT; ++k) {
        const auto kind = static_cast<Kind>(k);
        for (const uint64_t key : Keys(kind, /*sent=*/true)) {
            if (GetRecord(kind, key, nullptr) != nullptr)
                Complete(kind, key, true);
            else
                SendQuery(kind, key);
        }
        for (const uint64_t key : Keys(kind, /*sent=*/false))
            Send(kind, key);
    }
}

const Tick::FrameTick::AutoSubscribe _tickSub{&OnTick};

// The Lua state is going away (/reload or logout), and with it every
// listener for the events the clients owe. A callback still attached to a
// cache entry finds nothing here and does nothing; a request for the same
// key from the new UI reuses it.
void PrepareForReload() {
    for (auto &requests : g_requests)
        requests.clear();
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

} // namespace

Client::Client(Kind kind, DoneFn done) { g_done[kind] = done; }

const uint8_t *Record(Kind kind, uint64_t key) {
    if (key == 0)
        return nullptr;
    return GetRecord(kind, key, nullptr);
}

bool Track(Kind kind, uint64_t key, uint32_t flags) {
    if (key == 0)
        return false;
    if (GetRecord(kind, key, nullptr) != nullptr)
        return true;
    Request &request = g_requests[kind][key];
    request.flags |= flags;
    if (!request.sent && InWorld())
        Send(kind, key);
    return false;
}

} // namespace Cache
