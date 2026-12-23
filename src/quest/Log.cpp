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

// Quest log lookups by questID.
//
// As 3.80.2 has them (WowClassicGM-China.exe 3.80.2.69496, the quest log
// table at 0x1444CAAF0):
//   - GetQuestLogIndexByID(questID) (FUN_141704070): the 1-based row, 0 when
//     the quest is not in the log.
//   - IsQuestComplete(questID) (FUN_141704F20): in the log and ready to hand
//     in (objectives met, or none).
//   - IsUnitOnQuestByQuestID(questID, unit) (FUN_1416FCC80): the unit has the
//     quest in its log. 3.3.5's IsUnitOnQuest (0x005E4070) shows which units
//     those are: the player and the party members near enough to be seen.
// Each raises its "Usage:" line (luaL_error) for a missing or non-number
// questID, and reads the number as lua_tointeger does.
//
// C_QuestLog, as its 3.80.2 registration (FUN_140D8E400) has it:
//   - GetMaxNumQuests() (FUN_140D8D690), GetMaxNumQuestsCanAccept()
//     (FUN_140D8D720): 25.
//   - IsOnQuest(questID) (FUN_140D8DEE0): the quest is in one of the player's
//     quest log slots (3.3.5's CGQuestLog::IsOnQuest).
//
// And the modern C_QuestLog.GetQuestIDForLogIndex and ReadyForTurnIn.

#include "quest/Log.h"

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Quest::Log {

namespace {

using IsQuestCompleteEx_t = int(__cdecl *)(uint32_t logIndex0, int requireObjectives);

} // namespace

bool IsReadyForTurnIn(uint32_t questID) {
    using HasNoObjectives_t = bool(__cdecl *)(uint32_t logIndex0);

    const int index1 = IndexForQuestID(static_cast<int>(questID));
    if (index1 <= 0)
        return false;
    const uint32_t index0 = static_cast<uint32_t>(index1 - 1);
    return reinterpret_cast<IsQuestCompleteEx_t>(Offsets::FUN_QUEST_IS_COMPLETE_EX)(index0, 1) != 0 ||
           reinterpret_cast<HasNoObjectives_t>(Offsets::FUN_QUEST_HAS_NO_OBJECTIVES)(index0);
}

bool ObjectivesComplete(int questID) {
    // The engine passes GetQuestIndex(questID) - 1 as it is: -1 for a quest
    // not in the log, which IsQuestCompleteEx rejects.
    const auto index0 = static_cast<uint32_t>(IndexForQuestID(questID) - 1);
    return reinterpret_cast<IsQuestCompleteEx_t>(Offsets::FUN_QUEST_IS_COMPLETE_EX)(index0, 1) != 0;
}

const uint8_t *PlayerSlot(int questID) {
    const int row = IndexForQuestID(questID) - 1;
    const void *player = Unit::LocalPlayer();
    if (row < 0 || player == nullptr)
        return nullptr;
    const auto *entry = reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(Offsets::VAR_QUEST_LOG_ENTRIES)) +
                        static_cast<uintptr_t>(row) * Offsets::QUEST_LOG_ENTRY_STRIDE;
    const auto slot = Object::Read<uint32_t>(entry, Offsets::OFF_QUEST_LOG_SLOT);
    const auto *data = Object::Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO);
    if (slot >= static_cast<uint32_t>(Offsets::PLAYER_QUEST_LOG_SLOTS) || data == nullptr)
        return nullptr;
    return data + Offsets::OFF_PLAYER_QUEST_LOG + slot * Offsets::PLAYER_QUEST_LOG_STRIDE;
}

namespace {

// The questID argument of the legacy globals: lua_tointeger's int.
int QuestIDArg(void *L) {
    return static_cast<int32_t>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 1)));
}

// The unit has `questID` in one of its quest log slots: the player, or a party
// member the client can see (Script_IsUnitOnQuest's test).
bool UnitHasQuest(const char *token, int questID) {
    const uint64_t guid = Unit::GuidForToken(token);
    using IsMember_t = int(__cdecl *)(const uint64_t *guid);
    if (guid == 0 || reinterpret_cast<IsMember_t>(Offsets::FUN_PARTY_IS_MEMBER)(&guid) == 0)
        return false;
    const void *player = Object::ByGuid(guid, Offsets::OBJ_FLAGS_PLAYER);
    if (player == nullptr ||
        (Object::Read<uint32_t>(player, Offsets::OFF_OBJECT_MODEL_FLAGS) & Offsets::OBJECT_MODEL_FLAG_DISABLED) != 0)
        return false;
    const auto *data = Object::Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO);
    if (data == nullptr)
        return false;
    for (int slot = 0; slot < Offsets::PLAYER_QUEST_LOG_SLOTS; ++slot)
        if (Object::Read<int32_t>(data, Offsets::OFF_PLAYER_QUEST_LOG + slot * Offsets::PLAYER_QUEST_LOG_STRIDE) ==
            questID)
            return true;
    return false;
}

