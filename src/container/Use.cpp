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

// Using a bag item, as 3.80.2's C_Container has it (WowClassicGM-China.exe
// 3.80.2.69496): its argument readers and errors, then what 3.3.5's own global
// of the same name does, through the same engine calls.
//
//   UseContainerItem(containerIndex, slotIndex [, unitToken, bankType, reagentBankOpen])
//                         (FUN_140BEAC90; 3.3.5's 0x005D8650) a spell being
//                         aimed at an item takes it. Otherwise, in this order:
//                         the repair cursor at a merchant repairs it; a bank
//                         item goes to the bags, and with a banker open a bag
//                         item goes to the bank; an open merchant buys it; the
//                         send-mail tab attaches it; the auctions tab puts it
//                         up; a trade takes it (an enchanting item goes on the
//                         other player's item that will not be traded); an
//                         open guild vault takes it. Else equippable gear that
//                         starts no quest is equipped, and anything else is
//                         used on the unit `unitToken` names (the current
//                         target without one). A token that names no unit uses
//                         nothing. `bankType` (Enum.BankType, 0..2) and
//                         `reagentBankOpen` are read and change nothing: the
//                         bank is the character's.
//   SocketContainerItem(containerIndex, slotIndex)
//                         (FUN_140BEA8A0; 0x005D8B10) opens the socketing
//                         window on an unlocked item with sockets; whether it
//                         did.
//
// The cursor is cleared first, and a locked item is left alone.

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
#include "unit/Resolve.h"

#include <cstdint>

