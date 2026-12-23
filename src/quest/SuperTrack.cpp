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

// The super-tracked quest, as 3.80.2 has it (WowClassicGM-China.exe
// 3.80.2.69496, the quest log table at 0x1444CAAF0):
//   - SetSuperTrackedQuestID([questID]) (FUN_141704C40): the quest, or the
//     selected quest without a number; 0 for one that is not in the log (and
//     is no world quest, which 3.3.5 has none of). A change fires
//     SUPER_TRACKED_QUEST_CHANGED(superTrackedQuestID).
//   - GetSuperTrackedQuestID() (FUN_141704D10): the quest, 0 for none.
// The quest log's init on each character login clears it without the event
// (FUN_1416E8E20); 3.3.5's is CGQuestLog::InitializeGame, so a /reload keeps
// it.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "quest/Log.h"

#include <cstdint>

namespace Quest::SuperTrack {

namespace {

constexpr const char *kChanged = "SUPER_TRACKED_QUEST_CHANGED";
const Event::Custom::AutoReserve _reserve{kChanged};

int g_questID = 0;

int __cdecl Script_SetSuperTrackedQuestID(void *L) {
    int questID = Game::Lua::IsNumber(L, 1)
                      ? static_cast<int32_t>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 1)))
                      : Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_LOG_SELECTED_QUEST);
    if (Log::IndexForQuestID(questID) == 0)
        questID = 0;
    if (questID != g_questID) {
        g_questID = questID;
        Event::Custom::Fire(Event::Custom::Lookup(kChanged), "%d", questID);
    }
    return 0;
}

int __cdecl Script_GetSuperTrackedQuestID(void *L) {
    Game::Lua::PushNumber(L, g_questID);
    return 1;
}

using InitializeGame_t = void(__cdecl *)();
InitializeGame_t InitializeGame_o = nullptr;

void __cdecl InitializeGame_h() {
    InitializeGame_o();
    g_questID = 0;
}

const Game::HookAutoRegister _hook{Offsets::FUN_QUESTLOG_INITIALIZE_GAME, reinterpret_cast<void *>(&InitializeGame_h),
                                   reinterpret_cast<void **>(&InitializeGame_o)};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("SetSuperTrackedQuestID", &Script_SetSuperTrackedQuestID);
    Game::Lua::RegisterGlobalFunction("GetSuperTrackedQuestID", &Script_GetSuperTrackedQuestID);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::SuperTrack
