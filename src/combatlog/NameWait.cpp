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

// Combat-log events wait at most kMaxWaitMs for unit names.
//
// The engine holds a combat-log entry until the server answers the name queries
// it needs, and fires entries strictly in order, so an answer that never comes
// (the server drops queries sent during a far teleport) stops COMBAT_LOG_EVENT
// and COMBAT_LOG_EVENT_UNFILTERED for the rest of the session. See the
// "Combat log name wait" block in Offsets.h.
//
// Once per frame, after OnUpdate, the queue head is checked. When it has waited
// kMaxWaitMs since its event, each name it still waits for is denied in its
// cache, as for the server's "no such name" reply: the entry's callbacks fail,
// which clears its pending bits and resumes dispatch, so it fires with
// UNKNOWNOBJECT (the engine's placeholder, already in the entry) for those names.
// The cache drops the request, so the next event naming that unit asks the
// server again instead of waiting on the lost reply. Other entries waiting on the
// same names are released with it. A head still waiting after that (a pending
// bit with no cache request behind it) has its callbacks cancelled and its bits
// cleared, and fires the same way. A head with no bits left that nothing
// dispatched (the aged-out recycle moving onto a finished entry) fires as it is.
// Each dispatch is the engine's own flush, which fires every finished entry after
// the head in order; the check then repeats for the new head.

#include "Offsets.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace CombatLog::NameWait {

namespace {

constexpr int32_t kMaxWaitMs = 2000;

// An entry waits for at most its source, dest and item names.
constexpr int kMaxPendingNames = 3;

enum NameSource : int32_t {
    kPlayer = 1,
    kPet = 2,
    kCreature = 3,
    kGameObject = 4,
    kItem = 5,
};

struct PendingName {
    int32_t type;
    uint64_t guid;
    int32_t id;
};

using CancelPendingCallbacks_t = void(__thiscall *)(void *entry);
using SanitizeGuid_t = void(__stdcall *)(void *guid);
using SendEvents_t = void(__cdecl *)();
using InvalidateGuid_t = void(__thiscall *)(void *cache, uint32_t lo, uint32_t hi);
using InvalidateId_t = void(__thiscall *)(void *cache, int32_t id);

template <typename T> T &At(void *base, uintptr_t offset) {
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(base) + offset);
}

void *QueueHead() {
    return *reinterpret_cast<void **>(Offsets::VAR_COMBAT_LOG_QUEUE_HEAD);
}

// The s_pendingData node a link points at, or nullptr at the end of the list (a
// link tagged with bit 0, or null).
void *PendingNamesNode(uintptr_t link) {
    return (link & 1) != 0 || link == 0 ? nullptr : reinterpret_cast<void *>(link);
}

void InvalidateId(uintptr_t cache, uintptr_t invalidate, int32_t id) {
    reinterpret_cast<InvalidateId_t>(invalidate)(reinterpret_cast<void *>(cache), id);
}

void Deny(const PendingName &name) {
    switch (name.type) {
    case kPlayer:
        reinterpret_cast<InvalidateGuid_t>(Offsets::FUN_PLAYER_NAME_CACHE_INVALIDATE)(
            reinterpret_cast<void *>(Offsets::VAR_PLAYER_NAME_CACHE),
            static_cast<uint32_t>(name.guid), static_cast<uint32_t>(name.guid >> 32));
        break;
    case kPet:
        InvalidateId(Offsets::VAR_PET_NAME_CACHE, Offsets::FUN_PET_NAME_CACHE_INVALIDATE, name.id);
        break;
    case kCreature:
        InvalidateId(Offsets::VAR_CREATURE_CACHE, Offsets::FUN_CREATURE_CACHE_INVALIDATE, name.id);
        break;
    case kGameObject:
        InvalidateId(Offsets::VAR_GAMEOBJECT_CACHE, Offsets::FUN_GAMEOBJECT_CACHE_INVALIDATE,
                     name.id);
        break;
    case kItem:
        InvalidateId(Offsets::VAR_ITEMDB_CACHE, Offsets::FUN_ITEM_CACHE_INVALIDATE, name.id);
        break;
    }
}

// Deny every name `entry` waits for. The names are collected first: the denials
// run the callbacks, which take the nodes off the list and can fire events.
void DenyPendingNames(void *entry) {
    PendingName names[kMaxPendingNames];
    int count = 0;
    const uintptr_t list = Offsets::VAR_COMBAT_LOG_PENDING_NAMES;
    // The terminator's `next` (list + 8) is the first node; each node's is at +4.
    for (void *node = PendingNamesNode(*reinterpret_cast<uintptr_t *>(list + 8));
         node != nullptr && count < kMaxPendingNames;
         node = PendingNamesNode(At<uintptr_t>(node, 4))) {
        if (At<void *>(node, Offsets::OFF_CLPN_ENTRY) != entry)
            continue;
        names[count++] = {At<int32_t>(node, Offsets::OFF_CLPN_TYPE),
                          At<uint64_t>(node, Offsets::OFF_CLPN_GUID),
                          At<int32_t>(node, Offsets::OFF_CLPN_ID)};
    }
    for (int i = 0; i < count; ++i)
        Deny(names[i]);
}

void OnFrame() {
    const uint32_t now = *reinterpret_cast<const uint32_t *>(Offsets::VAR_FRAME_TIME_MS);
    // Each pass fires at least the head, and the flush leaves a waiting head or
    // none, so the loop ends.
    for (void *head = QueueHead(); head != nullptr; head = QueueHead()) {
        uint32_t &mask = At<uint32_t>(head, Offsets::OFF_CLE_PENDING_MASK);
        if (mask != 0) {
            const auto waited =
                static_cast<int32_t>(now - At<uint32_t>(head, Offsets::OFF_CLE_TIMESTAMP));
            if (waited < kMaxWaitMs)
                return;
            DenyPendingNames(head);
            // A cleared mask dispatched the head, which moved the queue on.
            if (QueueHead() != head)
                continue;
            reinterpret_cast<CancelPendingCallbacks_t>(
                Offsets::FUN_CLE_CANCEL_PENDING_CALLBACKS)(head);
            mask = 0;
        }
        const auto sanitize = reinterpret_cast<SanitizeGuid_t>(Offsets::FUN_CLE_SANITIZE_GUID);
        sanitize(static_cast<uint8_t *>(head) + Offsets::OFF_CLE_SOURCE_GUID);
        sanitize(static_cast<uint8_t *>(head) + Offsets::OFF_CLE_DEST_GUID);
        reinterpret_cast<SendEvents_t>(Offsets::FUN_COMBAT_LOG_SEND_EVENTS)();
    }
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

} // namespace

} // namespace CombatLog::NameWait
