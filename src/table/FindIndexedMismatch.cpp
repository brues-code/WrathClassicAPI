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

// `index = C_TableUtil.FindIndexedMismatch(t1, t2)` as 3.80.2 has it
// (0x140D32CF0, registered by 0x140D32F40 in both states): both arguments
// must be tables (luaL_checktype); n is the larger of their lua_objlen; for
// i = 1..n, lua_rawgeti both and compare with lua_equal (so `__eq` runs),
// then lua_settop(L, 2). The first i that differs is the return, else nil.
// Past the shorter table's length the comparison is against nil, so tables of
// different lengths differ at the shorter one's length + 1.

#include "Game.h"

namespace Table::FindIndexedMismatch {

namespace {

namespace Lua = Game::Lua;

int __cdecl Script_FindIndexedMismatch(void *L) {
    Lua::CheckType(L, 1, Lua::TYPE_TABLE);
    Lua::CheckType(L, 2, Lua::TYPE_TABLE);
    const unsigned int n2 = Lua::ObjLen(L, 2);
    const unsigned int n1 = Lua::ObjLen(L, 1);
    const int n = static_cast<int>(n2 > n1 ? n2 : n1);

    for (int i = 1; i <= n; ++i) {
        Lua::RawGetI(L, 1, i);
        Lua::RawGetI(L, 2, i);
        const bool equal = Lua::Equal(L, -2, -1) != 0;
        Lua::SetTop(L, 2);
        if (!equal) {
            Lua::PushNumber(L, i);
            return 1;
        }
    }
    Lua::PushNil(L);
    return 1;
}

void RegisterFunctions() {
    Lua::RegisterTableFunction("C_TableUtil", "FindIndexedMismatch", &Script_FindIndexedMismatch);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace Table::FindIndexedMismatch
