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

// `numTableNodes, numArrayNodes, maxArrayIndex = table.count(table)` as
// 3.80.2 has it (wrapper 0x140D327A0, body 0x140D328B0; registered with
// table.create and C_TableUtil.FindIndexedMismatch by 0x140D32F40 in both
// states). The argument is the generated reader for any value (0x140C6FA00):
// nil or none is the usage error, and a value that is not a table returns
// nothing. A table is counted by 0x1428DAF50, which reads the live entries,
// not the allocated sizes:
//   numTableNodes  every entry.
//   numArrayNodes  each entry of the array part, and each entry of the hash
//                  part whose key is a whole number from 1 to 2147483647.
//   maxArrayIndex  the largest of those keys, 0 when there is none.
// The array part's keys are 1 to its size, so every key that lua_next gives
// counts the same: this walks the table with lua_next. A numeric key is only
// read with lua_tonumber; lua_tolstring would turn it into a string in place
// and break the walk.

#include "Game.h"
#include "lua/Arg.h"

#include <cmath>

namespace Table::Count {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;

constexpr const char *kUsage = "Usage: local numTableNodes, numArrayNodes, maxArrayIndex = table.count(table)";

int __cdecl Script_table_count(void *L) {
    if (Lua::Type(L, 1) <= Lua::TYPE_NIL) {
        Arg::Usage(L, 1, kUsage);
        return 0;
    }
    if (Lua::Type(L, 1) != Lua::TYPE_TABLE)
        return 0;

    int numTableNodes = 0;
    int numArrayNodes = 0;
    int maxArrayIndex = 0;
    Lua::PushNil(L);
    while (Lua::Next(L, 1) != 0) {
        ++numTableNodes;
        if (Lua::Type(L, -2) == Lua::TYPE_NUMBER) {
            const double key = Lua::ToNumber(L, -2);
            if (key > 0.0 && key <= 2147483647.0 && std::trunc(key) == key) {
                ++numArrayNodes;
                if (static_cast<int>(key) > maxArrayIndex)
                    maxArrayIndex = static_cast<int>(key);
            }
        }
        Lua::SetTop(L, -2); // pop the value, keep the key for the next lua_next
    }
    Lua::PushNumber(L, numTableNodes);
    Lua::PushNumber(L, numArrayNodes);
    Lua::PushNumber(L, maxArrayIndex);
    return 3;
}

void RegisterFunctions() {
    Lua::RegisterTableFunction("table", "count", &Script_table_count);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace Table::Count
