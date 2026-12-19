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

// The C_Item item actions, as 3.80.2 has them (WowClassicGM-China.exe
// 3.80.2.69496). Each reads its arguments as 3.80.2 does and then does what
// 3.3.5's own global of the same name does, through the same engine
// functions. Those functions carry the protection (the use and equip paths ask
// CGGameUI::CanPerformAction), so tainted code is blocked here as it is there.
//
//   UseItemByName(itemInfo [, target])   (FUN_140cea600 / FUN_141ba12e0)
//       uses the player's item of that itemID: an equipped one first, then
//       one in the bags. `target` is a unit token, "cursor", or nothing for
//       the current target; a token that names no unit uses nothing. A ground
//       spell lands at the unit or the cursor (Spell::GroundTarget). An item
//       not cached yet is not used.
//   EquipItemByName(itemInfo [, dstSlot]) (FUN_140ce2090 / FUN_141ba1570)
//       equips the player's item of that itemID, from the bags first: in its
//       own slot, or in equipment slot `dstSlot` (1..19; any other raises
//       "EquipItemByName(): Invalid inventory dstSlot"). Nothing for a locked
//       item, or one already where it would go.
//   PickupItem(itemInfo)                  (FUN_140ce9dc0 / FUN_141ba0f40)
//       puts the item on the cursor, as a link to it (what an action bar
//       takes), after clearing the cursor.
//   DropItemOnUnit(unitGUID)              (FUN_140ce1d00 / FUN_141b9f7d0)
//       drops the item on the cursor on a unit: on the player it equips it,
//       on a friendly player it starts a trade or adds it to the open one,
//       on the player's pet it feeds it. `unitGUID` is a unit token.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "item/Arg.h"
#include "item/Dbc.h"
#include "lua/Arg.h"
#include "spell/GroundTarget.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Item::Use {

namespace {

using FindItemOfType_t = uint8_t *(__thiscall *)(void *bag, int itemID, uint32_t flags);
using FindItemOfTypeAt_t = uint8_t *(__thiscall *)(void *bag, int itemID, uint64_t *container, uint32_t *slot,
                                                    uint32_t flags);
using UseItem_t = int(__thiscall *)(void *item, uint64_t *target, int confirmed);
using AutoEquipItem_t = void(__thiscall *)(void *player, uint64_t container, uint32_t slot, int ignoreBind);
using AutoEquipItemToSlot_t = void(__thiscall *)(void *player, void *item, uint32_t slot, int ignoreBind);
using AutoEquipCursorItem_t = void(__thiscall *)(void *player, int ignoreBind);
using SetCursorVirtualItem_t = void(__cdecl *)(int itemID, int displayID, int slot, int type, int stackSplit);
using ClearCursor_t = void(__cdecl *)(int unlock, int sendEvent);
using UnitPair_t = bool(__thiscall *)(void *player, void *unit);
using IsSoulbound_t = bool(__thiscall *)(const void *item);
using AddCursorItem_t = void(__cdecl *)(bool bound);
using InitiateTrade_t = void(__cdecl *)(uint64_t unit, int);
using GetPet_t = uint64_t(__cdecl *)(int index);
using HandleItemDrop_t = bool(__cdecl *)(void *item, void *unit);

const char kUseUsage[] = "Usage: C_Item.UseItemByName(itemInfo [, target])";

bool Locked(const uint8_t *item) {
    return (*reinterpret_cast<const uint32_t *>(item + Offsets::OFF_ITEM_CLIENT_FLAGS) &
            Offsets::ITEM_CLIENT_FLAG_LOCKED) != 0;
}

// The use itself, run by Spell::GroundTarget::Run, which may have dropped a
// "cursor" target from argument 2.
int __cdecl UseNow(void *L) {
    const int itemID = Item::Arg::Require(L, 1, kUseUsage).itemID;
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    if (itemID == 0 || player == nullptr || Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID)) == nullptr)
        return 0;
    void *bag = player + Offsets::OFF_PLAYER_INVENTORY_MANAGER;
    auto find = reinterpret_cast<FindItemOfType_t>(Offsets::FUN_BAG_FIND_ITEM_OF_TYPE);
    uint8_t *item = find(bag, itemID, Offsets::BAG_SEARCH_EQUIPMENT);
    if (item == nullptr)
        item = find(bag, itemID, Offsets::BAG_SEARCH_BAGS);
    if (item == nullptr)
        item = find(bag, itemID, 0);
    if (item == nullptr)
        return 0;
    const char *token = Game::Lua::IsString(L, 2) ? Game::Lua::ToString(L, 2) : nullptr;
    uint64_t target = 0;
    if (!Unit::TokenToGuid(token, target, true))
        return 0;
    reinterpret_cast<UseItem_t>(Offsets::FUN_ITEM_USE)(item, &target, 0);
    return 0;
}

int __cdecl Script_UseItemByName(void *L) {
    Item::Arg::Require(L, 1, kUseUsage);
    const char *target = nullptr;
    Game::Lua::Arg::String(L, 2, kUseUsage, target, true);
    return Spell::GroundTarget::Run(L, &UseNow);
}

