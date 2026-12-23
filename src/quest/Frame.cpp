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

// GetQuestID(), as 3.80.2 has it (WowClassicGM-China.exe 3.80.2.69496,
// FUN_141A70150, in the questgiver panel's table next to GetTitleText): the
// quest the questgiver panel shows, always a number. Entering the world sets
// it to 0, and it keeps the last quest after the panel closes.

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"

#include <cstdint>

namespace Quest::Frame {

namespace {

int __cdecl Script_GetQuestID(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_FRAME_QUEST_ID)));
    return 1;
}

void RegisterLuaFunctions() { Game::Lua::RegisterGlobalFunction("GetQuestID", &Script_GetQuestID); }

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::Frame
