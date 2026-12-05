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

// `C_QuestLog.GetQuestIDForLogIndex(questLogIndex)` and
// `C_QuestLog.ReadyForTurnIn(questID)` — modern WoW backports. Both
// read the same engine-side quest log array that
// `Script_GetQuestLogTitle` (FUN_005E5CC0) walks. The log holds
// quests AND category headers; helpers below skip headers (`+0x08
// != 0`) so callers see modern questID-keyed semantics.

#include "quest/Log.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace Quest::Log {

bool IsReadyForTurnIn(uint32_t questID) {
    using GetQuestIndex_t = int(__cdecl *)(int questID);
    using IsQuestCompleteEx_t = int(__cdecl *)(uint32_t logIndex0, int requireObjectives);
    using HasNoObjectives_t = bool(__cdecl *)(uint32_t logIndex0);

    const int index1 = reinterpret_cast<GetQuestIndex_t>(
        Offsets::FUN_QUEST_LOG_GET_QUEST_INDEX)(static_cast<int>(questID));
    if (index1 <= 0)
        return false;
    const uint32_t index0 = static_cast<uint32_t>(index1 - 1);
    return reinterpret_cast<IsQuestCompleteEx_t>(Offsets::FUN_QUEST_IS_COMPLETE_EX)(index0, 1) != 0 ||
           reinterpret_cast<HasNoObjectives_t>(Offsets::FUN_QUEST_HAS_NO_OBJECTIVES)(index0);
}

namespace {

// Returns base pointer of the active entry array. Used by both
// helpers below; kept as a one-liner to keep the call sites tidy.
inline const uint8_t *EntriesBase() {
    return reinterpret_cast<const uint8_t *>(Offsets::VAR_QUEST_LOG_ENTRIES);
}

inline int EntryCount() {
    return *reinterpret_cast<const int *>(Offsets::VAR_QUEST_LOG_COUNT);
}

inline const uint8_t *EntryAt(int index0) {
    return EntriesBase() + static_cast<size_t>(index0) * Offsets::QUEST_LOG_ENTRY_STRIDE;
}

inline bool IsHeader(const uint8_t *entry) {
    return *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_QUEST_LOG_IS_HEADER) != 0;
}

int __cdecl Script_GetQuestIDForLogIndex(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1,
            "Usage: C_QuestLog.GetQuestIDForLogIndex(questLogIndex)");
    const int index1 = static_cast<int>(Game::Lua::ToNumber(L, 1));
    const int index0 = index1 - 1;
    if (index0 < 0 || index0 >= EntryCount())
        return 0;

    const uint8_t *entry = EntryAt(index0);
    if (IsHeader(entry))
        return 0;

    const uint32_t questID =
        *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_QUEST_LOG_QUEST_ID);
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
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetQuestIDForLogIndex",
                                     &Script_GetQuestIDForLogIndex);
    Game::Lua::RegisterTableFunction("C_QuestLog", "ReadyForTurnIn",
                                     &Script_ReadyForTurnIn);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::Log
