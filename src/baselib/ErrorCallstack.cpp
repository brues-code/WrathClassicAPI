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

// `GetCallstackHeight()`, `GetErrorCallstackHeight()` and
// `SetErrorCallstackHeight([height])`, the call stack heights 3.80.2 keeps
// (registered with the frame-script globals by 0x140C6B070). An error handler
// turns them into the debugstack level of the code that failed, however many
// functions sit between that code and the handler:
//     debugstack(GetCallstackHeight() - (GetErrorCallstackHeight() - 1))
//
// A height counts call records (CallInfo). GetCallstackHeight (0x140C69AF0)
// is `(ci - base_ci) - 1` of the main Lua state, so the caller is 1 and a
// lost tail call does not count; lua_getstack's i_ci for level 0 is that
// `ci - base_ci`.
//
// 3.80.2's error function (0x1405B6400) records the height before it calls
// the seterrorhandler function and clears it after, unless one is set: it
// walks up from itself to the first level whose `what` is "Lua" (past error,
// assert, a main chunk and tail levels) and stores its own record index less
// that level's distance, or 0 when there is none. This client's error
// function (FrameScript_HandleError 0x00819730, VAR_FRAMESCRIPT_ERROR_FUNCTION_REF)
// records nothing, and needs to record nothing: every error report runs it as
// a C function — each script's pcall passes it as the errfunc, which Lua
// calls where the error is raised, before the stack unwinds, and
// FrameScript_CompileFunction pcalls it with a compile error — and it calls
// the seterrorhandler function with lua_call. So while a handler runs, the
// error function's level is on the stack, and GetErrorCallstackHeight
// computes from it what 3.80.2 stored.
//
// A height set with SetErrorCallstackHeight (0x140C6ABD0) wins over a raised
// error, as in 3.80.2, whose error function leaves a set height alone. Only
// SetErrorCallstackHeight(nil) clears it. Its argument is the generated
// optional int32 reader (0x140AB34C0 -> 0x140A91460), raised as a named
// luaL_argerror: 3.80.2 registers it without the pcall wrapper.
//
// Registered on both Lua states. A new state starts with no height set.

#include "Game.h"
#include "lua/Arg.h"

#include <cstdint>
#include <optional>

namespace BaseLib::ErrorCallstack {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;

constexpr const char *kSetUsage = "Usage: SetErrorCallstackHeight([height])";

std::optional<int> g_setHeight;

// The innermost call level whose function is the engine's error function, or
// 0 when no error is being reported.
int ErrorFunctionLevel(void *L) {
    const int errorFunction = Lua::PushErrorHandler(L);
    if (errorFunction == 0)
        return 0;
    int found = 0;
    Lua::Debug ar{};
    for (int level = 1; Lua::GetStack(L, level, &ar); ++level) {
        Lua::GetInfo(L, "f", &ar); // the level's function; nil for a lost tail call
        const bool match = Lua::RawEqual(L, -1, errorFunction) != 0;
        Lua::SetTop(L, -2);
        if (match) {
            found = level;
            break;
        }
    }
    Lua::SetTop(L, errorFunction - 1);
    return found;
}

// The height 3.80.2's error function would have stored for the error being
// reported. Nothing when no error is being reported.
std::optional<int> RaisedHeight(void *L) {
    const int errorLevel = ErrorFunctionLevel(L);
    if (errorLevel == 0)
        return std::nullopt;
    Lua::Debug ar{};
    if (!Lua::GetStack(L, errorLevel, &ar))
        return std::nullopt;
    const int errorRecord = ar.i_ci;
    for (int k = 0; Lua::GetStack(L, errorLevel + k, &ar); ++k) {
        Lua::GetInfo(L, "S", &ar);
        if (ar.what != nullptr && ar.what[0] == 'L') // "Lua", not "C", "main" or "tail"
            return errorRecord - k;
    }
    return 0;
}

int __cdecl Script_GetCallstackHeight(void *L) {
    void *M = Lua::State();
    Lua::Debug ar{};
    const int height = M != nullptr && Lua::GetStack(M, 0, &ar) ? ar.i_ci - 1 : 0;
    Lua::PushNumber(L, height);
    return 1;
}

int __cdecl Script_GetErrorCallstackHeight(void *L) {
    const std::optional<int> height = g_setHeight ? g_setHeight : RaisedHeight(L);
    if (height)
        Lua::PushNumber(L, *height);
    else
        Lua::PushNil(L);
    return 1;
}

int __cdecl Script_SetErrorCallstackHeight(void *L) {
    if (Lua::Type(L, 1) <= Lua::TYPE_NIL) {
        g_setHeight.reset();
        return 0;
    }
    int32_t height = 0;
    Arg::Error e;
    if (!Arg::Int32(L, 1, kSetUsage, height, false, &e)) {
        Arg::RaiseNamed(L, e);
        return 0;
    }
    g_setHeight = height;
    return 0;
}

void RegisterFunctions() {
    g_setHeight.reset();
    Lua::RegisterGlobalFunction("GetCallstackHeight", &Script_GetCallstackHeight);
    Lua::RegisterGlobalFunction("GetErrorCallstackHeight", &Script_GetErrorCallstackHeight);
    Lua::RegisterGlobalFunction("SetErrorCallstackHeight", &Script_SetErrorCallstackHeight);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace BaseLib::ErrorCallstack
