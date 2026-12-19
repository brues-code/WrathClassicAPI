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

// Using an item now, as 3.80.2's C_Item has it (WowClassicGM-China.exe
// 3.80.2.69496). Each takes an itemInfo and follows the rule of 3.3.5's own
// global, which 3.80.2's follows; the item's spell is Item::Spell::UseSpellID.
//
//   IsUsableItem(itemInfo)     (FUN_140ce9770 / FUN_141b9f0a0; 3.3.5 0x0051C450)
//                              usable, noMana. The player must carry the item
//                              and its cooldown must not wait on an event; in
//                              an arena, an item with charges that run out or
//                              a cooldown over 15 minutes is unusable unless
//                              flagged otherwise. Then an item with no spell
//                              is usable, and one with a spell is usable when
//                              the spell is and the player has its cost;
//                              noMana when only the cost is missing.
//   IsCurrentItem(itemInfo)    (FUN_140ce81d0; 3.3.5 0x005110D0) a pending
//                              cast came from the item.
//   IsItemInRange(itemInfo, targetToken)
//                              (FUN_140ce9430 / FUN_141b9f630; 3.3.5 0x0051C9C0)
//                              true or false for the item's spell against the
//                              unit, nil when there is no answer: no spell, no
//                              such unit, or a spell with no range check.
//                              targetToken is a required cstring.

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "dbc/Store.h"
#include "item/Arg.h"
#include "item/Spell.h"
#include "lua/Arg.h"
#include "spell/Lookup.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Item::Usable {

namespace {

using BagCount_t = int(__thiscall *)(void *bag, int itemID, uint32_t flags);
using NeedsCooldownEvent_t = int(__cdecl *)(int itemID);
using FindUseEnchant_t = const void *(__cdecl *)(int itemID);
using UsableCharges_t = int(__thiscall *)(const void *item);
using BaseCharges_t = int(__cdecl *)(int itemID);
using ItemCooldownInfo_t = void(__thiscall *)(const void *item, int32_t *cooldown, int32_t *categoryCooldown,
                                              int32_t *category);
using Cooldowns_t = void(__cdecl *)(int itemID, int32_t *cooldown, int32_t *categoryCooldown, int32_t *category);
using IsUsableAction_t = bool(__cdecl *)(void *unit, const uint8_t *spell, const uint64_t *target,
                                         const uint8_t *stats, bool ignoreControl);
using HaveSpellPower_t = bool(__cdecl *)(void *unit, const uint8_t *spell);
using IsCurrentItem_t = bool(__cdecl *)(int itemID);
using RangeCheck_t = bool(__cdecl *)(void *caster, const uint8_t *spell, uint64_t target, uint8_t *inRange,
                                     bool report, void *cast);

// In an arena, an item whose charges run out or whose cooldown is over 15
// minutes cannot be used, unless its stats say it ignores that.
bool ArenaForbids(int itemID, const uint8_t *stats) {
    const int mapID = *reinterpret_cast<const int32_t *>(Offsets::VAR_CURRENT_MAP_ID);
    const uint8_t *map = DBC::Record(Offsets::VAR_MAP_DBC_MIN_INDEX, Offsets::VAR_MAP_DBC_MAX_INDEX,
                                     Offsets::VAR_MAP_DBC_INDEX_TABLE, mapID);
    if (map == nullptr ||
        *reinterpret_cast<const int32_t *>(map + Offsets::OFF_MAP_INSTANCE_TYPE) != Offsets::MAP_INSTANCE_TYPE_ARENA ||
        (*reinterpret_cast<const uint32_t *>(stats + Offsets::OFF_ITEMSTATS_FLAGS) &
         Offsets::ITEM_FLAG_IGNORE_DEFAULT_ARENA_RESTRICTIONS) != 0)
        return false;
    int32_t cooldown = 0;
    int32_t categoryCooldown = 0;
    int32_t category = 0;
    int charges = 0;
    if (const void *item = reinterpret_cast<FindUseEnchant_t>(Offsets::FUN_ITEM_FIND_USE_ENCHANT)(itemID)) {
        charges = reinterpret_cast<UsableCharges_t>(Offsets::FUN_ITEM_GET_USABLE_SPELL_CHARGES)(item);
        reinterpret_cast<ItemCooldownInfo_t>(Offsets::FUN_ITEM_GET_SPELL_COOLDOWN_INFO)(item, &cooldown,
                                                                                         &categoryCooldown, &category);
    } else {
        charges = reinterpret_cast<BaseCharges_t>(Offsets::FUN_ITEM_NUM_BASE_CHARGES)(itemID);
        reinterpret_cast<Cooldowns_t>(Offsets::FUN_ITEM_GET_COOLDOWNS)(itemID, &cooldown, &categoryCooldown, &category);
    }
    return charges < 0 || cooldown > Offsets::ITEM_ARENA_MAX_COOLDOWN_MS ||
           categoryCooldown > Offsets::ITEM_ARENA_MAX_COOLDOWN_MS;
}

int __cdecl Script_IsUsableItem(void *L) {
    const int itemID =
        Item::Arg::Require(L, 1, "Usage: local usable, noMana = C_Item.IsUsableItem(itemInfo)").itemID;
    bool usable = false;
    bool noMana = false;
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    if (player != nullptr && itemID != 0 &&
        reinterpret_cast<BagCount_t>(Offsets::FUN_BAG_GET_ITEM_TYPE_COUNT)(
            player + Offsets::OFF_PLAYER_INVENTORY_MANAGER, itemID, 0) != 0 &&
        reinterpret_cast<NeedsCooldownEvent_t>(Offsets::FUN_SPELL_NEEDS_COOLDOWN_EVENT)(itemID) == 0) {
        const uint8_t *stats = Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID));
        if (stats == nullptr || !ArenaForbids(itemID, stats)) {
            uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
            if (::Spell::Lookup::CopyRecord(Item::Spell::UseSpellID(static_cast<uint32_t>(itemID)), spell)) {
                const uint64_t target = 0;
                if (reinterpret_cast<IsUsableAction_t>(Offsets::FUN_SPELL_IS_USABLE_ACTION)(player, spell, &target,
                                                                                              stats, false)) {
                    usable = reinterpret_cast<HaveSpellPower_t>(Offsets::FUN_SPELL_HAVE_SPELL_POWER)(player, spell);
                    noMana = !usable;
                }
            } else {
                usable = true;
            }
        }
    }
    Game::Lua::PushBool(L, usable);
    Game::Lua::PushBool(L, noMana);
    return 2;
}

