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

// The cursor's bag-slot calls, as 3.80.2's C_Container has them
// (WowClassicGM-China.exe 3.80.2.69496): its argument readers and errors, then
// what 3.3.5's own global of the same name does, through the same engine calls.
//
//   PickupContainerItem(containerIndex, slotIndex)
//                         (FUN_140BEA0D0; 3.3.5's 0x005D7FF0) with an item on
//                         the cursor, drops it there: back where it came from
//                         puts it down, a split stack splits, anything else
//                         swaps or moves. A merchant's, a loot window's or a
//                         guild vault's item is bought, looted or withdrawn
//                         into the slot (a vault stack fills what the slot's
//                         stack has room for). With an empty cursor, picks the
//                         slot's item up, or with the repair cursor at a
//                         merchant repairs it, or with gift wrap in hand wraps
//                         it. The bank needs a banker.
//   SplitContainerItem(containerIndex, slotIndex, amount)
//                         (FUN_140BEAA40; 0x005D84F0) puts `amount` of the
//                         stack on the cursor, the whole stack for all of it;
//                         nothing for an amount outside 1..stack.
//   ShowContainerSellCursor(containerIndex, slotIndex)
//                         (FUN_140BEA760; 0x005D8BD0) shows the merchant's
//                         sell cursor over an unlocked item, unless a spell is
//                         being aimed or the cursor is not the plain pointer.
//
// None of them acts on a locked item.

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "container/Action.h"
#include "container/Bag.h"
#include "item/ID.h"
#include "item/Instance.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "unit/Player.h"

#include <cstdint>

namespace Container::Pickup {

namespace {

using Object::ReadGlobal;

using ClearCursor_t = void(__cdecl *)(int unlock, int sendEvent);
using LockItem_t = void(__cdecl *)(uint64_t item);
using IsTargeting_t = bool(__cdecl *)();
using StopTargeting_t = void(__cdecl *)();
using SetCursorItem_t = void(__cdecl *)(uint64_t item, uint64_t container, uint32_t slot, int clearUnlock, int split,
                                        int lock);
using Move_t = void(__thiscall *)(void *player, uint64_t item, uint64_t from, uint32_t fromSlot, uint64_t to,
                                  uint32_t toSlot, int count);
using WrapItem_t = void(__thiscall *)(void *player, const uint8_t *item);
using StoreLootInSlot_t = void(__thiscall *)(void *player, uint64_t container, uint32_t slot, uint32_t lootSlot);
using MerchantItem_t = void *(__cdecl *)(int index);
using BuyItemInSlot_t = void(__cdecl *)(uint64_t merchant, void *item, int count, uint64_t container,
                                        uint32_t slot);
using GetBagIndex_t = uint8_t(__thiscall *)(void *player, uint64_t container);
using GuildBankToBag_t = void(__thiscall *)(void *player, int itemID, uint32_t guildBankSlot, uint32_t bag,
                                            uint32_t slot, int count);
using GuildBankCount_t = int(__cdecl *)(int itemID, uint32_t guildBankSlot, int);
using GuildBankUnlock_t = void(__cdecl *)(int itemID, uint32_t guildBankSlot, int);
using SetCursorMode_t = void(__cdecl *)(int mode);

void ClearCursor(int unlock) { reinterpret_cast<ClearCursor_t>(Offsets::FUN_CLEAR_CURSOR)(unlock, 1); }

void LockItem(uint64_t guid) { reinterpret_cast<LockItem_t>(Offsets::FUN_UI_LOCK_ITEM)(guid); }

bool IsTargeting() { return reinterpret_cast<IsTargeting_t>(Offsets::FUN_SPELL_IS_TARGETING)(); }

void StopTargeting() { reinterpret_cast<StopTargeting_t>(Offsets::FUN_SPELL_STOP_TARGETING)(); }

void SetCursorItem(uint64_t item, uint64_t container, uint32_t slot, int split) {
    reinterpret_cast<SetCursorItem_t>(Offsets::FUN_SET_CURSOR_ITEM)(item, container, slot, 1, split, 1);
}

// A slot the bag calls can act on: its bagID, its container and slot there,
// and the item in it (null for none).
struct Target {
    int bagID = 0;
    uint64_t container = 0;
    uint32_t slot = 0;
    const uint8_t *item = nullptr;
};

// Arguments 1 and 2 as 3.80.2 reads them, resolved as 3.3.5's bagID encoder
// (0x005D7380) resolves them. False for a slot it does not name.
bool ReadTarget(void *L, const char *usage, Target &out) {
    const int bagID = Bag::BagArg(L, 1, usage);
    uint32_t slot0 = 0;
    Game::Lua::Arg::Index(L, 2, usage, slot0);
    Bag::View view;
    if (!Bag::ViewFor(bagID, view) || !Bag::HasSlot(view, slot0))
        return false;
    out = {bagID, Bag::ContainerGuid(view), Bag::Linear(view, slot0), Bag::ItemAt(view, slot0)};
    return true;
}

// The cursor's guild vault item dropped on `to`. With a stack of it there, as
// much as fits: the split taken, else the vault's whole stack.
void FromGuildBank(void *player, int itemID, uint32_t from, const Target &to) {
    const uint8_t *record = Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID));
    const int maxStack = record != nullptr ? Object::Read<int32_t>(record, Offsets::OFF_ITEMSTATS_STACK_COUNT) : 0;
    const int here = to.item != nullptr ? Item::ID::FromCGItem(to.item) : 0;
    const int32_t split = ReadGlobal<int32_t>(Offsets::VAR_CURSOR_ITEM_SPLIT);
    int count = 0;
    if (maxStack != 0 && here == 0) {
        count = split;
    } else if (maxStack != 0 && here == itemID) {
        const int room = maxStack - Item::ID::StackCount(to.item);
        const int want = split != 0 ? (split & 0xFF)
                                    : reinterpret_cast<GuildBankCount_t>(Offsets::FUN_GUILD_BANK_ITEM_COUNT)(itemID, from, 0);
        count = want < room ? want : room;
    } else if (here == itemID) {
        ClearCursor(1);
        reinterpret_cast<GuildBankUnlock_t>(Offsets::FUN_GUILD_BANK_UNLOCK_ITEM)(itemID, from, 0);
        return;
    }
    const uint8_t bag = reinterpret_cast<GetBagIndex_t>(Offsets::FUN_PLAYER_GET_BAG_INDEX)(player, to.container);
    reinterpret_cast<GuildBankToBag_t>(Offsets::FUN_PLAYER_GUILD_BANK_TO_BAG)(player, itemID, from, bag,
                                                                              to.slot & 0xFF, count);
    ClearCursor(1);
}

