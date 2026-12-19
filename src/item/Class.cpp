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

// The item class and subclass names, and C_Item.GetItemClassInfo /
// GetItemSubClassInfo as 3.80.2 has them (WowClassicGM-China.exe 3.80.2.69496,
// FUN_140ce34d0 / FUN_140ce71e0):
//
//   GetItemClassInfo(itemClassID)      the class's name; nil for a class with
//                                      no row.
//   GetItemSubClassInfo(itemClassID, itemSubClassID)
//                                      subClassName (verbose, else display
//                                      name), subClassUsesInvType (the row's
//                                      0x200 flag: Armor's Miscellaneous,
//                                      Cloth, Leather, Mail and Plate);
//                                      nothing for a pair with no row.
//
// Both IDs are int32 arguments. 3.80.2 answers class 17 (battle pets) from
// BATTLE_PET_NAME_<n> strings; this client has no class 17, so it has no row.

#include "item/Class.h"

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Item::Class {

const char *ClassName(uint32_t classID) {
    const uint8_t *record = DBC::Record(Offsets::VAR_ITEMCLASS_MIN, Offsets::VAR_ITEMCLASS_MAX,
                                        Offsets::VAR_ITEMCLASS_RECORDS_BASE, static_cast<int>(classID));
    if (record == nullptr)
        return nullptr;
    const char *name = *reinterpret_cast<const char *const *>(record + Offsets::OFF_ITEMCLASS_NAME);
    return name != nullptr ? name : "";
}

const uint8_t *SubClassRecord(uint32_t classID, uint32_t subClassID) {
    const int count = *reinterpret_cast<const int *>(Offsets::VAR_ITEMSUBCLASS_COUNT);
    auto *records = *reinterpret_cast<const uint8_t *const *>(Offsets::VAR_ITEMSUBCLASS_RECORDS);
    if (records == nullptr)
        return nullptr;
    for (int i = 0; i < count; ++i) {
        const uint8_t *record = records + i * Offsets::OFF_ITEMSUBCLASS_STRIDE;
        if (*reinterpret_cast<const uint32_t *>(record + Offsets::OFF_ITEMSUBCLASS_CLASS_ID) == classID &&
            *reinterpret_cast<const uint32_t *>(record + Offsets::OFF_ITEMSUBCLASS_SUBCLASS_ID) == subClassID)
            return record;
    }
    return nullptr;
}

const char *SubClassName(const uint8_t *record) {
    const char *verbose = *reinterpret_cast<const char *const *>(record + Offsets::OFF_ITEMSUBCLASS_VERBOSE_NAME);
    if (verbose != nullptr && verbose[0] != '\0')
        return verbose;
    const char *display = *reinterpret_cast<const char *const *>(record + Offsets::OFF_ITEMSUBCLASS_NAME);
    return display != nullptr ? display : "";
}

namespace {

int __cdecl Script_GetItemClassInfo(void *L) {
    int32_t classID = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: local result = C_Item.GetItemClassInfo(itemClassID)", classID);
    const char *name = ClassName(static_cast<uint32_t>(classID));
    if (name == nullptr)
        Game::Lua::PushNil(L);
    else
        Game::Lua::PushString(L, name);
    return 1;
}

int __cdecl Script_GetItemSubClassInfo(void *L) {
    static const char kUsage[] = "Usage: local subClassName, subClassUsesInvType = "
                                 "C_Item.GetItemSubClassInfo(itemClassID, itemSubClassID)";
    int32_t classID = 0;
    int32_t subClassID = 0;
    Game::Lua::Arg::Int32(L, 1, kUsage, classID);
    Game::Lua::Arg::Int32(L, 2, kUsage, subClassID);
    const uint8_t *record = SubClassRecord(static_cast<uint32_t>(classID), static_cast<uint32_t>(subClassID));
    if (record == nullptr)
        return 0;
    const uint32_t flags = *reinterpret_cast<const uint32_t *>(record + Offsets::OFF_ITEMSUBCLASS_FLAGS);
    Game::Lua::PushString(L, SubClassName(record));
    Game::Lua::PushBool(L, (flags & Offsets::ITEMSUBCLASS_FLAG_USES_INVENTORY_TYPE) != 0);
    return 2;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemClassInfo", &Script_GetItemClassInfo);
    Game::Lua::RegisterTableFunction("C_Item", "GetItemSubClassInfo", &Script_GetItemSubClassInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Class