int __cdecl Script_IsCurrentItem(void *L) {
    const int itemID = Item::Arg::Require(L, 1, "Usage: local result = C_Item.IsCurrentItem(itemInfo)").itemID;
    Game::Lua::PushBool(L, itemID != 0 && reinterpret_cast<IsCurrentItem_t>(Offsets::FUN_SPELL_IS_CURRENT_ITEM)(itemID));
    return 1;
}

int __cdecl Script_IsItemInRange(void *L) {
    static const char kUsage[] = "Usage: local result = C_Item.IsItemInRange(itemInfo, targetToken)";
    const int itemID = Item::Arg::Require(L, 1, kUsage).itemID;
    const char *token = nullptr;
    Game::Lua::Arg::String(L, 2, kUsage, token);
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    void *player = Unit::LocalPlayer();
    uint64_t target = 0;
    uint8_t inRange = 0;
    if (itemID > 0 && ::Spell::Lookup::CopyRecord(Item::Spell::UseSpellID(static_cast<uint32_t>(itemID)), spell) &&
        player != nullptr && Unit::TokenToGuid(token, target, true) &&
        reinterpret_cast<RangeCheck_t>(Offsets::FUN_SPELL_RANGE_CHECK_SELECTED)(player, spell, target, &inRange, false,
                                                                                 nullptr))
        Game::Lua::PushBool(L, inRange != 0);
    else
        Game::Lua::PushNil(L);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "IsUsableItem", &Script_IsUsableItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsCurrentItem", &Script_IsCurrentItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsItemInRange", &Script_IsItemInRange);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Usable
