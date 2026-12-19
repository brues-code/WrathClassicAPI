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

// The C_Item confirmations, as 3.80.2 has them (WowClassicGM-China.exe
// 3.80.2.69496): the answers to the dialogs the game opens before an item use
// or an enchant it would otherwise not do. Each does what 3.3.5's own global
// of the same name does, through the same engine functions (so a cast they
// make is protected as the global's is):
//
//   ConfirmBindOnUse()       (FUN_140ce14e0) uses the item USE_BIND_CONFIRM
//   ConfirmOnUse()           asked about. 3.80.2's ConfirmOnUse (FUN_140ce16d0)
//   ConfirmNoRefundOnUse()   and ConfirmNoRefundOnUse (FUN_140ce1690) confirm
//                            the same pending use; this client asks only for
//                            a bind.
//   BindEnchant()            (FUN_140ce12d0) casts the pending enchant that
//   ActionBindsItem()        would bind the item (BIND_ENCHANT); 3.80.2's
//                            ActionBindsItem (FUN_140ce1290) is the same call.
//   ReplaceEnchant()         (FUN_140ce9e80) casts the pending enchant over
//                            the item's enchant (REPLACE_ENCHANT).
//   ReplaceTradeEnchant()    (FUN_140cea020) the same on the trade's item
//                            (TRADE_REPLACE_ENCHANT).
//   EndRefund(type)          (FUN_140ce1eb0) ends the item's refund window
//                            (END_REFUND): 1 casts the pending enchant, 2
//                            sockets the gems. type is an int32.
//   EndBoundTradeable(type)  (FUN_140ce1df0 / FUN_141b9f980) ends the item's
//                            trade window (END_BOUND_TRADEABLE): "itemenchant"
//                            casts the pending item enchant, "gem" sockets the
//                            gems, "spellenchant" casts the pending enchant
//                            spell, "itemconsume" confirms the pending use.
//                            Case is ignored. type is a cstring.
//   CanBeRefunded(itemLocation)
//                            (FUN_140ce1310) the item can still be sold back
//                            for a refund: it was bought with one, has no
//                            enchant, is not being looted, and its 2-hour
//                            refund window (in played time) is open. This is
//                            the rule of 3.3.5's GetContainerItemPurchaseInfo.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "item/ID.h"
#include "item/Location.h"
#include "lua/Arg.h"
#include "unit/Player.h"

#include <cstdint>

