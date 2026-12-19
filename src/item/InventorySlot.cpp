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

// C_Item.GetItemInventorySlotKey / GetItemInventorySlotInfo, as 3.80.2 has
// them (WowClassicGM-China.exe 3.80.2.69496, FUN_140ce5130 / FUN_140ce5030):
// an InventoryType (0..34) names its global string key ("INVTYPE_HEAD"), and
// Info answers that string's text. The keys are 3.80.2's table
// (0x143a52e90); a key this client's GlobalStrings lack answers "".

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Item::InventorySlot {

namespace {

constexpr const char *kKeys[] = {
    "INVTYPE_NON_EQUIP_IGNORE",
    "INVTYPE_HEAD",
    "INVTYPE_NECK",
    "INVTYPE_SHOULDER",
    "INVTYPE_BODY",
    "INVTYPE_CHEST",
    "INVTYPE_WAIST",
    "INVTYPE_LEGS",
    "INVTYPE_FEET",
    "INVTYPE_WRIST",
    "INVTYPE_HAND",
    "INVTYPE_FINGER",
    "INVTYPE_TRINKET",
    "INVTYPE_WEAPON",
    "INVTYPE_SHIELD",
    "INVTYPE_RANGED",
    "INVTYPE_CLOAK",
    "INVTYPE_2HWEAPON",
    "INVTYPE_BAG",
    "INVTYPE_TABARD",
    "INVTYPE_ROBE",
    "INVTYPE_WEAPONMAINHAND",
    "INVTYPE_WEAPONOFFHAND",
    "INVTYPE_HOLDABLE",
    "INVTYPE_AMMO",
    "INVTYPE_THROWN",
    "INVTYPE_RANGEDRIGHT",
    "INVTYPE_QUIVER",
    "INVTYPE_RELIC",
    "INVTYPE_PROFESSION_TOOL",
    "INVTYPE_PROFESSION_GEAR",
    "INDEX_EQUIPABLESPELL_OFFENSIVE_TYPE",
    "INDEX_EQUIPABLESPELL_UTILITY_TYPE",
    "INDEX_EQUIPABLESPELL_DEFENSIVE_TYPE",
    "INDEX_EQUIPABLESPELL_WEAPON_TYPE",
};

constexpr uint8_t kMaxInventoryType = sizeof(kKeys) / sizeof(kKeys[0]) - 1;

using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);

int __cdecl Script_GetItemInventorySlotKey(void *L) {
    uint8_t slot = 0;
    Game::Lua::Arg::Enum8(L, 1, "Usage: local result = C_Item.GetItemInventorySlotKey(inventorySlot)",
                          kMaxInventoryType, slot);
    Game::Lua::PushString(L, kKeys[slot]);
    return 1;
}

int __cdecl Script_GetItemInventorySlotInfo(void *L) {
    uint8_t slot = 0;
    Game::Lua::Arg::Enum8(L, 1, "Usage: local result = C_Item.GetItemInventorySlotInfo(inventorySlot)",
                          kMaxInventoryType, slot);
    Game::Lua::PushString(L, reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT)(kKeys[slot], -1, 0));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemInventorySlotKey", &Script_GetItemInventorySlotKey);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemInventorySlotInfo", &Script_GetItemInventorySlotInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::InventorySlot
