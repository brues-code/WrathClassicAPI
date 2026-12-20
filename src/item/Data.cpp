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

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "event/Custom.h"
#include "item/Arg.h"
#include "item/Data.h"
#include "item/ID.h"
#include "item/Location.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Item::Data {

namespace {

// Two completion events, one per kind of request. A load fires the event
// of every kind of request made for the item while it was pending, so an
// item asked for both ways fires both:
//
//   `GET_ITEM_INFO_RECEIVED(itemID, success)` — **implicit** requests: a
//       cache miss in `GetItemInfo` or one of our `C_Item` getters, and
//       the carried-item prefetch. Loads the engine starts for itself
//       (tooltips, chat links) carry no request of ours and fire nothing.
//
//   `ITEM_DATA_LOAD_RESULT(itemID, success)`  — **explicit** requests:
//       `C_Item.RequestLoadItemData(ByID)`.
//
// We inject them via `Event::Custom::AutoReserve` at static-init time;
// they become live after the GameUI post-hook calls
// `Event::Custom::RegisterReservedEvents`.
constexpr const char *kGetItemInfoReceived = "GET_ITEM_INFO_RECEIVED";
constexpr const char *kItemDataLoadResult = "ITEM_DATA_LOAD_RESULT";
const Event::Custom::AutoReserve _reserveGetItemInfoReceived{kGetItemInfoReceived};
const Event::Custom::AutoReserve _reserveItemDataLoadResult{kItemDataLoadResult};

void FireGetItemInfoReceived(int itemID, int success) {
    const int eventID = Event::Custom::Lookup(kGetItemInfoReceived);
    Event::Custom::Fire(eventID, "%d%b", itemID, success);
}

void FireItemDataLoadResult(int itemID, int success) {
    const int eventID = Event::Custom::Lookup(kItemDataLoadResult);
    Event::Custom::Fire(eventID, "%d%b", itemID, success);
}

// The kinds of request, as Cache::Track flags.
constexpr uint32_t kImplicit = 1; // fire GET_ITEM_INFO_RECEIVED on completion
constexpr uint32_t kExplicit = 2; // fire ITEM_DATA_LOAD_RESULT on completion

// Chained at static-init time; zero-initialized ahead of any dynamic init.
LoadObserver *g_loadObservers = nullptr;

// The cache answers every query the server processes, with the record or
// with the server's "no such item" reply: the observers, then each event
// whose kind of request was made while the item was pending.
void OnItemLoaded(uint64_t itemID, bool success, uint32_t flags) {
    for (const LoadObserver *o = g_loadObservers; o != nullptr; o = o->next)
        o->fn(static_cast<uint32_t>(itemID), success);
    if (flags & kImplicit)
        FireGetItemInfoReceived(static_cast<int>(itemID), success ? 1 : 0);
    if (flags & kExplicit)
        FireItemDataLoadResult(static_cast<int>(itemID), success ? 1 : 0);
}

const Cache::Client _cacheClient{Cache::KIND_ITEM, &OnItemLoaded};

bool IsCached(uint32_t itemID) { return Cache::Record(Cache::KIND_ITEM, itemID) != nullptr; }

// Already loaded: an explicit RequestLoadItemData fires its completion
// event synchronously (modern API contract). An implicit warm-up mirrors
// the engine's already-loaded shortcut, which runs no callback, so a cache
// hit fires nothing.
void Track(uint32_t itemID, uint32_t kind) {
    if (Cache::Track(Cache::KIND_ITEM, itemID, kind) && kind == kExplicit)
        FireItemDataLoadResult(static_cast<int>(itemID), 1);
}

// Have we requested the player's carried items this session? The engine
// doesn't query bag item stats on enter-world or bag draw, so on a cold
// cache the bag and paperdoll UI shows "?" until something else asks.
bool g_ownedPrefetched = false;

void TrackID(uint32_t itemID) {
    if (itemID != 0)
        Track(itemID, kImplicit);
}

// Equipment + backpack + the four equipped bags, from the engine inventory
// helpers in `Item::Location`.
void PrefetchOwned() {
    for (int slot = Offsets::EQUIPMENT_SLOT_FIRST; slot <= Offsets::EQUIPMENT_SLOT_LAST; ++slot) {
        const uint8_t *item = Item::Location::ResolveEquipmentSlot(slot);
        if (item != nullptr)
            TrackID(static_cast<uint32_t>(Item::ID::FromCGItem(item)));
    }
    for (int bagID = 0; bagID <= 4; ++bagID) {
        const int n = Item::Location::GetBagNumSlots(bagID);
        for (int slot = 1; slot <= n; ++slot) {
            const uint8_t *item = Item::Location::ResolveBagSlot(bagID, slot);
            if (item != nullptr)
                TrackID(static_cast<uint32_t>(Item::ID::FromCGItem(item)));
        }
    }
}

// The carried items, once per session, in the world. Runs before the frame's
// OnUpdate handlers, so on the first frame in the world it goes ahead of the
// backlog Cache sends at the end of that frame and fits in the cache's first
// throttle window. Gated on a live inventory manager so an early frame
// retries instead of latching an empty walk.
void OnTick() {
    const bool inWorld = *reinterpret_cast<const volatile uint8_t *>(
                             static_cast<uintptr_t>(Offsets::VAR_IN_WORLD)) != 0;
    if (g_ownedPrefetched || !inWorld || Item::Location::PlayerInventoryManager() == nullptr)
        return;
    PrefetchOwned();
    g_ownedPrefetched = true;
}

const Tick::FrameTick::AutoSubscribeBefore _tickSub{&OnTick};

void PrepareForReload() { g_ownedPrefetched = false; }

const Game::ReloadAutoRegister _reload{&PrepareForReload};

int __cdecl Script_IsItemDataCachedByID(void *L) {
    const int itemID =
        Item::Arg::Require(L, 1, "Usage: local isCached = C_Item.IsItemDataCachedByID(itemInfo)")
            .itemID;
    const bool cached =
        itemID > 0 && IsCached(static_cast<uint32_t>(itemID));
    Game::Lua::PushBool(L, cached);
    return 1;
}

// The itemID held at the location argument; raises `usage` when the argument
// is malformed or the location is empty.
int RequireLocationItemID(void *L, const char *usage) {
    return Item::ID::FromCGItem(Item::Location::RequireItem(L, 1, usage));
}

int __cdecl Script_IsItemDataCached(void *L) {
    const int itemID =
        RequireLocationItemID(L, "Usage: local isCached = C_Item.IsItemDataCached(itemLocation)");
    const bool cached =
        itemID > 0 && IsCached(static_cast<uint32_t>(itemID));
    Game::Lua::PushBool(L, cached);
    return 1;
}

// Explicit-request path: completion fires ITEM_DATA_LOAD_RESULT.
int RequestExplicit(int itemID) {
    if (itemID > 0)
        Track(static_cast<uint32_t>(itemID), kExplicit);
    return 0;
}

int __cdecl Script_RequestLoadItemDataByID(void *L) {
    return RequestExplicit(
        Item::Arg::Require(L, 1, "Usage: C_Item.RequestLoadItemDataByID(itemInfo)").itemID);
}

int __cdecl Script_RequestLoadItemData(void *L) {
    return RequestExplicit(
        RequireLocationItemID(L, "Usage: C_Item.RequestLoadItemData(itemLocation)"));
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "IsItemDataCachedByID",
                                     &Script_IsItemDataCachedByID);
    Game::Lua::RegisterTableFunction("C_Item", "RequestLoadItemDataByID",
                                     &Script_RequestLoadItemDataByID);
    Game::Lua::RegisterTableFunction("C_Item", "IsItemDataCached",
                                     &Script_IsItemDataCached);
    Game::Lua::RegisterTableFunction("C_Item", "RequestLoadItemData",
                                     &Script_RequestLoadItemData);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

// Public API — see Data.h. Implicit (transparent) warmup path used by the
// `Script_GetItemInfo` hook and every `GetItem*` getter's cache-miss
// warmup. A cache hit resolves for free; a miss goes to the cache, and
// GET_ITEM_INFO_RECEIVED fires when the response lands.
void WarmCache(uint32_t itemID) { Track(itemID, kImplicit); }

LoadObserver::LoadObserver(Fn f) : fn(f), next(g_loadObservers) { g_loadObservers = this; }

const uint8_t *Stats(uint32_t itemID) {
    if (itemID == 0)
        return nullptr;
    const uint8_t *record = Cache::Record(Cache::KIND_ITEM, itemID);
    if (record == nullptr)
        WarmCache(itemID);
    return record;
}

// Hook for `Script_GetItemInfo`. Pre-warms the cache from arg 1, then
// dispatches to the original. The original still returns nil for cache
// misses (vanilla behavior) but a query is now on its way, so subsequent
// calls return valid data and GET_ITEM_INFO_RECEIVED fires on response
// arrival.
Script_GetItemInfo_t Script_GetItemInfo_o = nullptr;

int __cdecl Script_GetItemInfo_h(void *L) {
    const int itemID = Item::Arg::ResolveItemID(L, 1);
    if (itemID > 0)
        WarmCache(static_cast<uint32_t>(itemID));
    return Script_GetItemInfo_o(L);
}

namespace {

// Auto-warm the item cache on `GetItemInfo(uncached_id)` calls so
// subsequent calls return valid data and `GET_ITEM_INFO_RECEIVED` fires
// when the response arrives. Without this, vanilla `GetItemInfo` returns
// nil for misses and never fires a query, forcing addons to roll their
// own warmup hacks.
const Game::HookAutoRegister _hookreg{
    Offsets::FUN_SCRIPT_GET_ITEM_INFO,
    reinterpret_cast<void *>(&Script_GetItemInfo_h),
    reinterpret_cast<void **>(&Script_GetItemInfo_o)};

} // namespace

} // namespace Item::Data