namespace Container::Use {

namespace {

using Object::ReadGlobal;

using ClearCursor_t = void(__cdecl *)(int unlock, int sendEvent);
using LockItem_t = void(__cdecl *)(uint64_t item);
using IsTargeting_t = bool(__cdecl *)();
using StopTargeting_t = void(__cdecl *)();
using CastItemSpell_t = void(__cdecl *)(uint64_t item, int confirmed);
using MoveToBank_t = void(__thiscall *)(void *player, uint64_t container, uint32_t slot);
using SellItem_t = void(__cdecl *)(uint64_t merchant, uint64_t item, int count);
using AttachItem_t = bool(__cdecl *)(int index, uint64_t item, uint64_t container, uint32_t slot);
using CanAuctionItem_t = bool(__cdecl *)(const uint8_t *item, bool showError);
using GetSellItem_t = void(__cdecl *)(uint64_t *item, uint64_t *container, uint8_t *slot);
using SetSellItem_t = void(__cdecl *)(uint64_t item, uint64_t container, uint32_t slot);
using SignalEvent_t = void(__cdecl *)(int eventID, const char *format, ...);
using SpellWithEffect_t = int(__thiscall *)(const uint8_t *item, int effect);
using UseOnTradeTarget_t = void(__cdecl *)(const uint8_t *item);
using AddTradeItem_t = bool(__cdecl *)(uint64_t item, uint64_t container, uint32_t slot);
using DepositItem_t = void(__cdecl *)(uint64_t item, uint64_t container, uint32_t slot);
using SetLastUsedItem_t = void(__cdecl *)(uint64_t item, int itemID);
using InventoryType_t = int(__fastcall *)(const uint8_t *item);
using AutoEquipItem_t = void(__thiscall *)(void *player, uint64_t container, uint32_t slot, int ignoreBind);
using UseItem_t = int(__thiscall *)(uint8_t *item, uint64_t *target, int confirmed);
using SocketCount_t = int(__fastcall *)(const uint8_t *item);
using SocketItem_t = void(__cdecl *)(uint64_t item);

// Enum.BankType's last value (Account).
constexpr uint8_t kMaxBankType = 2;

// The spell effects that make an item an enchanting one in a trade:
// ENCHANT_ITEM, ENCHANT_ITEM_TEMPORARY, ENCHANT_ITEM_PRISMATIC, OPEN_LOCK.
constexpr int kTradeEnchantEffects[] = {53, 54, 156, 33};

void LockItem(uint64_t guid) { reinterpret_cast<LockItem_t>(Offsets::FUN_UI_LOCK_ITEM)(guid); }

void SignalEvent(int eventID) {
    reinterpret_cast<SignalEvent_t>(Offsets::FUN_FRAMESCRIPT_SIGNAL_EVENT_VARARGS)(eventID, nullptr);
}

void SetLastUsedItem(uint64_t guid, int itemID) {
    reinterpret_cast<SetLastUsedItem_t>(Offsets::FUN_UI_SET_LAST_USED_ITEM)(guid, itemID);
}

bool IsTargeting() { return reinterpret_cast<IsTargeting_t>(Offsets::FUN_SPELL_IS_TARGETING)(); }

// The item put up in the auction house's sell slot, the one there before
// released.
void PutUpForAuction(const uint8_t *item, uint64_t guid, uint64_t container, uint32_t slot) {
    if (!reinterpret_cast<CanAuctionItem_t>(Offsets::FUN_AUCTION_CAN_AUCTION_ITEM)(item, true))
        return;
    uint64_t previous = 0;
    uint64_t previousContainer = 0;
    uint8_t previousSlot = 0;
    reinterpret_cast<GetSellItem_t>(Offsets::FUN_AUCTION_GET_SELL_ITEM)(&previous, &previousContainer, &previousSlot);
    if (previous != 0)
        reinterpret_cast<LockItem_t>(Offsets::FUN_UI_UNLOCK_ITEM)(previous);
    LockItem(guid);
    reinterpret_cast<SetSellItem_t>(Offsets::FUN_AUCTION_SET_SELL_ITEM)(guid, container, slot & 0xFF);
    SignalEvent(Offsets::EVENT_NEW_AUCTION_UPDATE);
}

// The item offered in the open trade.
void Trade(const uint8_t *item, uint64_t guid, uint64_t container, uint32_t slot) {
    bool enchants = false;
    if (ReadGlobal<int32_t>(Offsets::VAR_TRADE_TARGET_ITEM_ID) != 0) {
        for (const int effect : kTradeEnchantEffects)
            enchants = enchants ||
                       reinterpret_cast<SpellWithEffect_t>(Offsets::FUN_ITEM_GET_ENCHANTMENT_SPELL)(item, effect) != 0;
    }
    if (enchants)
        reinterpret_cast<UseOnTradeTarget_t>(Offsets::FUN_TRADE_USE_ITEM_ON_TARGET)(item);
    else
        reinterpret_cast<AddTradeItem_t>(Offsets::FUN_TRADE_ADD_ITEM)(guid, container, slot & 0xFF);
}

// A bag item used with no bank open: wherever an open window takes it, else
// equipped or used.
void UseOutsideBank(void *player, uint8_t *item, uint64_t container, uint32_t slot, uint64_t target) {
    const uint64_t guid = Item::ID::GuidOf(item);
    const int itemID = Item::ID::FromCGItem(item);
    const uint64_t merchant = ReadGlobal<uint64_t>(Offsets::VAR_MERCHANT_GUID);
    if (merchant != 0) {
        reinterpret_cast<SellItem_t>(Offsets::FUN_MERCHANT_SELL_ITEM)(merchant, guid, 0);
        LockItem(guid);
        return;
    }
    if (ReadGlobal<uint8_t>(Offsets::VAR_SEND_MAIL_SHOWING) != 0 &&
        ReadGlobal<uint64_t>(Offsets::VAR_MAILBOX_GUID) != 0) {
        reinterpret_cast<AttachItem_t>(Offsets::FUN_MAIL_ATTACH_ITEM)(-1, guid, container, slot & 0xFF);
        return;
    }
    if (ReadGlobal<uint8_t>(Offsets::VAR_AUCTIONS_TAB_SHOWING) != 0 &&
        ReadGlobal<uint64_t>(Offsets::VAR_AUCTIONEER_GUID) != 0) {
        PutUpForAuction(item, guid, container, slot);
        return;
    }
    if (ReadGlobal<uint64_t>(Offsets::VAR_TRADING_PLAYER_GUID) != 0) {
        Trade(item, guid, container, slot);
        return;
    }
    if (ReadGlobal<uint64_t>(Offsets::VAR_GUILD_BANK_GUID) != 0) {
        reinterpret_cast<DepositItem_t>(Offsets::FUN_GUILD_BANK_DEPOSIT_ITEM)(guid, container, slot);
        SetLastUsedItem(guid, itemID);
        return;
    }
    const uint8_t *record = Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID));
    if (reinterpret_cast<InventoryType_t>(Offsets::FUN_ITEM_DBC_INVENTORY_TYPE)(item) != 0 &&
        (record == nullptr || Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_START_QUEST) == 0)) {
        if (Action::HasControl(player))
            reinterpret_cast<AutoEquipItem_t>(Offsets::FUN_PLAYER_AUTO_EQUIP_ITEM)(player, container, slot, 0);
        return;
    }
    if (record != nullptr && Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_CLASS) == Offsets::ITEM_CLASS_GLYPH)
        SignalEvent(Offsets::EVENT_USE_GLYPH);
    reinterpret_cast<UseItem_t>(Offsets::FUN_ITEM_USE)(item, &target, 0);
}

