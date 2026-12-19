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

// The C_Item gem and socket calls, as 3.80.2 has them (WowClassicGM-China.exe
// 3.80.2.69496): GetItemGem (FUN_140ce3fa0 / FUN_141b9ecb0), GetItemGemID
// (FUN_140ce4200), GetItemNumSockets (FUN_140ce6530) and
// GetItemNumAddedSockets (FUN_140ce6300).
//
// A 3.3.5 item link's gem fields hold the gems' enchants (SpellItemEnchantment
// IDs), where 3.80.2's hold the gem items; each answer here goes through the
// enchant's source item to the gem.
//
//   GetItemGem(hyperlink, index)   gemName, gemLink of the gem in socket
//                                  `index` (1..3): of the link's gem field,
//                                  or, for a string with no "item:", of the
//                                  first carried item with that name. Nothing
//                                  for an empty socket, an uncached gem, or
//                                  an index past 3 (3.80.2 answers "", ""
//                                  there, from strings it never fills).
//   GetItemGemID(itemInfo, index)  the gem item in socket `index` of an item
//                                  link; nothing for an empty socket or an
//                                  itemInfo with no gems.
//   GetItemNumSockets(itemInfo)    the item's sockets plus the ones its
//                                  link's enchant adds; 0 while uncached.
//   GetItemNumAddedSockets(itemInfo)
//                                  the sockets the link's enchant adds (a
//                                  prismatic-socket effect's amount).

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "item/Arg.h"
#include "item/Data.h"
#include "lua/Arg.h"
#include "unit/Player.h"

#include <cstdint>
#include <cstring>

