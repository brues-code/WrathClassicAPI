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

// What a bag slot holds, as 3.80.2's C_Container has it (WowClassicGM-China.exe
// 3.80.2.69496), read as 3.3.5's own bag scripts read it:
//
//   GetContainerItemID(containerIndex, slotIndex)
//                         (FUN_140BE85D0) the itemID; nothing for an empty slot.
//   HasContainerItem(containerIndex, slotIndex)
//                         (FUN_140BE9E70) whether the slot holds an item.
//   GetContainerItemLink(containerIndex, slotIndex)
//                         (FUN_140BE8A60) the item's link (3.3.5's 0x005D7C80:
//                         enchant, gems and suffix included); nil when empty.
//   GetContainerItemDurability(containerIndex, slotIndex)
//                         (FUN_140BE7FA0) durability, maxDurability; nothing
//                         for an empty slot or an item without durability. A
//                         wrapped item has none (3.3.5's 0x005D7EF0).
//   GetContainerItemGems(containerIndex, slotIndex)
//                         (FUN_141919020) the gem items in the three sockets,
//                         as a table with keys 1..3, nil where a socket is
//                         empty (3.3.5's 0x005D9300: each socket enchant's
//                         source item). Empty for an empty slot.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "item/Gem.h"
#include "item/ID.h"
#include "object/Object.h"

#include <cstdint>

namespace Container::Slot {

namespace {

using InstanceHyperlink_t = const char *(__cdecl *)(const uint8_t *item);
using GetEnchantmentId_t = int(__thiscall *)(const void *itemData, int slot);

int __cdecl Script_GetContainerItemID(void *L) {
    const uint8_t *item = Bag::ItemArg(
        L, "Usage: local containerID = C_Container.GetContainerItemID(containerIndex, slotIndex)");
    if (item == nullptr)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(Item::ID::FromCGItem(item)));
    return 1;
}

int __cdecl Script_HasContainerItem(void *L) {
    const uint8_t *item =
        Bag::ItemArg(L, "Usage: local hasItem = C_Container.HasContainerItem(containerIndex, slotIndex)");
    Game::Lua::PushBool(L, item != nullptr);
    return 1;
}

int __cdecl Script_GetContainerItemLink(void *L) {
    const uint8_t *item =
        Bag::ItemArg(L, "Usage: local itemLink = C_Container.GetContainerItemLink(containerIndex, slotIndex)");
    const char *link =
        item != nullptr ? reinterpret_cast<InstanceHyperlink_t>(Offsets::FUN_ITEM_INSTANCE_HYPERLINK)(item) : nullptr;
    if (link != nullptr)
        Game::Lua::PushString(L, link);
    else
        Game::Lua::PushNil(L);
    return 1;
}

int __cdecl Script_GetContainerItemDurability(void *L) {
    const uint8_t *item = Bag::ItemArg(L, "Usage: local durability, maxDurability = "
                                          "C_Container.GetContainerItemDurability(containerIndex, slotIndex)");
    if (item == nullptr)
        return 0;
    auto *fields = Object::Read<const uint8_t *>(item, Offsets::OFF_ITEM_FIELD_BLOCK);
    if ((Object::Read<uint32_t>(fields, Offsets::OFF_ITEM_FIELD_FLAGS) & Offsets::ITEM_FIELD_FLAG_WRAPPED) != 0)
        return 0;
    const uint32_t max = Object::Read<uint32_t>(fields, Offsets::OFF_ITEM_FIELD_MAX_DURABILITY);
    if (max == 0)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(Object::Read<uint32_t>(fields, Offsets::OFF_ITEM_FIELD_DURABILITY)));
    Game::Lua::PushNumber(L, static_cast<double>(max));
    return 2;
}

int __cdecl Script_GetContainerItemGems(void *L) {
    const uint8_t *item =
        Bag::ItemArg(L, "Usage: local numGems = C_Container.GetContainerItemGems(containerIndex, slotIndex)");
    Game::Lua::NewTable(L);
    if (item == nullptr)
        return 1;
    auto getEnchantmentId = reinterpret_cast<GetEnchantmentId_t>(Offsets::FUN_ITEM_DATA_GET_ENCHANTMENT_ID);
    for (int i = 0; i < Offsets::MAX_ITEM_SOCKETS; ++i) {
        const uint32_t gemID = Item::Gem::GemForEnchant(
            getEnchantmentId(item + Offsets::OFF_ITEM_DATA, Offsets::ITEM_ENCHANTMENT_SLOT_SOCKET_1 + i));
        if (gemID == 0)
            continue;
        Game::Lua::PushNumber(L, static_cast<double>(gemID));
        Game::Lua::RawSetI(L, -2, i + 1);
    }
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemID", &Script_GetContainerItemID);
    Game::Lua::RegisterTableFunction("C_Container", "HasContainerItem", &Script_HasContainerItem);
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemLink", &Script_GetContainerItemLink);
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemDurability", &Script_GetContainerItemDurability);
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemGems", &Script_GetContainerItemGems);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Slot