int __cdecl Script_UseContainerItem(void *L) {
    static const char kUsage[] =
        "Usage: C_Container.UseContainerItem(containerIndex, slotIndex [, unitToken, bankType, reagentBankOpen])";
    const int bagID = Bag::BagArg(L, 1, kUsage);
    uint32_t slot0 = 0;
    Game::Lua::Arg::Index(L, 2, kUsage, slot0);
    const char *token = nullptr;
    Game::Lua::Arg::String(L, 3, kUsage, token, true);
    if (Game::Lua::Type(L, 4) > Game::Lua::TYPE_NIL) {
        uint8_t bankType = 0;
        Game::Lua::Arg::Enum8(L, 4, kUsage, kMaxBankType, bankType);
    }
    bool reagentBankOpen = false;
    Game::Lua::Arg::Bool(L, 5, kUsage, reagentBankOpen, true);

    void *player = Unit::LocalPlayer();
    Bag::View view;
    uint64_t target = 0;
    if (player == nullptr || !Bag::ViewFor(bagID, view) || !Bag::HasSlot(view, slot0) ||
        !Unit::TokenToGuid(token, target, true))
        return 0;
    reinterpret_cast<ClearCursor_t>(Offsets::FUN_CLEAR_CURSOR)(1, 1);
    auto *item = const_cast<uint8_t *>(Bag::ItemAt(view, slot0));
    if (item == nullptr || Item::Instance::IsLocked(item))
        return 0;
    const uint64_t guid = Item::ID::GuidOf(item);
    if (IsTargeting() && !reinterpret_cast<IsTargeting_t>(Offsets::FUN_SPELL_CAN_TARGET_ITEM)())
        reinterpret_cast<StopTargeting_t>(Offsets::FUN_SPELL_STOP_TARGETING)();
    if (IsTargeting()) {
        reinterpret_cast<CastItemSpell_t>(Offsets::FUN_UI_CAST_ITEM_SPELL)(guid, 0);
        return 0;
    }
    if (Action::Repair(player, item))
        return 0;
    const uint64_t container = Bag::ContainerGuid(view);
    const uint32_t slot = Bag::Linear(view, slot0);
    if (Bag::IsBank(bagID)) {
        reinterpret_cast<MoveToBank_t>(Offsets::FUN_PLAYER_AUTO_STORE_BANK_ITEM)(player, container, slot);
    } else if (Bag::BankerOpen()) {
        reinterpret_cast<MoveToBank_t>(Offsets::FUN_PLAYER_AUTO_BANK_ITEM)(player, container, slot);
    } else {
        UseOutsideBank(player, item, container, slot, target);
        return 0;
    }
    SetLastUsedItem(guid, Item::ID::FromCGItem(item));
    LockItem(guid);
    return 0;
}

int __cdecl Script_SocketContainerItem(void *L) {
    const uint8_t *item =
        Bag::ItemArg(L, "Usage: local success = C_Container.SocketContainerItem(containerIndex, slotIndex)");
    const bool success = item != nullptr && !Item::Instance::IsLocked(item) &&
                         reinterpret_cast<SocketCount_t>(Offsets::FUN_ITEM_GET_SOCKET_COUNT)(item) != 0;
    if (success)
        reinterpret_cast<SocketItem_t>(Offsets::FUN_ITEM_SOCKET_ITEM)(Item::ID::GuidOf(item));
    Game::Lua::PushBool(L, success);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "UseContainerItem", &Script_UseContainerItem);
    Game::Lua::RegisterTableFunction("C_Container", "SocketContainerItem", &Script_SocketContainerItem);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Use
