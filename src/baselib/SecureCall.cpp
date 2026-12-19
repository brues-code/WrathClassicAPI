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

// `securecallfunction(func, ...)`, `securecallmethod(object, method, ...)` and
// `secureexecuterange(tbl, func, ...)`, as 3.80.2 has them, built from the
// steps of this client's own securecall (0x00816F30):
//   - securecallfunction (3.80.2 0x1405C08D0) is securecall without the name
//     lookup: it calls func(...) and returns its results. A string is a value
//     that cannot be called.
//   - securecallmethod (0x140C6AA30) checks object is a table and method a
//     string with luaL_checktype, then calls object[method](object, ...), the
//     method read raw (no metatable).
//   - secureexecuterange (0x1405C1670) raises luaL_error's
//     "Usage: secureexecuterange(table, callback)" unless tbl is a table and
//     func a function, then calls func(key, value, ...) for each entry in
//     `next` order, one entry a step (0x1405C1710). It returns nothing.
// Each call runs inside securecall's taint barrier: the code starts with the
// caller's taint, and the caller has its own taint back after. The call is a
// lua_pcall under the engine's script error function, so an error is reported
// and the call returns nothing; each result gets the caller's taint.
// secureexecuterange has a barrier and a pcall for each entry, and an error in
// one does not stop the walk. 3.80.2 queues those errors (FUN_1405BFA60) with
// a stack it writes itself, to report later; here they go to the error
// function at once, as securecall's do.
//
// Registered on both Lua states, like securecall.

#include "Game.h"
#include "lua/Taint.h"

namespace BaseLib::SecureCall {

namespace {

// securecall's call: the function at stack index 1 with the values above it,
// under the error function. Gives each result `taint` and returns how many
// there are, 0 after an error.
int Call(void *L, const char *taint) {
    if (Game::Lua::GetTop(L) == 0)
        Game::Lua::PushNil(L);
    int errfunc = 0;
    if (Game::Lua::PushErrorHandler(L) != 0) {
        Game::Lua::Insert(L, 1); // [error function, func, args...]
        errfunc = 1;
    }
    if (Game::Lua::PCall(L, Game::Lua::GetTop(L) - errfunc - 1, Game::Lua::MULTRET, errfunc) != 0) {
        Game::Lua::SetTop(L, 0);
        return 0;
    }
    if (errfunc != 0)
        Game::Lua::Remove(L, 1);
    const int n = Game::Lua::GetTop(L);
    for (int i = 1; i <= n; ++i)
        Game::Lua::Taint::SetValue(L, i, taint);
    return n;
}

int __cdecl Script_securecallfunction(void *L) {
    const char *const saved = Game::Lua::Taint::Enter(false);
    const int n = Call(L, saved);
    Game::Lua::Taint::Leave(saved);
    return n;
}

int __cdecl Script_securecallmethod(void *L) {
    Game::Lua::CheckType(L, 1, Game::Lua::TYPE_TABLE);
    Game::Lua::CheckType(L, 2, Game::Lua::TYPE_STRING);
    const char *const saved = Game::Lua::Taint::Enter(false);
    Game::Lua::PushValue(L, 2);
    Game::Lua::RawGet(L, 1); // [object, method, args..., func]
    Game::Lua::Remove(L, 2); // [object, args..., func]
    Game::Lua::Insert(L, 1); // [func, object, args...]
    const int n = Call(L, saved);
    Game::Lua::Taint::Leave(saved);
    return n;
}

// One entry: the entry after the key on top of the stack, and
// func(key, value, extras...) called with it. `top` is the stack's top before
// the walk: tbl, func, then the extras. Leaves the entry's key on top for the
// next step and returns true, or false after the last entry.
bool Step(void *L, int top) {
    const char *const saved = Game::Lua::Taint::Enter(false);
    const bool found = Game::Lua::Next(L, 1) != 0; // [..., key, value]
    if (found) {
        const int errfunc = Game::Lua::PushErrorHandler(L);
        Game::Lua::PushValue(L, 2);
        Game::Lua::PushValue(L, top + 1);
        Game::Lua::PushValue(L, top + 2);
        for (int i = 3; i <= top; ++i)
            Game::Lua::PushValue(L, i);
        Game::Lua::PCall(L, top, 0, errfunc); // the key, the value, the top - 2 extras
        Game::Lua::SetTop(L, top + 1);
    }
    Game::Lua::Taint::Leave(saved);
    return found;
}

int __cdecl Script_secureexecuterange(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE || Game::Lua::Type(L, 2) != Game::Lua::TYPE_FUNCTION)
        return Game::Lua::Error(L, "Usage: secureexecuterange(table, callback)");
    const int top = Game::Lua::GetTop(L);
    // A step holds the key and the value, then pushes the error function,
    // func, the key, the value and the extras.
    if (Game::Lua::CheckStack(L, top + 4) == 0)
        return Game::Lua::Error(L, "stack overflow");
    Game::Lua::PushNil(L);
    while (Step(L, top)) {
    }
    return 0;
}

void RegisterFunctions() {
    Game::Lua::RegisterGlobalFunction("securecallfunction", &Script_securecallfunction);
    Game::Lua::RegisterGlobalFunction("securecallmethod", &Script_securecallmethod);
    Game::Lua::RegisterGlobalFunction("secureexecuterange", &Script_secureexecuterange);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace BaseLib::SecureCall
