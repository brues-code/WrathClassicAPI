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

// C_Item.GetItemCount and GetStackCount, as 3.80.2 has them
// (WowClassicGM-China.exe 3.80.2.69496, FUN_140ce36f0 / FUN_141ba0db0 and
// FUN_140ce79d0).
//
//   GetItemCount(itemInfo [, includeBank, includeUses, includeReagentBank,
//                includeAccountBank])
//       how many of the item the player has, by 3.3.5's own rule
//       (Script_GetItemCount, 0x0051C2E0): bags and equipment, plus the bank
//       with includeBank. With includeUses, a non-stacking item whose charges
//       run out counts its charges, and one whose spell takes reagents counts
//       the casts those reagents allow. The flags are bools (any value but
//       false and nil is true); this client has no reagent or account bank, so
//       the last two change nothing. 0 before the player exists.
//   GetStackCount(itemLocation)
//       the stack size of the item at the location.

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "item/Arg.h"
#include "item/ID.h"
#include "item/Location.h"
#include "item/Spell.h"
#include "lua/Arg.h"
#include "unit/Player.h"

#include <cstdint>

namespace Item::Count {

namespace {

using BagCount_t = int(__thiscall *)(void *bag, int itemID, uint32_t flags);
using FindUseEnchant_t = const void *(__cdecl *)(int itemID);
using UsableCharges_t = int(__thiscall *)(const void *item);
using BaseCharges_t = int(__cdecl *)(int itemID);
using ReagentUses_t = int(__cdecl *)(uint32_t spellID);

int Count(int itemID, bool includeBank, bool includeUses) {
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return 0;
    void *bag = player + Offsets::OFF_PLAYER_INVENTORY_MANAGER;
    const uint32_t flags = (includeBank ? Offsets::BAG_SEARCH_BANK : 0) |
                           (includeUses ? Offsets::BAG_SEARCH_CHARGES : 0);
    int total = reinterpret_cast<BagCount_t>(Offsets::FUN_BAG_GET_ITEM_TYPE_COUNT)(bag, itemID, flags);
    if (total == 0 || !includeUses)
        return total;
    const uint8_t *stats = Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID));
    if (stats == nullptr || *reinterpret_cast<const int32_t *>(stats + Offsets::OFF_ITEMSTATS_STACK_COUNT) > 1)
        return total;
    const void *item = reinterpret_cast<FindUseEnchant_t>(Offsets::FUN_ITEM_FIND_USE_ENCHANT)(itemID);
    const int charges = item != nullptr
        ? reinterpret_cast<UsableCharges_t>(Offsets::FUN_ITEM_GET_USABLE_SPELL_CHARGES)(item)
        : reinterpret_cast<BaseCharges_t>(Offsets::FUN_ITEM_NUM_BASE_CHARGES)(itemID);
    if (charges < 0)
        total = reinterpret_cast<BagCount_t>(Offsets::FUN_BAG_GET_ITEM_TYPE_CHARGES)(bag, itemID, 0);
    const int uses = reinterpret_cast<ReagentUses_t>(Offsets::FUN_SPELL_REAGENT_USES)(
        Item::Spell::UseSpellID(static_cast<uint32_t>(itemID)));
    return uses != 0 ? uses : total;
}

int __cdecl Script_GetItemCount(void *L) {
    static const char kUsage[] = "Usage: local count = C_Item.GetItemCount(itemInfo [, includeBank, includeUses, "
                                 "includeReagentBank, includeAccountBank])";
    const int itemID = Item::Arg::Require(L, 1, kUsage).itemID;
    bool includeBank = false;
    bool includeUses = false;
    bool includeReagentBank = false;
    bool includeAccountBank = false;
    Game::Lua::Arg::Bool(L, 2, kUsage, includeBank, true);
    Game::Lua::Arg::Bool(L, 3, kUsage, includeUses, true);
    Game::Lua::Arg::Bool(L, 4, kUsage, includeReagentBank, true);
    Game::Lua::Arg::Bool(L, 5, kUsage, includeAccountBank, true);
    Game::Lua::PushNumber(L, static_cast<double>(Count(itemID, includeBank, includeUses)));
    return 1;
}

int __cdecl Script_GetStackCount(void *L) {
    const uint8_t *item =
        Item::Location::RequireItem(L, 1, "Usage: local stackCount = C_Item.GetStackCount(itemLocation)");
    Game::Lua::PushNumber(L, static_cast<double>(Item::ID::StackCount(item)));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemCount", &Script_GetItemCount);
    Game::Lua::RegisterTableFunction("C_Item", "GetStackCount", &Script_GetStackCount);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Count
