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

// `table = table.create(arraySizeHint [, nodeSizeHint])` as 3.80.2 has it
// (wrapper 0x140D32A50, body 0x140D32B50; registered by 0x140D32F40 in both
// states). Both hints are int32 arguments (0x140A91460), the node hint 0 when
// missing. A negative hint is 0, then lua_createtable. The new table is the
// one return.
//
// 3.80.2 caps each hint at 0x100000. This client's Lua limits a block to
// MAX_SIZET 0x1000000 bytes and raises "memory allocation error: block too
// big" past it, so each hint is capped at the largest part it allocates:
//   array  setarrayvector (0x0085C190) takes size + 1 <= 0x100000 16-byte
//          slots, so 0xFFFFF.
//   hash   setnodevector (0x0085C200) rounds up to 2^n 40-byte nodes and
//          takes 2^n + 1 <= 0x66666, so 2^18.

#include "Game.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Table::Create {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;

constexpr const char *kUsage = "Usage: local table = table.create(arraySizeHint [, nodeSizeHint])";
constexpr int32_t kMaxArrayHint = 0xFFFFF;
constexpr int32_t kMaxNodeHint = 1 << 18;

int Clamp(int32_t hint, int32_t max) {
    return hint < 0 ? 0 : (hint > max ? max : hint);
}

int __cdecl Script_table_create(void *L) {
    int32_t arraySize = 0;
    int32_t nodeSize = 0;
    Arg::Int32(L, 1, kUsage, arraySize);
    Arg::Int32(L, 2, kUsage, nodeSize, true);
    Lua::CreateTable(L, Clamp(arraySize, kMaxArrayHint), Clamp(nodeSize, kMaxNodeHint));
    return 1;
}

void RegisterFunctions() {
    Lua::RegisterTableFunction("table", "create", &Script_table_create);
}

const Game::ModuleAutoRegister _autoreg{&RegisterFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFunctions};

} // namespace

} // namespace Table::Create
