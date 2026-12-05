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

// `Mixin(object, ...)` and `CreateFromMixins(...)` — the FrameXML table-mixin
// primitives. Modern WoW provides these as engine C functions (in TableUtil); we
// do the same rather than leaving them in the !!!WrathClassicAPI addon so they
// exist whenever the DLL is injected, even if the addon is disabled. The
// composite `CreateAndInitFromMixin` (which calls a Lua `:Init` method) stays
// Lua-side in the addon, mirroring retail's Mixin.lua.
//
//   Mixin(object, ...)      -- shallow-copy every key/value from each table
//                              argument onto `object`; returns `object`.
//   CreateFromMixins(...)   -- Mixin({}, ...); returns the new table.
// Every argument must be a table; anything else raises the usage error (3.80
// natives FUN_140c6a530 / FUN_140c695b0 check each argument the same way).

#include "baselib/Mixin.h"

#include "Game.h"

namespace BaseLib::Mixin {

// Uses SetTable, not RawSet, to match the Lua form's `object[k] = v` (honors
// any __newindex).
void Into(void *L, int dstIdx, int srcIdx) {
    Game::Lua::PushNil(L);
    while (Game::Lua::Next(L, srcIdx) != 0) {
        // stack top: ..., key (-2), value (-1). Copy both so the originals
        // survive for the next Next() iteration.
        Game::Lua::PushValue(L, -2);    // key copy
        Game::Lua::PushValue(L, -2);    // value copy
        Game::Lua::SetTable(L, dstIdx); // dst[key] = value; pops the two copies
        Game::Lua::SetTop(L, -2);       // pop value, leave key for Next()
    }
}

namespace {

int __cdecl Script_Mixin(void *L) {
    const int top = Game::Lua::GetTop(L);
    for (int i = 1; i <= (top < 1 ? 1 : top); ++i)
        if (Game::Lua::Type(L, i) != Game::Lua::TYPE_TABLE)
            Game::Lua::Error(L, "Usage: local outObject = Mixin(object, ...)");
    for (int i = 2; i <= top; ++i)
        Into(L, 1, i);
    Game::Lua::PushValue(L, 1); // return object
    return 1;
}

int __cdecl Script_CreateFromMixins(void *L) {
    const int top = Game::Lua::GetTop(L);
    for (int i = 1; i <= top; ++i)
        if (Game::Lua::Type(L, i) != Game::Lua::TYPE_TABLE)
            Game::Lua::Error(L, "Usage: local object = CreateFromMixins(...)");
    Game::Lua::NewTable(L); // new object at index top + 1
    const int objIdx = top + 1;
    for (int i = 1; i <= top; ++i)
        Into(L, objIdx, i);
    Game::Lua::SetTop(L, objIdx); // the new table is the sole result
    return 1;
}

void RegisterFns() {
    Game::Lua::RegisterGlobalFunction("Mixin", &Script_Mixin);
    Game::Lua::RegisterGlobalFunction("CreateFromMixins", &Script_CreateFromMixins);
}

// Pure table helpers — register on both the in-game and glue states so they're
// always present (matching the "always available" intent).
const Game::ModuleAutoRegister _autoreg{&RegisterFns};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFns};

} // namespace

} // namespace BaseLib::Mixin
