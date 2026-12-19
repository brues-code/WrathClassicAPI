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

// Two string globals as 3.80.2 has them:
//
//   strsplittable(separators, str [, pieces]) (0x1405C0090) — strsplit's
//   split into a new array table. Both strings are luaL_checklstring, pieces
//   luaL_optinteger (0 by default). Each byte of `str` that is one of the
//   `separators` ends a piece, until `pieces - 1` pieces are made; what is
//   left is the last piece. A negative `pieces` or 1 gives the whole string
//   as the one piece. Both strings are read up to their first NUL. 3.80.2
//   marks each piece secret when the call is in a secret context; there are
//   no secret values here.
//
//   strcmputf8i(string1, string2) (0x1405C32E0) — lua_isstring on both, else
//   luaL_error "Usage: strcmputf8i(string1, string2)"; then
//   SStrCmpUTF8I(string1, string2, STORM_MAX_STR) as a number. This client's
//   SStrCmpUTF8I (FUN_SSTR_CMP_UTF8_I) folds case as 3.80.2's (0x1429AF070)
//   does, except that 3.80.2 also folds U+00FF to U+0178.
//
// Registered on both Lua states, as 3.80.2 does.

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace BaseLib::StringLib {

namespace {

namespace Lua = Game::Lua;

using StrCmpUtf8I_t = int(__stdcall *)(const char *a, const char *b, uint32_t maxChars);

int __cdecl Script_strsplittable(void *L) {
    const char *separators = Lua::CheckLString(L, 1, nullptr);
    const char *str = Lua::CheckLString(L, 2, nullptr);
    const int pieces = Lua::OptInteger(L, 3, 0);
    Lua::NewTable(L);

    int count = 0;
    const char *start = str;
    if (pieces >= 0 && pieces != 1) {
        for (const char *p = str; *p != '\0' && count != pieces - 1; ++p) {
            for (const char *s = separators; *s != '\0'; ++s) {
                if (*s == *p) {
                    Lua::PushLString(L, start, static_cast<unsigned int>(p - start));
                    Lua::RawSetI(L, -2, ++count);
                    start = p + 1;
                    break;
                }
            }
        }
    }
    Lua::PushString(L, start);
    Lua::RawSetI(L, -2, count + 1);
    return 1;
}

int __cdecl Script_strcmputf8i(void *L) {
    if (!Lua::IsString(L, 1) || !Lua::IsString(L, 2)) {
        Lua::Error(L, "Usage: strcmputf8i(string1, string2)");
        return 0;
    }
    const char *b = Lua::ToString(L, 2);
    const char *a = Lua::ToString(L, 1);
    const auto compare = reinterpret_cast<StrCmpUtf8I_t>(Offsets::FUN_SSTR_CMP_UTF8_I);
    Lua::PushNumber(L, compare(a, b, Offsets::STORM_MAX_STR));
    return 1;
}

void RegisterFunctions() {
    Lua::RegisterGlobalFunction("strsplittable", &Script_strsplittable);
    Lua::RegisterGlobalFunction("strcmputf8i", &Script_strcmputf8i);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace BaseLib::StringLib
