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

// Refunds of bought items, as 3.80.2's C_Container has them
// (WowClassicGM-China.exe 3.80.2.69496), by 3.3.5's rules. With isEquipped
// true, slotIndex is an equipment slot (1..19) and containerIndex is read but
// not used.
//
//   GetContainerItemPurchaseInfo(containerIndex, slotIndex, isEquipped)
//                (FUN_140BE8EF0 / FUN_141918940; 3.3.5 0x005D8D80) a table
//                { money, itemCount, refundSeconds, currencyCount, hasEnchants }
//                while the item can be refunded (Item::Purchase::Refundable),
//                nothing otherwise. itemCount counts the item costs,
//                currencyCount the honor and arena point costs. An enchanted
//                item has no refund, so hasEnchants is false; 3.80.2 refunds
//                one and sets it.
//   GetContainerItemPurchaseItem(containerIndex, slotIndex, itemIndex, isEquipped)
//                (FUN_140BE92C0 / FUN_141918B90; 3.3.5 0x005D8F70) item cost
//                `itemIndex`: { iconFileID, itemCount, hyperlink }. The icon is
//                nil for an item the client does not ship, the link "" while
//                the item is uncached (the miss asks for it).
//   GetContainerItemPurchaseCurrency(containerIndex, slotIndex, itemIndex, isEquipped)
//                (FUN_140BE8CA0 / FUN_141918E30) currency cost `itemIndex`:
//                { iconFileID, currencyCount, name }, honor points first, then
//                arena points, with the textures and names 3.3.5's own refund
//                dialog shows.
//   ContainerRefundItemPurchase(containerIndex, slotIndex [, isEquipped])
//                (FUN_140BE74F0; 3.3.5 0x005D91B0) sells the item back to the
//                open merchant (CMSG_ITEM_REFUND). With no merchant, or an
//                item bought without a refund, the error ERR_INTERNAL_BAG_ERROR.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "item/Data.h"
#include "item/Dbc.h"
#include "item/ID.h"
#include "item/Location.h"
#include "item/Purchase.h"
#include "lua/Arg.h"
#include "net/Packet.h"
#include "object/Object.h"
#include "unit/FactionGroup.h"

#include <cstdint>
#include <cstdio>

namespace Container::Purchase {

namespace {

using Cost = Item::Purchase::Cost;
using HyperlinkFromID_t = const char *(__cdecl *)(uint32_t itemID, uint32_t quality, int enchant,
                                                  int randomPropertyID, int seed);
using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);
using DisplayError_t = void(__cdecl *)(int code);

// The item the arguments name: equipment slot `slot0` + 1 when isEquipped, else
// the bag slot.
const uint8_t *ItemAt(int bagID, uint32_t slot0, bool isEquipped) {
    if (!isEquipped)
        return Bag::ItemAt(bagID, slot0);
    return slot0 <= Offsets::EQUIPPED_LAST ? Item::Location::ResolveEquipmentSlot(static_cast<int>(slot0) + 1)
                                           : nullptr;
}

// (containerIndex, slotIndex, itemIndex, isEquipped): the refundable cost of
// the item they name, or null.
const Cost *CostArg(void *L, const char *usage, uint32_t &index0) {
    const int bagID = Bag::BagArg(L, 1, usage);
    uint32_t slot0 = 0;
    Game::Lua::Arg::Index(L, 2, usage, slot0);
    Game::Lua::Arg::Index(L, 3, usage, index0);
    bool isEquipped = false;
    Game::Lua::Arg::Bool(L, 4, usage, isEquipped);
    return Item::Purchase::Refundable(ItemAt(bagID, slot0, isEquipped));
}

const char *Text(const char *name) {
    return reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT)(name, -1, 0);
}

int __cdecl Script_GetContainerItemPurchaseInfo(void *L) {
    static const char kUsage[] =
        "Usage: local info = C_Container.GetContainerItemPurchaseInfo(containerIndex, slotIndex, isEquipped)";
    const int bagID = Bag::BagArg(L, 1, kUsage);
    uint32_t slot0 = 0;
    Game::Lua::Arg::Index(L, 2, kUsage, slot0);
    bool isEquipped = false;
    Game::Lua::Arg::Bool(L, 3, kUsage, isEquipped);
    int secondsLeft = 0;
    const Cost *cost = Item::Purchase::Refundable(ItemAt(bagID, slot0, isEquipped), &secondsLeft);
    if (cost == nullptr)
        return 0;
    int items = 0;
    for (int i = 0; i < Offsets::ITEM_PURCHASE_ITEMS; ++i) {
        if (cost->itemCount[i] > 0)
            ++items;
    }
    Game::Lua::CreateTable(L, 0, 5);
    Game::Lua::SetFieldNumber(L, "money", static_cast<double>(cost->money));
    Game::Lua::SetFieldNumber(L, "itemCount", static_cast<double>(items));
    Game::Lua::SetFieldNumber(L, "refundSeconds", static_cast<double>(secondsLeft));
    Game::Lua::SetFieldNumber(L, "currencyCount",
                              static_cast<double>((cost->honorPoints > 0) + (cost->arenaPoints > 0)));
    Game::Lua::SetFieldBool(L, "hasEnchants", false);
    return 1;
}

