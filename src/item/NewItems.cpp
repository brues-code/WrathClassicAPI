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

// `C_NewItems` — which bag items are new, as the 3.80.2 Classic client keeps
// it. Ported from ClassicAPI's src/item/NewItems.cpp.
//
// The store is one set of item GUIDs (3.80.2's `unordered_map<WOWGUID, bool>`
// at 0x1444DEF60) that lives as long as the process: nothing clears it on
// login, logout, a character switch or a loading screen, and nothing takes an
// item out when it leaves the bags. Only `RemoveNewItem` and `ClearAll`
// remove entries.
//
// What adds an item is the item-push packet. 3.80.2's handler
// (FUN_1416961A0) adds the pushed item's GUID for a push to the active
// player, with no test of looted / created / bag, while the set holds fewer
// than 50 entries, and fires `BAG_NEW_ITEMS_UPDATED` (no payload) on every
// add, even for an item that is already new. Its other feed, a server flag on
// the item object (0x200000), and the message it sends the server on a
// removal have no 3.3.5 counterpart.
//
// 3.3.5's push is SMSG_ITEM_PUSH_RESULT (layout at
// Offsets::FUN_PACKET_PLAYER_GROUP_9, read here before the engine's handler).
// It names no item GUID. The server (AzerothCore Player::_StoreItem, then
// Player::SendNewItem) sends the stored item's object at once, then the push;
// the slot that holds the item (a player or bag field) leaves later with the
// map's update flush. So:
//   - a push to a slot names the slot the item went into, which is still
//     empty when the push arrives. The push waits, and is resolved at the end
//     of a frame in which a bag changed (Bag::UpdateDelayed): the item there
//     with the pushed item ID is the new one;
//   - a push onto existing stacks has slot 0xFFFFFFFF, and the stack's new
//     count is in place before the push arrives. The stack of that item ID in
//     that bag whose count rose is the one 3.80.2 flags (its server names the
//     stack the items landed on). To see the rise, the stack counts are kept
//     as they were at the end of the last frame in which a bag changed, with
//     the stacks whose count rose in that frame for a count that came in an
//     earlier frame than its push.
// Only the slots C_NewItems can name take part: the backpack, the bags, the
// keyring and the bank. 3.3.5's currency tokens are items in the player's own
// slots, and the server pushes them there; 3.80.2 has no currency items, so
// they are left out, and do not count toward the 50. Mail and trade send no
// push, so their items are not new.

#include "item/NewItems.h"

#include "Game.h"
#include "Offsets.h"
#include "bag/UpdateDelayed.h"
#include "container/Bag.h"
#include "event/Custom.h"
#include "item/ID.h"
#include "net/DataStore.h"
#include "object/Object.h"
#include "unit/Player.h"

#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Item::NewItems {

