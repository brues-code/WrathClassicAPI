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

// `xpcall(f, msgh, ...)` as 3.80.2 has it (0x142B81D20): Lua 5.1's xpcall
// that passes the arguments after `msgh` to `f`. This client's own
// (luaB_xpcall 0x008549D0) drops them with lua_settop(L, 2) and calls `f`
// with none.
//
//   luaL_checkany(L, 2)
//   no arguments for f:  lua_insert(L, 1)               -> msgh, f
//   else:                lua_checkstack(L, top + 1), lua_pushvalue(L, 2),
//                        lua_insert(L, 1), lua_remove(L, 3)
//                                                       -> msgh, f, args...
//   status = lua_pcall(L, top - 2, LUA_MULTRET, 1)
//   lua_pushboolean(L, status == 0); lua_replace(L, 1)
//   return lua_gettop(L)
//
// Registered on both Lua states, over the base library's.

#include "Game.h"

namespace BaseLib::XPCall {

namespace {

namespace Lua = Game::Lua;

int __cdecl Script_xpcall(void *L) {
    Lua::CheckAny(L, 2);
    const int top = Lua::GetTop(L);
    if (top - 2 < 1) {
        Lua::Insert(L, 1);
    } else {
        Lua::CheckStack(L, top + 1);
        Lua::PushValue(L, 2);
        Lua::Insert(L, 1);
        Lua::Remove(L, 3);
    }
    const int status = Lua::PCall(L, top - 2, Lua::MULTRET, 1);
    Lua::PushBool(L, status == 0);
    Lua::Replace(L, 1);
    return Lua::GetTop(L);
}

void RegisterFunctions() {
    Lua::RegisterGlobalFunction("xpcall", &Script_xpcall);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace BaseLib::XPCall