int __cdecl Script_GetQuestLogIndexByID(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::Error(L, "Usage: GetQuestLogIndexByID(questID)");
    Game::Lua::PushNumber(L, static_cast<double>(IndexForQuestID(QuestIDArg(L))));
    return 1;
}

int __cdecl Script_IsQuestComplete(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::Error(L, "Usage: IsQuestComplete(questID");
    Game::Lua::PushBool(L, IsReadyForTurnIn(static_cast<uint32_t>(QuestIDArg(L))));
    return 1;
}

int __cdecl Script_IsUnitOnQuestByQuestID(void *L) {
    if (!Game::Lua::IsNumber(L, 1) || !Game::Lua::IsString(L, 2))
        return Game::Lua::Error(L, "Usage: IsUnitOnQuestByQuestID(questID, \"unit\")");
    const int questID = QuestIDArg(L);
    Game::Lua::PushBool(L, questID != 0 && UnitHasQuest(Game::Lua::ToString(L, 2), questID));
    return 1;
}

// The log holds as many quests as the player has quest log slots. 3.80.2
// gives 20 for GetMaxNumQuestsCanAccept on an account its client flags
// (FUN_140D8D720); 3.3.5 has no such limit.
int __cdecl Script_GetMaxNumQuests(void *L) {
    Game::Lua::PushNumber(L, Offsets::PLAYER_QUEST_LOG_SLOTS);
    return 1;
}

int __cdecl Script_GetMaxNumQuestsCanAccept(void *L) {
    Game::Lua::PushNumber(L, Offsets::PLAYER_QUEST_LOG_SLOTS);
    return 1;
}

int __cdecl Script_IsOnQuest(void *L) {
    int32_t questID = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: local isOnQuest = C_QuestLog.IsOnQuest(questID)", questID);
    using HasQuest_t = int(__cdecl *)(int questID);
    Game::Lua::PushBool(L, reinterpret_cast<HasQuest_t>(Offsets::FUN_QUEST_LOG_HAS_QUEST)(questID) != 0);
    return 1;
}

int __cdecl Script_GetQuestIDForLogIndex(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1,
            "Usage: C_QuestLog.GetQuestIDForLogIndex(questLogIndex)");
    const uint32_t questID = QuestIDForRow(static_cast<int>(Game::Lua::ToNumber(L, 1)) - 1);
    if (questID == 0)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(questID));
    return 1;
}

// `C_QuestLog.ReadyForTurnIn(questID)` — true when the quest is in the
// log and ready to hand in, by the same test the quest giver's own panels
// use; false for a failed or expired quest or one not in the log.
int __cdecl Script_ReadyForTurnIn(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1,
            "Usage: C_QuestLog.ReadyForTurnIn(questID)");
    const double questID = Game::Lua::ToNumber(L, 1);
    Game::Lua::PushBool(L, questID > 0 && IsReadyForTurnIn(static_cast<uint32_t>(questID)));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetQuestLogIndexByID", &Script_GetQuestLogIndexByID);
    Game::Lua::RegisterGlobalFunction("IsQuestComplete", &Script_IsQuestComplete);
    Game::Lua::RegisterGlobalFunction("IsUnitOnQuestByQuestID", &Script_IsUnitOnQuestByQuestID);
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetMaxNumQuests", &Script_GetMaxNumQuests);
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetMaxNumQuestsCanAccept", &Script_GetMaxNumQuestsCanAccept);
    Game::Lua::RegisterTableFunction("C_QuestLog", "IsOnQuest", &Script_IsOnQuest);
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetQuestIDForLogIndex",
                                     &Script_GetQuestIDForLogIndex);
    Game::Lua::RegisterTableFunction("C_QuestLog", "ReadyForTurnIn",
                                     &Script_ReadyForTurnIn);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::Log