namespace Item::Confirm {

namespace {

using Action_t = void(__cdecl *)();
using CastItemSpell_t = void(__cdecl *)(uint64_t item, int confirmed);
using HandleSpriteClick_t = bool(__cdecl *)(void *object, void *cast);
using CastSpell_t = int(__cdecl *)(int spellID, void *item, uint64_t target, bool confirmed);
using StrCmpI_t = int(__stdcall *)(const char *a, const char *b, uint32_t maxChars);
using HasEnchantments_t = bool(__thiscall *)(const void *item);
using PlayedTime_t = int(__thiscall *)(void *player);

uint64_t LastItemSpellTarget() { return *reinterpret_cast<const uint64_t *>(Offsets::VAR_LAST_ITEM_SPELL_TARGET); }

void ConfirmPendingUse() { reinterpret_cast<Action_t>(Offsets::FUN_ITEM_CONFIRM_BIND_ON_USE)(); }

void CastPendingItemSpell() {
    reinterpret_cast<CastItemSpell_t>(Offsets::FUN_UI_CAST_ITEM_SPELL)(LastItemSpellTarget(), 1);
}

void AcceptSockets() { reinterpret_cast<Action_t>(Offsets::FUN_ITEM_SOCKET_ACCEPT)(); }

int __cdecl Script_ConfirmBindOnUse(void *) {
    ConfirmPendingUse();
    return 0;
}

int __cdecl Script_BindEnchant(void *) {
    CastPendingItemSpell();
    return 0;
}

int __cdecl Script_ReplaceEnchant(void *) {
    if (void *item = Guid::ResolveObject(Guid::Split(LastItemSpellTarget()), Offsets::OBJ_FLAGS_ITEM_ONLY))
        reinterpret_cast<HandleSpriteClick_t>(Offsets::FUN_SPELL_HANDLE_SPRITE_CLICK)(item, nullptr);
    return 0;
}

int __cdecl Script_ReplaceTradeEnchant(void *) {
    reinterpret_cast<Action_t>(Offsets::FUN_SPELL_TARGET_TRADE_ITEM)();
    return 0;
}

int __cdecl Script_EndRefund(void *L) {
    int32_t type = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: C_Item.EndRefund(type)", type);
    if (type == Offsets::END_REFUND_TYPE_ITEM_SPELL)
        CastPendingItemSpell();
    else if (type == Offsets::END_REFUND_TYPE_SOCKET)
        AcceptSockets();
    return 0;
}

int __cdecl Script_EndBoundTradeable(void *L) {
    const char *type = nullptr;
    Game::Lua::Arg::String(L, 1, "Usage: C_Item.EndBoundTradeable(type)", type);
    auto is = [type](const char *name) {
        return reinterpret_cast<StrCmpI_t>(Offsets::FUN_SSTR_CMP_I)(type, name, Offsets::STORM_MAX_STR) == 0;
    };
    if (is("itemenchant")) {
        CastPendingItemSpell();
    } else if (is("gem")) {
        AcceptSockets();
    } else if (is("spellenchant")) {
        auto &spellID = *reinterpret_cast<int32_t *>(Offsets::VAR_LAST_ENCHANT_SPELL_ID);
        if (spellID != 0) {
            reinterpret_cast<CastSpell_t>(Offsets::FUN_SPELL_CAST_SPELL)(spellID, nullptr, LastItemSpellTarget(), true);
            spellID = 0;
        }
    } else if (is("itemconsume")) {
        ConfirmPendingUse();
    }
    return 0;
}

int __cdecl Script_CanBeRefunded(void *L) {
    const uint8_t *item =
        Item::Location::RequireItem(L, 1, "Usage: local canBeRefunded = C_Item.CanBeRefunded(itemLocation)");
    void *player = Unit::LocalPlayer();
    const uint8_t *data = *reinterpret_cast<const uint8_t *const *>(item + Offsets::OFF_ITEM_PURCHASE_DATA);
    bool refundable = false;
    if (player != nullptr && data != nullptr &&
        Item::ID::GuidOf(item) != *reinterpret_cast<const uint64_t *>(Offsets::VAR_LOOT_OBJECT_GUID) &&
        !reinterpret_cast<HasEnchantments_t>(Offsets::FUN_ITEM_HAS_ENCHANTMENTS)(item)) {
        const int bought = *reinterpret_cast<const int32_t *>(data + Offsets::OFF_ITEM_PURCHASE_PLAYED_TIME);
        const int played = reinterpret_cast<PlayedTime_t>(Offsets::FUN_PLAYER_GET_PLAYED_TIME)(player);
        refundable = bought - played + Offsets::ITEM_REFUND_PERIOD_SECONDS > 0;
    }
    Game::Lua::PushBool(L, refundable);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "ConfirmBindOnUse", &Script_ConfirmBindOnUse);
    Game::Lua::RegisterTableFunction("C_Item", "ConfirmOnUse", &Script_ConfirmBindOnUse);
    Game::Lua::RegisterTableFunction("C_Item", "ConfirmNoRefundOnUse", &Script_ConfirmBindOnUse);
    Game::Lua::RegisterTableFunction("C_Item", "BindEnchant", &Script_BindEnchant);
    Game::Lua::RegisterTableFunction("C_Item", "ActionBindsItem", &Script_BindEnchant);
    Game::Lua::RegisterTableFunction("C_Item", "ReplaceEnchant", &Script_ReplaceEnchant);
    Game::Lua::RegisterTableFunction("C_Item", "ReplaceTradeEnchant", &Script_ReplaceTradeEnchant);
    Game::Lua::RegisterTableFunction("C_Item", "EndRefund", &Script_EndRefund);
    Game::Lua::RegisterTableFunction("C_Item", "EndBoundTradeable", &Script_EndBoundTradeable);
    Game::Lua::RegisterTableFunction("C_Item", "CanBeRefunded", &Script_CanBeRefunded);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Confirm