// The cursor's merchant, loot or guild vault item (VAR_CURSOR_VIRTUAL_*)
// dropped on `to`.
void DropVirtual(void *player, const Target &to) {
    const int32_t itemID = ReadGlobal<int32_t>(Offsets::VAR_CURSOR_VIRTUAL_ID);
    const int32_t from = ReadGlobal<int32_t>(Offsets::VAR_CURSOR_VIRTUAL_SLOT);
    switch (ReadGlobal<int32_t>(Offsets::VAR_CURSOR_TYPE)) {
    case Offsets::CURSOR_TYPE_LOOT_ITEM:
        reinterpret_cast<StoreLootInSlot_t>(Offsets::FUN_PLAYER_STORE_LOOT_IN_SLOT)(player, to.container,
                                                                                    to.slot & 0xFF, from & 0xFF);
        break;
    case Offsets::CURSOR_TYPE_MERCHANT_ITEM: {
        const uint64_t merchant = ReadGlobal<uint64_t>(Offsets::VAR_MERCHANT_GUID);
        if (merchant == 0)
            return;
        reinterpret_cast<BuyItemInSlot_t>(Offsets::FUN_MERCHANT_BUY_ITEM_IN_SLOT)(
            merchant, reinterpret_cast<MerchantItem_t>(Offsets::FUN_MERCHANT_GET_ITEM)(from), 1, to.container,
            to.slot & 0xFF);
        break;
    }
    case Offsets::CURSOR_TYPE_GUILD_BANK_ITEM:
        if (ReadGlobal<uint64_t>(Offsets::VAR_GUILD_BANK_GUID) != 0)
            FromGuildBank(player, itemID, static_cast<uint32_t>(from), to);
        return;
    default:
        break;
    }
    ClearCursor(1);
}

