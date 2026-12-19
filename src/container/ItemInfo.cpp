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

// `C_Container.GetContainerItemInfo(containerIndex, slotIndex)`, as 3.80.2 has
// it (WowClassicGM-China.exe 3.80.2.69496, FUN_140BE88A0 / FUN_141916D00): a
// ContainerItemInfo table for the item in a bag slot, nothing for an empty one.
// The fields 3.3.5's global returns (0x005D7A90) are read the way it reads them:
//
//   iconFileID   the icon texture path (this client has no file IDs)
//   stackCount   ITEM_FIELD_STACK_COUNT
//   isLocked     the item's client lock (a pending move, trade or mail)
//   isReadable   the item's own readable test, or ITEM_FIELD_FLAGS' readable bit
//   hasLoot      its item data's lootable flag
//   hyperlink    the item's link
//
// and the rest the way 3.80.2 decides them:
//
//   quality      the item record's quality; nil while the record is uncached
//                (the miss asks for it). 3.3.5's global reports -1 for every
//                item whose inventory type is 0.
//   isFiltered   false: no bag search filters anything yet
//   hasNoValue   the record has no sell price; false while uncached
//   itemID       the item's ID
//   isBound      soulbound or bound to the account (Item::Instance::IsBound)
//   itemName     the name with its random suffix; "" while uncached

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "item/Data.h"
#include "item/ID.h"
#include "item/Instance.h"
#include "object/Object.h"

#include <cstdint>

namespace Container::ItemInfo {

namespace {

using IsReadable_t = int(__thiscall *)(const uint8_t *item, int);
using DataFlags_t = uint32_t(__thiscall *)(const uint8_t *data, int);
using InstanceHyperlink_t = const char *(__cdecl *)(const uint8_t *item);

int __cdecl Script_GetContainerItemInfo(void *L) {
    const uint8_t *item = Bag::ItemArg(
        L, "Usage: local containerInfo = C_Container.GetContainerItemInfo(containerIndex, slotIndex)");
    if (item == nullptr)
        return 0;
    const int itemID = Item::ID::FromCGItem(item);
    const uint8_t *record = itemID > 0 ? Item::Data::Stats(static_cast<uint32_t>(itemID)) : nullptr;
    auto *fields = Object::Read<const uint8_t *>(item, Offsets::OFF_ITEM_FIELD_BLOCK);
    const uint8_t *data = item + Offsets::OFF_ITEM_DATA;

    char text[1024];
    Game::Lua::CreateTable(L, 0, 12);
    Item::Instance::IconPath(item, text, sizeof text);
    Game::Lua::SetFieldString(L, "iconFileID", text);
    Game::Lua::SetFieldNumber(L, "stackCount", static_cast<double>(Item::ID::StackCount(item)));
    Game::Lua::SetFieldBool(
        L, "isLocked",
        (Object::Read<uint32_t>(item, Offsets::OFF_ITEM_CLIENT_FLAGS) & Offsets::ITEM_CLIENT_FLAG_LOCKED) != 0);
    if (record != nullptr)
        Game::Lua::SetFieldNumber(L, "quality",
                                  static_cast<double>(Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_QUALITY)));
    Game::Lua::SetFieldBool(
        L, "isReadable",
        Object::Virtual<IsReadable_t>(item, Offsets::VTBL_ITEM_IS_READABLE)(item, 0) != 0 ||
            (Object::Read<uint32_t>(fields, Offsets::OFF_ITEM_FIELD_FLAGS) & Offsets::ITEM_FIELD_FLAG_READABLE) != 0);
    Game::Lua::SetFieldBool(
        L, "hasLoot",
        (Object::Virtual<DataFlags_t>(data, Offsets::VTBL_ITEM_DATA_FLAGS)(data, 0) & Offsets::ITEM_DATA_FLAG_LOOTABLE) !=
            0);
    const char *link = reinterpret_cast<InstanceHyperlink_t>(Offsets::FUN_ITEM_INSTANCE_HYPERLINK)(item);
    Game::Lua::SetFieldString(L, "hyperlink", link != nullptr ? link : "");
    Game::Lua::SetFieldBool(L, "isFiltered", false);
    Game::Lua::SetFieldBool(L, "hasNoValue",
                            record != nullptr && Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_SELL_PRICE) == 0);
    Game::Lua::SetFieldNumber(L, "itemID", static_cast<double>(itemID));
    Game::Lua::SetFieldBool(L, "isBound", Item::Instance::IsBound(item));
    Item::Instance::Name(item, record, text, sizeof text);
    Game::Lua::SetFieldString(L, "itemName", text);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemInfo", &Script_GetContainerItemInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::ItemInfo