int __cdecl Script_GetContainerItemPurchaseItem(void *L) {
    uint32_t index0 = 0;
    const Cost *cost =
        CostArg(L,
                "Usage: local itemInfo = C_Container.GetContainerItemPurchaseItem(containerIndex, slotIndex, "
                "itemIndex, isEquipped)",
                index0);
    if (cost == nullptr)
        return 0;
    for (int i = 0, n = 0; i < Offsets::ITEM_PURCHASE_ITEMS; ++i) {
        if (cost->itemID[i] <= 0 || static_cast<uint32_t>(n++) != index0)
            continue;
        const uint32_t itemID = static_cast<uint32_t>(cost->itemID[i]);
        char icon[260];
        Game::Lua::CreateTable(L, 0, 3);
        if (Item::Dbc::IconPath(itemID, icon, sizeof icon))
            Game::Lua::SetFieldString(L, "iconFileID", icon);
        Game::Lua::SetFieldNumber(L, "itemCount", static_cast<double>(cost->itemCount[i]));
        const uint8_t *stats = Item::Data::Stats(itemID);
        Game::Lua::SetFieldString(
            L, "hyperlink",
            stats != nullptr ? reinterpret_cast<HyperlinkFromID_t>(Offsets::FUN_ITEM_HYPERLINK_FROM_ID)(
                                   itemID, Object::Read<uint32_t>(stats, Offsets::OFF_ITEMSTATS_QUALITY), 0, 0, 0)
                             : "");
        return 1;
    }
    return 0;
}

int __cdecl Script_GetContainerItemPurchaseCurrency(void *L) {
    uint32_t index0 = 0;
    const Cost *cost =
        CostArg(L,
                "Usage: local currencyInfo = C_Container.GetContainerItemPurchaseCurrency(containerIndex, "
                "slotIndex, itemIndex, isEquipped)",
                index0);
    if (cost == nullptr)
        return 0;
    const bool honor = cost->honorPoints > 0;
    if (honor && index0 == 0) {
        Game::Lua::CreateTable(L, 0, 3);
        if (const char *group = Unit::PlayerFactionGroup()) {
            char icon[96];
            std::snprintf(icon, sizeof icon, "Interface\\PVPFrame\\PVP-Currency-%s", group);
            Game::Lua::SetFieldString(L, "iconFileID", icon);
        }
        Game::Lua::SetFieldNumber(L, "currencyCount", static_cast<double>(cost->honorPoints));
        Game::Lua::SetFieldString(L, "name", Text("HONOR_POINTS"));
        return 1;
    }
    if (cost->arenaPoints > 0 && index0 == (honor ? 1u : 0u)) {
        Game::Lua::CreateTable(L, 0, 3);
        Game::Lua::SetFieldString(L, "iconFileID", "Interface\\PVPFrame\\PVP-ArenaPoints-Icon");
        Game::Lua::SetFieldNumber(L, "currencyCount", static_cast<double>(cost->arenaPoints));
        Game::Lua::SetFieldString(L, "name", Text("ARENA_POINTS"));
        return 1;
    }
    return 0;
}

int __cdecl Script_ContainerRefundItemPurchase(void *L) {
    static const char kUsage[] =
        "Usage: C_Container.ContainerRefundItemPurchase(containerIndex, slotIndex [, isEquipped])";
    const int bagID = Bag::BagArg(L, 1, kUsage);
    uint32_t slot0 = 0;
    Game::Lua::Arg::Index(L, 2, kUsage, slot0);
    bool isEquipped = false;
    Game::Lua::Arg::Bool(L, 3, kUsage, isEquipped, true);
    const uint8_t *item = ItemAt(bagID, slot0, isEquipped);
    if (item != nullptr && Object::Read<const void *>(item, Offsets::OFF_ITEM_PURCHASE_DATA) != nullptr &&
        Object::ReadGlobal<uint64_t>(Offsets::VAR_MERCHANT_GUID) != 0)
        Net::Packet::SendUint64(Offsets::CMSG_ITEM_REFUND, Item::ID::GuidOf(item));
    else
        reinterpret_cast<DisplayError_t>(Offsets::FUN_DISPLAY_ERROR)(Offsets::ERR_INTERNAL_BAG_ERROR);
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemPurchaseInfo",
                                     &Script_GetContainerItemPurchaseInfo);
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemPurchaseItem",
                                     &Script_GetContainerItemPurchaseItem);
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemPurchaseCurrency",
                                     &Script_GetContainerItemPurchaseCurrency);
    Game::Lua::RegisterTableFunction("C_Container", "ContainerRefundItemPurchase",
                                     &Script_ContainerRefundItemPurchase);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Purchase