namespace Item::Gem {

namespace {

using BuildName_t = const char *(__cdecl *)(char *out, int outSize, uint32_t itemID, int suffixID);
using HyperlinkFromID_t = const char *(__cdecl *)(uint32_t itemID, uint32_t quality, int enchant,
                                                  int randomPropertyID, int seed);
using FindItemByName_t = const uint8_t *(__thiscall *)(void *bag, const char *name, uint64_t *container,
                                                       uint32_t *slot, int);
using GetEnchantmentId_t = int(__thiscall *)(const void *itemData, int slot);

const uint8_t *EnchantRecord(int enchantID) {
    return DBC::Record(Offsets::VAR_SPELLITEMENCHANTMENT_DBC_MIN_INDEX,
                       Offsets::VAR_SPELLITEMENCHANTMENT_DBC_MAX_INDEX,
                       Offsets::VAR_SPELLITEMENCHANTMENT_DBC_INDEX_TABLE, enchantID);
}

int32_t EnchantField(const uint8_t *record, int offset, int index = 0) {
    return *reinterpret_cast<const int32_t *>(record + offset + index * 4);
}

// The gem item a socket enchant comes from, 0 for none.
uint32_t GemForEnchant(int enchantID) {
    const uint8_t *record = EnchantRecord(enchantID);
    if (record == nullptr)
        return 0;
    const int32_t gemID = EnchantField(record, Offsets::OFF_SPELLITEMENCHANTMENT_SRC_ITEM_ID);
    return gemID > 0 ? static_cast<uint32_t>(gemID) : 0;
}

// The sockets an enchant adds: its first prismatic-socket effect's amount.
int AddedSockets(int enchantID) {
    const uint8_t *record = EnchantRecord(enchantID);
    if (record == nullptr)
        return 0;
    for (int i = 0; i < Offsets::ITEM_ENCHANTMENT_EFFECTS; ++i) {
        if (EnchantField(record, Offsets::OFF_SPELLITEMENCHANTMENT_EFFECT, i) ==
            Offsets::ITEM_ENCHANTMENT_TYPE_PRISMATIC_SOCKET)
            return EnchantField(record, Offsets::OFF_SPELLITEMENCHANTMENT_EFFECT_POINTS_MIN, i);
    }
    return 0;
}

// The enchant in socket `index` (0..2) of the first carried item named `name`
// (Script_GetItemGem's search), 0 for none.
int CarriedSocketEnchant(const char *name, uint32_t index) {
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return 0;
    uint64_t container = 0;
    uint32_t slot = 0;
    const uint8_t *item = reinterpret_cast<FindItemByName_t>(Offsets::FUN_BAG_FIND_ITEM_BY_NAME)(
        player + Offsets::OFF_PLAYER_INVENTORY_MANAGER, name, &container, &slot, 0);
    if (item == nullptr)
        return 0;
    return reinterpret_cast<GetEnchantmentId_t>(Offsets::FUN_ITEM_DATA_GET_ENCHANTMENT_ID)(
        item + Offsets::OFF_ITEM_DATA, Offsets::ITEM_ENCHANTMENT_SLOT_SOCKET_1 + static_cast<int>(index));
}

int __cdecl Script_GetItemGem(void *L) {
    static const char kUsage[] = "Usage: local gemName, gemLink = C_Item.GetItemGem(hyperlink, index)";
    const char *text = nullptr;
    uint32_t index = 0;
    Game::Lua::Arg::String(L, 1, kUsage, text);
    Game::Lua::Arg::Index(L, 2, kUsage, index);
    if (index >= Offsets::MAX_ITEM_SOCKETS)
        return 0;
    const int enchantID = std::strstr(text, "item:") != nullptr ? Item::Arg::Resolve(L, 1).gems[index]
                                                                : CarriedSocketEnchant(text, index);
    const uint32_t gemID = GemForEnchant(enchantID);
    const uint8_t *stats = gemID != 0 ? Item::Data::Stats(gemID) : nullptr;
    if (stats == nullptr)
        return 0;
    char name[1024] = {};
    reinterpret_cast<BuildName_t>(Offsets::FUN_ITEM_BUILD_NAME_FROM_ID)(name, sizeof name, gemID, 0);
    Game::Lua::PushString(L, name);
    const uint32_t quality = *reinterpret_cast<const uint32_t *>(stats + Offsets::OFF_ITEMSTATS_QUALITY);
    Game::Lua::PushString(L, reinterpret_cast<HyperlinkFromID_t>(Offsets::FUN_ITEM_HYPERLINK_FROM_ID)(
                                 gemID, quality, 0, 0, 0));
    return 2;
}

int __cdecl Script_GetItemGemID(void *L) {
    static const char kUsage[] = "Usage: local gemID = C_Item.GetItemGemID(itemInfo, index)";
    const Item::Arg::Resolved item = Item::Arg::Require(L, 1, kUsage);
    uint32_t index = 0;
    Game::Lua::Arg::Index(L, 2, kUsage, index);
    if (index >= Offsets::MAX_ITEM_SOCKETS)
        return 0;
    const uint32_t gemID = GemForEnchant(item.gems[index]);
    if (gemID == 0)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(gemID));
    return 1;
}

int __cdecl Script_GetItemNumSockets(void *L) {
    const Item::Arg::Resolved item =
        Item::Arg::Require(L, 1, "Usage: local socketCount = C_Item.GetItemNumSockets(itemInfo)");
    int count = 0;
    if (const uint8_t *stats = item.itemID > 0 ? Item::Data::Stats(static_cast<uint32_t>(item.itemID)) : nullptr) {
        for (int i = 0; i < Offsets::MAX_ITEM_SOCKETS; ++i) {
            if (*reinterpret_cast<const uint32_t *>(stats + Offsets::OFF_ITEMSTATS_SOCKET_COLOR + i * 4) != 0)
                ++count;
        }
    }
    Game::Lua::PushNumber(L, static_cast<double>(count + AddedSockets(item.enchant)));
    return 1;
}

int __cdecl Script_GetItemNumAddedSockets(void *L) {
    const Item::Arg::Resolved item =
        Item::Arg::Require(L, 1, "Usage: local socketCount = C_Item.GetItemNumAddedSockets(itemInfo)");
    Game::Lua::PushNumber(L, static_cast<double>(AddedSockets(item.enchant)));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemGem", &Script_GetItemGem);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemGemID", &Script_GetItemGemID);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemNumSockets", &Script_GetItemNumSockets);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemNumAddedSockets", &Script_GetItemNumAddedSockets);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Gem
