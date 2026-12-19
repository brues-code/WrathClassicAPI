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

// C_Item.GetItemUniqueness and GetItemUniquenessByID, as 3.80.2 has them
// (WowClassicGM-China.exe 3.80.2.69496, FUN_140ce7590 / FUN_140ce7860 and its
// FUN_141ba0a00). Both take an itemInfo and read the item's cached stats; an
// item not cached yet answers nothing and starts its query.
//
//   GetItemUniqueness(itemInfo)       limitCategory, limitMax: -1, 1 for a
//                                     unique-equipped item; the ItemLimitCategory
//                                     ID and its quantity for a limited one;
//                                     nothing otherwise, or for a category with
//                                     no row. These are 3.3.5's own
//                                     (Script_GetItemUniqueness, 0x00516ED0):
//                                     3.80.2's pushes two slots it never writes,
//                                     so it answers 0, 0 for every unique item.
//   GetItemUniquenessByID(itemInfo)   isUnique, limitCategoryName,
//                                     limitCategoryCount, limitCategoryID:
//                                     true, nil, nil, nil for a unique-equipped
//                                     item; true and the category's name,
//                                     quantity and ID for a limited one; false,
//                                     nil, nil, nil for neither; nothing for a
//                                     category with no row.

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "item/Arg.h"
#include "item/Data.h"

#include <cstdint>

namespace Item::Uniqueness {

namespace {

uint32_t Field(const uint8_t *record, int offset) {
    return *reinterpret_cast<const uint32_t *>(record + offset);
}

// What an item's stats say about its uniqueness.
struct Limit {
    bool uniqueEquipped = false;
    uint32_t categoryID = 0;
    const uint8_t *category = nullptr; // the ItemLimitCategory.dbc row
};

// False when the item is not cached, or names a category with no row.
bool Read(void *L, const char *usage, Limit &out) {
    const int itemID = Item::Arg::Require(L, 1, usage).itemID;
    const uint8_t *stats = itemID > 0 ? Item::Data::Stats(static_cast<uint32_t>(itemID)) : nullptr;
    if (stats == nullptr)
        return false;
    if ((Field(stats, Offsets::OFF_ITEMSTATS_FLAGS) & Offsets::ITEM_FLAG_UNIQUE_EQUIPPABLE) != 0) {
        out.uniqueEquipped = true;
        return true;
    }
    out.categoryID = Field(stats, Offsets::OFF_ITEMSTATS_ITEM_LIMIT_CATEGORY);
    if (out.categoryID == 0)
        return true;
    out.category = DBC::Record(Offsets::VAR_ITEMLIMITCATEGORY_DBC_MIN_INDEX,
                               Offsets::VAR_ITEMLIMITCATEGORY_DBC_MAX_INDEX,
                               Offsets::VAR_ITEMLIMITCATEGORY_DBC_INDEX_TABLE, static_cast<int>(out.categoryID));
    return out.category != nullptr;
}

int Quantity(const uint8_t *category) {
    return *reinterpret_cast<const int32_t *>(category + Offsets::OFF_ITEMLIMITCATEGORY_QUANTITY);
}

int __cdecl Script_GetItemUniqueness(void *L) {
    Limit limit;
    if (!Read(L, "Usage: local limitCategory, limitMax = C_Item.GetItemUniqueness(itemInfo)", limit))
        return 0;
    if (limit.uniqueEquipped) {
        Game::Lua::PushNumber(L, -1.0);
        Game::Lua::PushNumber(L, 1.0);
        return 2;
    }
    if (limit.category == nullptr)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(limit.categoryID));
    Game::Lua::PushNumber(L, static_cast<double>(Quantity(limit.category)));
    return 2;
}

int __cdecl Script_GetItemUniquenessByID(void *L) {
    Limit limit;
    if (!Read(L,
              "Usage: local isUnique, limitCategoryName, limitCategoryCount, limitCategoryID = "
              "C_Item.GetItemUniquenessByID(itemInfo)",
              limit))
        return 0;
    Game::Lua::PushBool(L, limit.uniqueEquipped || limit.category != nullptr);
    if (limit.category == nullptr) {
        Game::Lua::PushNil(L);
        Game::Lua::PushNil(L);
        Game::Lua::PushNil(L);
        return 4;
    }
    const char *name = *reinterpret_cast<const char *const *>(limit.category + Offsets::OFF_ITEMLIMITCATEGORY_NAME);
    Game::Lua::PushString(L, name != nullptr ? name : "");
    Game::Lua::PushNumber(L, static_cast<double>(Quantity(limit.category)));
    Game::Lua::PushNumber(L, static_cast<double>(limit.categoryID));
    return 4;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemUniqueness", &Script_GetItemUniqueness);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemUniquenessByID", &Script_GetItemUniquenessByID);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Uniqueness
