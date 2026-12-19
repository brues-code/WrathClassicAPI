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

// C_Item.IsEquippedItem and IsEquippedItemType, as 3.80.2 has them
// (WowClassicGM-China.exe 3.80.2.69496, FUN_140ce8800 / FUN_140ce89a0).
//
//   IsEquippedItem(itemInfo)   the player wears an item of that itemID. A name
//                              names its itemID, as every itemInfo does.
//   IsEquippedItemType(type)   the player wears an item of that type: an
//                              inventory type, by its global string key
//                              ("INVTYPE_HEAD") or its text ("Head"), or else
//                              an item class or subclass name ("Mail",
//                              "Shields"). Case is ignored. `type` is a
//                              required cstring.
//
// Both search the equipment as 3.3.5's own Script_IsEquippedItem (0x0051C690)
// and Script_IsEquippedItemType (0x0051C740) do, with its FindItemOfType and
// FindItem matchers, and answer false where those answer nil.

#include "Game.h"
#include "Offsets.h"
#include "item/Arg.h"
#include "lua/Arg.h"
#include "unit/Player.h"

#include <cstdint>

namespace Item::Equipped {

namespace {

using FindItemOfType_t = const void *(__thiscall *)(void *bag, int itemID, uint32_t flags);
using FindItem_t = const void *(__thiscall *)(void *bag, const void *callback, void *param, uint64_t *container,
                                              uint32_t *slot, uint32_t flags);
using StrCmpI_t = int(__stdcall *)(const char *a, const char *b, uint32_t maxChars);
using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);

// The player's bag, or null before the player exists.
void *PlayerBag() {
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    return player != nullptr ? player + Offsets::OFF_PLAYER_INVENTORY_MANAGER : nullptr;
}

// The inventory type `type` names by key or text, -1 for none.
int InventoryTypeNamed(const char *type) {
    auto *keys = reinterpret_cast<const char *const *>(Offsets::VAR_INVTYPE_STRING_TABLE);
    auto cmpI = reinterpret_cast<StrCmpI_t>(Offsets::FUN_SSTR_CMP_I);
    auto cmpUtf8I = reinterpret_cast<StrCmpI_t>(Offsets::FUN_SSTR_CMP_UTF8_I);
    auto getText = reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT);
    for (int i = 0; i <= Offsets::INVTYPE_TABLE_MAX_INDEX; ++i) {
        if (cmpI(type, keys[i], Offsets::STORM_MAX_STR) == 0 ||
            cmpUtf8I(type, getText(keys[i], -1, 0), Offsets::STORM_MAX_STR) == 0)
            return i;
    }
    return -1;
}

int __cdecl Script_IsEquippedItem(void *L) {
    const int itemID = Item::Arg::Require(L, 1, "Usage: local result = C_Item.IsEquippedItem(itemInfo)").itemID;
    void *bag = PlayerBag();
    Game::Lua::PushBool(L, bag != nullptr && reinterpret_cast<FindItemOfType_t>(Offsets::FUN_BAG_FIND_ITEM_OF_TYPE)(
                                                 bag, itemID, Offsets::BAG_SEARCH_EQUIPMENT) != nullptr);
    return 1;
}

int __cdecl Script_IsEquippedItemType(void *L) {
    const char *type = nullptr;
    Game::Lua::Arg::String(L, 1, "Usage: local result = C_Item.IsEquippedItemType(type)", type);
    void *bag = PlayerBag();
    if (bag == nullptr) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    int inventoryType = InventoryTypeNamed(type);
    uint64_t container = 0;
    uint32_t slot = 0;
    auto find = reinterpret_cast<FindItem_t>(Offsets::FUN_BAG_FIND_ITEM);
    const void *item =
        inventoryType > 0
            ? find(bag, reinterpret_cast<const void *>(Offsets::FUN_BAG_MATCH_INVENTORY_TYPE), &inventoryType,
                   &container, &slot, Offsets::BAG_SEARCH_EQUIPMENT)
            : find(bag, reinterpret_cast<const void *>(Offsets::FUN_BAG_MATCH_CLASS_NAME), const_cast<char *>(type),
                   &container, &slot, Offsets::BAG_SEARCH_EQUIPMENT);
    Game::Lua::PushBool(L, item != nullptr);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "IsEquippedItem", &Script_IsEquippedItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsEquippedItemType", &Script_IsEquippedItemType);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Equipped