// The cursor's bag item `held` dropped on `to`.
void DropHeld(void *player, uint64_t held, const Target &to) {
    const uint64_t here = to.item != nullptr ? Item::ID::GuidOf(to.item) : 0;
    if (here == held) {
        ClearCursor(1);
        return;
    }
    const uint64_t from = ReadGlobal<uint64_t>(Offsets::VAR_CURSOR_ITEM_CONTAINER_GUID);
    const uint32_t fromSlot = ReadGlobal<uint32_t>(Offsets::VAR_CURSOR_ITEM_SLOT);
    const int32_t split = ReadGlobal<int32_t>(Offsets::VAR_CURSOR_ITEM_SPLIT);
    if (split != 0) {
        reinterpret_cast<Move_t>(Offsets::FUN_INVENTORY_SPLIT)(player, held, from, fromSlot, to.container, to.slot,
                                                               split);
        ClearCursor(0);
        return;
    }
    if ((here != 0 && from == 0) || (to.item != nullptr && Item::Instance::IsLocked(to.item)))
        return;
    LockItem(here);
    reinterpret_cast<Move_t>(Offsets::FUN_INVENTORY_SWAP)(player, held, from, fromSlot, to.container, to.slot, 0);
}

// The slot's item clicked with an empty cursor.
void PickUp(void *player, const Target &at) {
    if (IsTargeting())
        StopTargeting();
    if (Action::Repair(player, at.item))
        return;
    if (ReadGlobal<uint64_t>(Offsets::VAR_WRAP_ITEM_GUID) != 0) {
        reinterpret_cast<WrapItem_t>(Offsets::FUN_PLAYER_WRAP_ITEM)(player, at.item);
        return;
    }
    if (Item::Instance::IsLocked(at.item))
        return;
    const uint64_t guid = Item::ID::GuidOf(at.item);
    SetCursorItem(guid, at.container, at.slot, 0);
    LockItem(guid);
}

int __cdecl Script_PickupContainerItem(void *L) {
    Target at;
    if (!ReadTarget(L, "Usage: C_Container.PickupContainerItem(containerIndex, slotIndex)", at))
        return 0;
    void *player = Unit::LocalPlayer();
    if (player == nullptr || !Action::HasControl(player) ||
        (at.bagID == Offsets::BAG_INDEX_BANK && !Bag::BankerOpen()))
        return 0;
    const uint64_t held = ReadGlobal<uint64_t>(Offsets::VAR_CURSOR_ITEM_GUID_LO);
    if (held != 0)
        DropHeld(player, held, at);
    else if (ReadGlobal<int32_t>(Offsets::VAR_CURSOR_VIRTUAL_ID) != 0)
        DropVirtual(player, at);
    else if (at.item != nullptr)
        PickUp(player, at);
    return 0;
}

int __cdecl Script_SplitContainerItem(void *L) {
    static const char kUsage[] = "Usage: C_Container.SplitContainerItem(containerIndex, slotIndex, amount)";
    Target at;
    const bool found = ReadTarget(L, kUsage, at);
    int32_t amount = 0;
    Game::Lua::Arg::Int32(L, 3, kUsage, amount);
    void *player = Unit::LocalPlayer();
    if (!found || at.item == nullptr || player == nullptr || !Action::HasControl(player) ||
        Item::Instance::IsLocked(at.item))
        return 0;
    const int stack = Item::ID::StackCount(at.item);
    if (amount <= 0 || amount > stack)
        return 0;
    ClearCursor(1);
    StopTargeting();
    const uint64_t guid = Item::ID::GuidOf(at.item);
    SetCursorItem(guid, at.container, at.slot, amount == stack ? 0 : amount);
    LockItem(guid);
    return 0;
}

int __cdecl Script_ShowContainerSellCursor(void *L) {
    Target at;
    if (!ReadTarget(L, "Usage: C_Container.ShowContainerSellCursor(containerIndex, slotIndex)", at) ||
        at.item == nullptr || Item::Instance::IsLocked(at.item) || IsTargeting() ||
        ReadGlobal<int32_t>(Offsets::VAR_CURSOR_MODE) != Offsets::CURSOR_MODE_POINT)
        return 0;
    reinterpret_cast<SetCursorMode_t>(Offsets::FUN_CURSOR_SET_MODE)(Offsets::CURSOR_MODE_BUY);
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "PickupContainerItem", &Script_PickupContainerItem);
    Game::Lua::RegisterTableFunction("C_Container", "SplitContainerItem", &Script_SplitContainerItem);
    Game::Lua::RegisterTableFunction("C_Container", "ShowContainerSellCursor", &Script_ShowContainerSellCursor);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Pickup
