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

// `C_Item.GetItemLocation(itemGUID)` — modern WoW's lookup that
// goes from a GUID string back to an `ItemLocation` object. The
// engine's `ObjectMgr::Get` resolves the GUID to the CGItem
// pointer (handled by our existing `Item::Location::Resolve`'s
// string branch); we then walk the local player's inventory
// slots comparing pointer identity to find where that item lives,
// and return an `ItemLocationMixin` object holding
// `equipmentSlotIndex` or `bagID`/`slotIndex`, as
// `ItemLocation:CreateFromEquipmentSlot` / `CreateFromBagAndSlot` build.
//
// Returns nil if:
//   * the GUID string is malformed / resolves to nothing
//   * the GUID resolves but the item isn't in the player's
//     inventory (e.g. it's a trade-window item, an auction
//     listing, or a recently destroyed item still in the ObjMgr)
//
// This matches modern semantics: GetItemLocation only succeeds
// for items the player actually holds.

#include "Game.h"
#include "Offsets.h"
#include "baselib/Mixin.h"
#include "item/Location.h"

#include <cstdint>

namespace Item::GetLocation {

namespace {

// Pushes a new table carrying ItemLocationMixin's methods.
void PushItemLocation(void *L) {
    Game::Lua::NewTable(L);
    const int obj = Game::Lua::GetTop(L);
    Game::Lua::GetGlobal(L, "ItemLocationMixin");
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE)
        BaseLib::Mixin::Into(L, obj, obj + 1);
    Game::Lua::SetTop(L, obj);
}

void PushEquipmentSlot(void *L, int slot1Based) {
    PushItemLocation(L);
    Game::Lua::SetFieldNumber(L, "equipmentSlotIndex",
                              static_cast<double>(slot1Based));
}

void PushBagSlot(void *L, int bagID, int slotIndex) {
    PushItemLocation(L);
    Game::Lua::SetFieldNumber(L, "bagID", static_cast<double>(bagID));
    Game::Lua::SetFieldNumber(L, "slotIndex",
                              static_cast<double>(slotIndex));
}

int __cdecl Script_GetItemLocation(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_STRING)
        return Game::Lua::Error(L, "Usage: C_Item.GetItemLocation(itemGUID)");

    // Reuse the string-branch of Item::Location::Resolve — runs
    // `HexString2Guid` + `ObjectMgr::Get` with the ITEM type mask.
    // Returns nullptr for malformed input or non-item GUIDs.
    const uint8_t *target = Item::Location::Resolve(L, 1);
    if (target == nullptr)
        return 0;

    // Character-pane equipment (paperdoll). Slots 1..19 are the
    // visible equipment slots; bags themselves (slots 20..23)
    // resolve through the bagID=1..4 path below, not here.
    for (int slot = Offsets::EQUIPMENT_SLOT_FIRST;
         slot <= Offsets::EQUIPMENT_SLOT_LAST; ++slot) {
        if (Item::Location::ResolveEquipmentSlot(slot) == target) {
            PushEquipmentSlot(L, slot);
            return 1;
        }
    }

    // Backpack and bags (0..4), keyring (-2), bank (-1) and bank bags
    // (5..11). GetBagNumSlots returns 0 for an empty bag slot, which
    // short-circuits the inner loop; bank slots only resolve while the
    // bank is open.
    static const int kBagIDs[] = {0, 1, 2, 3, 4, -2, -1, 5, 6, 7, 8, 9, 10, 11};
    for (const int bagID : kBagIDs) {
        const int n = Item::Location::GetBagNumSlots(bagID);
        for (int slotIndex = 1; slotIndex <= n; ++slotIndex) {
            if (Item::Location::ResolveBagSlot(bagID, slotIndex) == target) {
                PushBagSlot(L, bagID, slotIndex);
                return 1;
            }
        }
    }

    return 0; // GUID resolves to a CGItem but item isn't in inventory
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemLocation",
                                     &Script_GetItemLocation);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::GetLocation
