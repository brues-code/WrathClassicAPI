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

// Free bag slots, as 3.80.2's C_Container has them (WowClassicGM-China.exe
// 3.80.2.69496), counted the way 3.3.5's Script_GetContainerNumFreeSlots
// (0x005D7590) and Script_GetContainerFreeSlots (0x005D7820) count them: a
// slot of the player's own ranges is free when its GUID is 0, a bag's by
// CGContainer_C::GetFreeSlots. The main bank counts only while a banker is
// open.
//
//   GetContainerNumFreeSlots(bagIndex)   (FUN_141916450) numFreeSlots,
//                                        bagFamily. The family is the bag's
//                                        (CGItem_C::GetBagFamily) and 0 for the
//                                        backpack, bank and keyring; a missing
//                                        container gives 0, nil.
//   GetContainerFreeSlots(containerIndex)
//                                        (FUN_1419167C0) the free slots'
//                                        indices in a table, empty for a
//                                        missing bag or an ID that names no
//                                        container; nothing while the bank is
//                                        closed or before the player exists.
//   CalculateTotalNumberOfFreeBagSlots() (FUN_141916660) the free slots of the
//                                        backpack and of the equipped bags of
//                                        family 0.
//
// 3.80.2 counts the keyring in both; 3.3.5's globals skip it.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "unit/Player.h"

namespace Container::FreeSlots {

namespace {

// The container `bagID` names, as these calls see it: the main bank only at a
// banker.
bool CountedView(int bagID, Bag::View &view) {
    return (bagID != Offsets::BAG_INDEX_BANK || Bag::BankerOpen()) && Bag::ViewFor(bagID, view);
}

int __cdecl Script_GetContainerNumFreeSlots(void *L) {
    const int bagID = Bag::BagArg(
        L, 1, "Usage: local numFreeSlots, bagFamily = C_Container.GetContainerNumFreeSlots(bagIndex)");
    Bag::View view;
    if (!CountedView(bagID, view)) {
        Game::Lua::PushNumber(L, 0.0);
        Game::Lua::PushNil(L);
        return 2;
    }
    Game::Lua::PushNumber(L, static_cast<double>(Bag::CountFree(view)));
    Game::Lua::PushNumber(L, static_cast<double>(Bag::Family(view)));
    return 2;
}

int __cdecl Script_GetContainerFreeSlots(void *L) {
    const int bagID =
        Bag::BagArg(L, 1, "Usage: local freeSlots = C_Container.GetContainerFreeSlots(containerIndex)");
    if (Unit::LocalPlayer() == nullptr || (bagID == Offsets::BAG_INDEX_BANK && !Bag::BankerOpen()))
        return 0;
    Game::Lua::NewTable(L);
    Bag::View view;
    if (CountedView(bagID, view)) {
        int n = 0;
        for (int slot0 = 0; slot0 < view.count; ++slot0) {
            if (Bag::SlotGuid(view, static_cast<uint32_t>(slot0)) != 0)
                continue;
            Game::Lua::PushNumber(L, static_cast<double>(slot0 + 1));
            Game::Lua::RawSetI(L, -2, ++n);
        }
    }
    return 1;
}

int __cdecl Script_CalculateTotalNumberOfFreeBagSlots(void *L) {
    int total = 0;
    for (int bagID = Offsets::BAG_INDEX_BACKPACK; bagID <= Offsets::LAST_EQUIPPED_BAG_ID; ++bagID) {
        Bag::View view;
        if (Bag::ViewFor(bagID, view) && Bag::Family(view) == 0)
            total += Bag::CountFree(view);
    }
    Game::Lua::PushNumber(L, static_cast<double>(total));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerNumFreeSlots", &Script_GetContainerNumFreeSlots);
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerFreeSlots", &Script_GetContainerFreeSlots);
    Game::Lua::RegisterTableFunction("C_Container", "CalculateTotalNumberOfFreeBagSlots",
                                     &Script_CalculateTotalNumberOfFreeBagSlots);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::FreeSlots
