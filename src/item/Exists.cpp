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
#include "item/Arg.h"
#include "item/Data.h"
#include "item/Dbc.h"
#include "item/Location.h"

#include <cstdint>

namespace Item::Exists {

namespace {

using GetItemRecord_t = const uint8_t *(__thiscall *)(void *cache, uint32_t itemID,
                                                      const uint64_t *guid, void *callback,
                                                      void *userData, int unused);

const uint8_t *PeekItemRecord(uint32_t itemID) {
    auto fn = reinterpret_cast<GetItemRecord_t>(Offsets::FUN_DBCACHE_ITEMSTATS_GET_RECORD);
    auto *cache = reinterpret_cast<void *>(Offsets::VAR_ITEMDB_CACHE);
    const uint64_t zeroGuid = 0;
    return fn(cache, itemID, &zeroGuid, nullptr, nullptr, 0);
}

// `C_Item.DoesItemExist(emptiableItemLocation)` — true iff the location
// resolves to a populated inventory slot on the active player. An empty slot
// is false; a missing or malformed location raises the usage error.
int __cdecl Script_C_Item_DoesItemExist(void *L) {
    if (!Item::Location::IsWellFormed(L, 1))
        return Game::Lua::ArgError(
            L, 1, "Usage: local itemExists = C_Item.DoesItemExist(emptiableItemLocation)");
    const uint8_t *item = Item::Location::Resolve(L, 1);
    Game::Lua::PushBool(L, item != nullptr);
    return 1;
}

// `C_Item.DoesItemExistByID(itemInfo)` — true iff the itemID names a real
// item. Stock items answer instantly from the client Item.dbc, regardless of
// whether their stats have been queried yet. Items the client doesn't ship
// (server-custom) fall back to the item-stats cache: a miss returns false and
// kicks off the network query, so a follow-up call after
// `GET_ITEM_INFO_RECEIVED` succeeds.
//
// Accepts any of retail's item-arg forms via the shared resolver — item
// ID, item GUID string, item link (or bare "item:NNN"), or an item name
// (of a cached item). Returns false for an argument that names no item; a
// missing or non-number/string argument raises the usage error.
int __cdecl Script_C_Item_DoesItemExistByID(void *L) {
    const int itemID =
        Item::Arg::Require(L, 1, "Usage: local itemExists = C_Item.DoesItemExistByID(itemInfo)")
            .itemID;
    if (itemID <= 0) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    if (Item::Dbc::GetRecord(static_cast<uint32_t>(itemID)) != nullptr) {
        Game::Lua::PushBool(L, true);
        return 1;
    }
    if (PeekItemRecord(static_cast<uint32_t>(itemID)) == nullptr) {
        Item::Data::WarmCache(static_cast<uint32_t>(itemID));
        Game::Lua::PushBool(L, false);
        return 1;
    }
    Game::Lua::PushBool(L, true);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "DoesItemExist", &Script_C_Item_DoesItemExist);
    Game::Lua::RegisterTableFunction("C_Item", "DoesItemExistByID", &Script_C_Item_DoesItemExistByID);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Exists