int __cdecl Script_EquipItemByName(void *L) {
    static const char kUsage[] = "Usage: C_Item.EquipItemByName(itemInfo [, dstSlot])";
    const int itemID = Item::Arg::Require(L, 1, kUsage).itemID;
    const bool toSlot = Game::Lua::Type(L, 2) > Game::Lua::TYPE_NIL;
    uint32_t dstSlot = 0;
    if (toSlot) {
        Game::Lua::Arg::Index(L, 2, kUsage, dstSlot);
        if (dstSlot > Offsets::EQUIPPED_LAST)
            return Game::Lua::Error(L, "EquipItemByName(): Invalid inventory dstSlot");
    }
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return 0;
    uint8_t *bag = player + Offsets::OFF_PLAYER_INVENTORY_MANAGER;
    auto find = reinterpret_cast<FindItemOfTypeAt_t>(Offsets::FUN_BAG_FIND_ITEM_OF_TYPE_AT);
    uint64_t container = 0;
    uint32_t slot = 0;
    uint8_t *item = find(bag, itemID, &container, &slot, Offsets::BAG_SEARCH_BAGS);
    if (item == nullptr)
        item = find(bag, itemID, &container, &slot, 0);
    if (item == nullptr || container == 0 || Locked(item))
        return 0;
    // The bag's own GUID (the player's) names the equipment and the backpack.
    const bool inPlayerBag = container == *reinterpret_cast<const uint64_t *>(bag + 8);
    if (!toSlot) {
        if (!inPlayerBag || slot > Offsets::EQUIPPED_LAST)
            reinterpret_cast<AutoEquipItem_t>(Offsets::FUN_PLAYER_AUTO_EQUIP_ITEM)(player, container, slot, 0);
    } else if (!inPlayerBag || slot != dstSlot) {
        reinterpret_cast<AutoEquipItemToSlot_t>(Offsets::FUN_PLAYER_AUTO_EQUIP_ITEM_TO_SLOT)(player, item, dstSlot, 0);
    }
    return 0;
}

int __cdecl Script_PickupItem(void *L) {
    const int itemID = Item::Arg::Require(L, 1, "Usage: C_Item.PickupItem(itemInfo)").itemID;
    const uint8_t *row = itemID > 0 ? Item::Dbc::GetRecord(static_cast<uint32_t>(itemID)) : nullptr;
    const int displayID =
        row != nullptr ? *reinterpret_cast<const int32_t *>(row + Offsets::OFF_ITEMDBC_DISPLAY_INFO_ID) : 0;
    // Clears the cursor, then puts nothing there for itemID 0.
    reinterpret_cast<SetCursorVirtualItem_t>(Offsets::FUN_SET_CURSOR_VIRTUAL_ITEM)(
        itemID > 0 ? itemID : 0, displayID, 0, Offsets::CURSOR_TYPE_ACTIONBAR_ITEM, 0);
    return 0;
}

int __cdecl Script_DropItemOnUnit(void *L) {
    uint64_t guid = 0;
    Game::Lua::Arg::UnitToken(L, 1, "Usage: C_Item.DropItemOnUnit(unitGUID)", guid);
    if (*reinterpret_cast<const int32_t *>(Offsets::VAR_CURSOR_TYPE) != Offsets::CURSOR_TYPE_ITEM)
        return 0;
    const Guid::Pair cursor{*reinterpret_cast<const uint32_t *>(Offsets::VAR_CURSOR_ITEM_GUID_LO),
                            *reinterpret_cast<const uint32_t *>(Offsets::VAR_CURSOR_ITEM_GUID_HI)};
    void *item = Guid::ResolveObject(cursor, Offsets::OBJ_FLAGS_ITEM_ONLY);
    auto *unit = static_cast<uint8_t *>(Guid::ResolveObject(Guid::Split(guid), Offsets::OBJ_FLAGS_UNIT));
    if (item == nullptr || unit == nullptr)
        return 0;
    auto *fields = *reinterpret_cast<const uint8_t *const *>(unit + Offsets::OFF_OBJECT_DESCRIPTORS);
    const uint32_t type = *reinterpret_cast<const uint32_t *>(fields + Offsets::OFF_OBJECT_FIELD_TYPE);
    if ((type & Offsets::TYPEMASK_PLAYER) != 0) {
        void *player = Unit::LocalPlayer();
        if (guid == Unit::LocalPlayerGuid().value()) {
            if (player != nullptr)
                reinterpret_cast<AutoEquipCursorItem_t>(Offsets::FUN_PLAYER_AUTO_EQUIP_CURSOR_ITEM)(player, 0);
        } else if (player != nullptr &&
                   reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_CAN_COOPERATE)(player, unit)) {
            const uint64_t trading = *reinterpret_cast<const uint64_t *>(Offsets::VAR_TRADING_PLAYER_GUID);
            if (trading == guid)
                reinterpret_cast<AddCursorItem_t>(Offsets::FUN_TRADE_ADD_CURSOR_ITEM)(
                    reinterpret_cast<IsSoulbound_t>(Offsets::FUN_ITEM_IS_SOULBOUND)(item));
            else if (trading == 0)
                reinterpret_cast<InitiateTrade_t>(Offsets::FUN_TRADE_INITIATE)(guid, 1);
        }
    }
    if (guid == reinterpret_cast<GetPet_t>(Offsets::FUN_PET_GET_PET)(0) &&
        reinterpret_cast<HandleItemDrop_t>(Offsets::FUN_SPELL_HANDLE_ITEM_DROP)(item, unit))
        reinterpret_cast<ClearCursor_t>(Offsets::FUN_CLEAR_CURSOR)(1, 1);
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "UseItemByName", &Script_UseItemByName);
    Game::Lua::RegisterTableFunction("C_Item", "EquipItemByName", &Script_EquipItemByName);
    Game::Lua::RegisterTableFunction("C_Item", "PickupItem", &Script_PickupItem);
    Game::Lua::RegisterTableFunction("C_Item", "DropItemOnUnit", &Script_DropItemOnUnit);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Use
