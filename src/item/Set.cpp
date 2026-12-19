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

// C_Item.GetItemSetInfo(setID), as 3.80.2 has it (WowClassicGM-China.exe
// 3.80.2.69496, FUN_140ce6bb0): the ItemSet.dbc row's name, nil for a set with
// no row. setID is an int32 argument.

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Item::Set {

namespace {

int __cdecl Script_GetItemSetInfo(void *L) {
    int32_t setID = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: local result = C_Item.GetItemSetInfo(setID)", setID);
    const uint8_t *record = DBC::Record(Offsets::VAR_ITEMSET_DBC_MIN_INDEX, Offsets::VAR_ITEMSET_DBC_MAX_INDEX,
                                        Offsets::VAR_ITEMSET_DBC_INDEX_TABLE, setID);
    if (record == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const char *name = *reinterpret_cast<const char *const *>(record + Offsets::OFF_ITEMSET_NAME);
    Game::Lua::PushString(L, name != nullptr ? name : "");
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemSetInfo", &Script_GetItemSetInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Set
