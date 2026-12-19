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

// `mapvalues(func, ...)` as 3.80.2 has it (0x140C6A480, registered with the
// frame-script globals by 0x140C6B070):
//
//   luaL_checktype(L, 1, LUA_TFUNCTION)
//   for each argument i >= 2: push func, push value i, lua_call(L, 1, 1),
//                             lua_replace(L, i)
//   return gettop - 1
//
// so each value is replaced by exactly one result (nil when func returns
// none), in order. 3.80.2 then raises an error a call left pending on a
// secret value; there are no secret values here.
//
// Registered on both Lua states, as 3.80.2 does.

#include "Game.h"

namespace BaseLib::MapValues {

namespace {

namespace Lua = Game::Lua;

int __cdecl Script_mapvalues(void *L) {
    Lua::CheckType(L, 1, Lua::TYPE_FUNCTION);
    const int top = Lua::GetTop(L);
    for (int i = 2; i <= top; ++i) {
        Lua::PushValue(L, 1);
        Lua::PushValue(L, i);
        Lua::Call(L, 1, 1);
        Lua::Replace(L, i);
    }
    return top - 1;
}

void RegisterFunctions() {
    Lua::RegisterGlobalFunction("mapvalues", &Script_mapvalues);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace BaseLib::MapValues
