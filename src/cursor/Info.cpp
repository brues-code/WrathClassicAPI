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

// GetCursorInfo for a spell, as 3.80.2 has it (FUN_141B9BFF0): "spell", slot,
// bookType, then the spellID and the base spell it overrides, nil when it
// overrides none — 5 values. This client's spellbook has no override chain,
// so the fifth is always nil. A companion keeps its 3 values, as in 3.80.2.
//
// A post-hook on the engine's own GetCursorInfo appends the two values when it
// has pushed the 3 spell values.

#include "Game.h"
#include "Offsets.h"

#include <cstdint>
#include <cstring>

namespace Cursor::Info {

namespace {

Game::Lua::CFunction g_original = nullptr;

int __cdecl Script_GetCursorInfo_h(void *L) {
    const int count = g_original(L);
    const auto type = *reinterpret_cast<const int32_t *>(static_cast<uintptr_t>(Offsets::VAR_CURSOR_TYPE));
    if (count != 3 || type != Offsets::CURSOR_TYPE_SPELL)
        return count;
    const char *kind = Game::Lua::ToString(L, -3);
    if (kind == nullptr || std::strcmp(kind, "spell") != 0)
        return count;
    const auto spellID = *reinterpret_cast<const int32_t *>(static_cast<uintptr_t>(Offsets::VAR_CURSOR_SPELL_ID));
    Game::Lua::PushNumber(L, static_cast<double>(spellID));
    Game::Lua::PushNil(L);
    return 5;
}

const Game::HookAutoRegister _hook{Offsets::FUN_SCRIPT_GET_CURSOR_INFO,
                                   reinterpret_cast<void *>(&Script_GetCursorInfo_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Cursor::Info