namespace {

const char *const kEvtNewItems = "BAG_NEW_ITEMS_UPDATED";
const Event::Custom::AutoReserve _reserve{kEvtNewItems};

// 3.80.2's push handler adds only while the set holds fewer than this many
// entries; items that are gone still count.
constexpr size_t kMaxNew = 50;

// The push's slot when the items went onto existing stacks.
constexpr uint32_t kStackedSlot = 0xFFFFFFFF;

// The push's bag for the player's own slots (INVENTORY_SLOT_BAG_0).
constexpr uint8_t kPlayerBag = 0xFF;

std::unordered_set<uint64_t> g_new;

void Add(uint64_t guid) {
    if (guid == 0 || g_new.size() >= kMaxNew)
        return;
    g_new.insert(guid);
    Event::Custom::Fire(Event::Custom::Lookup(kEvtNewItems), "");
}

// --- where a push lands ------------------------------------------------------

// The player's own slot ranges that C_NewItems names, by bag ID.
struct Range {
    int bagID;
    uint32_t first;
    uint32_t last;
};
constexpr Range kPlayerRanges[] = {
    {Offsets::BAG_INDEX_BACKPACK, Offsets::INVMGR_BACKPACK_FIRST_SLOT, Offsets::INVMGR_BACKPACK_LAST_SLOT},
    {Offsets::BAG_INDEX_BANK, Offsets::INVMGR_BANK_MAIN_FIRST_SLOT, Offsets::INVMGR_BANK_MAIN_LAST_SLOT},
    {Offsets::BAG_INDEX_KEYRING, Offsets::INVMGR_KEYRING_FIRST_SLOT, Offsets::INVMGR_KEYRING_LAST_SLOT},
};

// The bag ID of the bag in player inventory slot `slot`: an equipped bag or a
// bank bag.
bool BagIDOfSlot(uint8_t slot, int &bagID) {
    if (slot >= Offsets::INVMGR_BAG_FIRST_SLOT && slot <= Offsets::INVMGR_BAG_LAST_SLOT)
        bagID = slot - Offsets::INVMGR_BAG_FIRST_SLOT + 1;
    else if (slot >= Offsets::INVMGR_BANK_BAG_FIRST_SLOT && slot <= Offsets::INVMGR_BANK_BAG_LAST_SLOT)
        bagID = slot - Offsets::INVMGR_BANK_BAG_FIRST_SLOT + Offsets::FIRST_BANK_BAG_ID;
    else
        return false;
    return true;
}

// The bag ID and 0-based slot a push to a slot names. False for a slot
// C_NewItems cannot name.
bool PushedSlot(uint8_t bag, uint32_t slot, int &bagID, uint32_t &slot0) {
    if (bag != kPlayerBag) {
        slot0 = slot;
        return BagIDOfSlot(bag, bagID);
    }
    for (const Range &range : kPlayerRanges) {
        if (slot >= range.first && slot <= range.last) {
            bagID = range.bagID;
            slot0 = slot - range.first;
            return true;
        }
    }
    return false;
}

// --- pushes to a slot --------------------------------------------------------

struct Pending {
    uint64_t player; // the push was for this character
    uint8_t bag;     // the packet's bag and slot
    uint32_t slot;
    uint32_t itemID;
    int bagID = 0;   // where the item went
    uint32_t slot0 = 0;
};

std::vector<Pending> g_pending;

// True when the push is resolved: its item is flagged, or another item took
// the slot. A push whose item has not arrived waits.
bool Resolve(const Pending &p) {
    const uint8_t *item = Container::Bag::ItemAt(p.bagID, p.slot0);
    if (item == nullptr)
        return false;
    if (static_cast<uint32_t>(Item::ID::FromCGItem(item)) == p.itemID)
        Add(Object::Guid(item));
    return true;
}

void ResolvePending() {
    const uint64_t player = Unit::LocalPlayerGuid().value();
    for (size_t i = 0; i < g_pending.size();) {
        if (g_pending[i].player != player || Resolve(g_pending[i]))
            g_pending.erase(g_pending.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }
}

// --- pushes onto existing stacks ---------------------------------------------

// The stack count of every item in the bags C_NewItems names at the end of the
// last frame in which a bag changed, and the items whose count rose in that
// frame.
std::unordered_map<uint64_t, int> g_counts;
std::unordered_set<uint64_t> g_rose;

void RefreshCounts() {
    std::unordered_map<uint64_t, int> counts;
    g_rose.clear();
    for (int bagID = Offsets::BAG_INDEX_KEYRING; bagID <= Offsets::LAST_BANK_BAG_ID; ++bagID) {
        Container::Bag::View view;
        if (!Container::Bag::ViewFor(bagID, view))
            continue;
        for (int slot0 = 0; slot0 < view.count; ++slot0) {
            const uint8_t *item = Container::Bag::ItemAt(view, static_cast<uint32_t>(slot0));
            if (item == nullptr)
                continue;
            const uint64_t guid = Object::Guid(item);
            const int count = Item::ID::StackCount(item);
            const auto it = g_counts.find(guid);
            if (it != g_counts.end() && count > it->second)
                g_rose.insert(guid);
            counts[guid] = count;
        }
    }
    g_counts = std::move(counts);
}

// The last stack of `itemID` in bag `bagID`, in slot order, whose count rose
// since the last refresh (`now`; a stack that was not there at the refresh
// gained its whole count since) and at it (`earlier`).
void FindRisen(int bagID, uint32_t itemID, uint64_t &now, uint64_t &earlier) {
    Container::Bag::View view;
    if (!Container::Bag::ViewFor(bagID, view))
        return;
    for (int slot0 = 0; slot0 < view.count; ++slot0) {
        const uint8_t *item = Container::Bag::ItemAt(view, static_cast<uint32_t>(slot0));
        if (item == nullptr || static_cast<uint32_t>(Item::ID::FromCGItem(item)) != itemID)
            continue;
        const uint64_t guid = Object::Guid(item);
        const auto it = g_counts.find(guid);
        if (it == g_counts.end() || Item::ID::StackCount(item) > it->second)
            now = guid;
        else if (g_rose.count(guid) != 0)
            earlier = guid;
    }
}

// The stack a push onto existing stacks landed on, 0 for none found. The
// stack's count came before the push: in this frame, so it rose since the last
// refresh, or in an earlier frame, so it rose at the refresh. The push names
// the bag of the last stack it filled, and the server fills a bag's stacks in
// slot order.
uint64_t LandedStack(uint8_t bag, uint32_t itemID) {
    uint64_t now = 0;
    uint64_t earlier = 0;
    int bagID = 0;
    if (bag == kPlayerBag) {
        for (const Range &range : kPlayerRanges)
            FindRisen(range.bagID, itemID, now, earlier);
    } else if (BagIDOfSlot(bag, bagID)) {
        FindRisen(bagID, itemID, now, earlier);
    }
    return now != 0 ? now : earlier;
}

void OnBagChange() {
    ResolvePending();
    RefreshCounts();
}

const Bag::UpdateDelayed::AutoSubscribe _bagChange{&OnBagChange};

// --- C_NewItems Lua surface --------------------------------------------------

int __cdecl Script_IsNewItem(void *L) {
    const uint8_t *item =
        Container::Bag::ItemArg(L, "Usage: local isNew = C_NewItems.IsNewItem(containerIndex, slotIndex)");
    Game::Lua::PushBool(L, item != nullptr && g_new.count(Object::Guid(item)) != 0);
    return 1;
}

int __cdecl Script_RemoveNewItem(void *L) {
    const uint8_t *item = Container::Bag::ItemArg(L, "Usage: C_NewItems.RemoveNewItem(containerIndex, slotIndex)");
    if (item != nullptr)
        g_new.erase(Object::Guid(item));
    return 0;
}

int __cdecl Script_ClearAll(void *L) {
    (void)L;
    g_new.clear();
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_NewItems", "IsNewItem", &Script_IsNewItem);
    Game::Lua::RegisterTableFunction("C_NewItems", "RemoveNewItem", &Script_RemoveNewItem);
    Game::Lua::RegisterTableFunction("C_NewItems", "ClearAll", &Script_ClearAll);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

void OnItemPushPacket(void *msg) {
    Pending p;
    p.player = Net::DataStore::ReadU64(msg);
    Net::DataStore::ReadU32(msg); // received
    Net::DataStore::ReadU32(msg); // created
    Net::DataStore::ReadU32(msg); // show in chat
    p.bag = Net::DataStore::ReadU8(msg);
    p.slot = Net::DataStore::ReadU32(msg);
    p.itemID = Net::DataStore::ReadU32(msg);
    if (Net::DataStore::Overrun(msg) || p.player == 0 || p.player != Unit::LocalPlayerGuid().value())
        return; // a group member's loot, sent to the whole group
    if (p.slot == kStackedSlot) {
        Add(LandedStack(p.bag, p.itemID));
        return;
    }
    if (!PushedSlot(p.bag, p.slot, p.bagID, p.slot0))
        return;
    // A later push to the same place replaces one still waiting.
    for (Pending &q : g_pending) {
        if (q.player == p.player && q.bag == p.bag && q.slot == p.slot && q.itemID == p.itemID) {
            q = std::move(p);
            return;
        }
    }
    g_pending.push_back(std::move(p));
}

} // namespace Item::NewItems
