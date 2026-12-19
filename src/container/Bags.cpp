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

// The containers themselves, as 3.80.2's C_Container has them
// (WowClassicGM-China.exe 3.80.2.69496), over this client's bag numbers
// (Container::Bag):
//
//   GetContainerNumSlots(containerIndex)    (FUN_140BE99B0) the container's
//                                           slots: backpack 16, bank 28,
//                                           keyring 32, a bag its own. 0 for an
//                                           empty bag slot, a bank bag while
//                                           the bank is closed, or an ID that
//                                           names no container.
//   ContainerIDToInventoryID(containerID)   (FUN_140BE73D0) the inventory slot
//                                           a bag sits in, by 3.3.5's rule
//                                           (0x005D6F60): bags 1..4 are 20..23,
//                                           bank bags 5..11 are 68..74. Nothing
//                                           for any other ID, where 3.3.5's
//                                           global raises an error.
//   GetBagName(bagIndex)                    (FUN_140BE7720) BACKPACK_TOOLTIP for
//                                           the backpack, the bag's item name
//                                           for a bag (3.3.5's 0x005D8C70), nil
//                                           otherwise. 3.80.2 names the bank
//                                           BANK_NAME, a string this client
//                                           does not have.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "item/Data.h"
#include "item/ID.h"
#include "object/Object.h"

#include <cstdint>

namespace Container::Bags {

namespace {

using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);

int __cdecl Script_GetContainerNumSlots(void *L) {
    const int bagID =
        Bag::BagArg(L, 1, "Usage: local numSlots = C_Container.GetContainerNumSlots(containerIndex)");
    Bag::View view;
    Game::Lua::PushNumber(L, Bag::ViewFor(bagID, view) ? static_cast<double>(view.count) : 0.0);
    return 1;
}

int __cdecl Script_ContainerIDToInventoryID(void *L) {
    const int bagID =
        Bag::BagArg(L, 1, "Usage: local inventoryID = C_Container.ContainerIDToInventoryID(containerID)");
    if (bagID < 1 || bagID > Offsets::LAST_BANK_BAG_ID)
        return 0;
    const int offset = bagID <= Offsets::LAST_EQUIPPED_BAG_ID ? Offsets::EQUIPPED_BAG_INVENTORY_SLOT_OFFSET
                                                              : Offsets::BANK_BAG_INVENTORY_SLOT_OFFSET;
    Game::Lua::PushNumber(L, static_cast<double>(bagID + offset));
    return 1;
}

int __cdecl Script_GetBagName(void *L) {
    const int bagID = Bag::BagArg(L, 1, "Usage: local name = C_Container.GetBagName(bagIndex)");
    const char *name = nullptr;
    Bag::View view;
    if (bagID == Offsets::BAG_INDEX_BACKPACK) {
        name = reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT)("BACKPACK_TOOLTIP", -1, 0);
    } else if (Bag::ViewFor(bagID, view) && view.bag != nullptr) {
        const int itemID = Item::ID::FromCGItem(view.bag);
        if (const uint8_t *record = itemID > 0 ? Item::Data::Stats(static_cast<uint32_t>(itemID)) : nullptr)
            name = Object::Read<const char *>(record, Offsets::OFF_ITEMSTATS_NAME);
    }
    if (name != nullptr)
        Game::Lua::PushString(L, name);
    else
        Game::Lua::PushNil(L);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerNumSlots", &Script_GetContainerNumSlots);
    Game::Lua::RegisterTableFunction("C_Container", "ContainerIDToInventoryID", &Script_ContainerIDToInventoryID);
    Game::Lua::RegisterTableFunction("C_Container", "GetBagName", &Script_GetBagName);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Bags
