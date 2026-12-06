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

// `C_QuestLog.RequestLoadQuestByID(questID)` + the modern
// `QUEST_DATA_LOAD_RESULT(questID, success)` event. The query itself goes
// through src/cache/Cache.cpp, as item and player-name loads do.
//
// 3.3.5's `Script_GetQuestLink` already kicks off `CMSG_QUEST_QUERY`
// for uncached quests via the engine's `_GetRecord` callback slot;
// what we add is (a) the modern Lua entry point, and (b) the
// completion event that fires after `SMSG_QUEST_QUERY_RESPONSE` lands.
// Neither exists in 3.3.5 natively.

#include "Game.h"
#include "cache/Cache.h"
#include "event/Custom.h"

#include <cstdint>

namespace Quest::Data {

namespace {

constexpr const char *kQuestDataLoadResult = "QUEST_DATA_LOAD_RESULT";
const Event::Custom::AutoReserve _reserve{kQuestDataLoadResult};

void FireQuestDataLoadResult(int questID, int success) {
    const int eventID = Event::Custom::Lookup(kQuestDataLoadResult);
    Event::Custom::Fire(eventID, "%d%b", questID, success);
}

// The cache answers with the record, or with the server's "no such quest"
// reply.
void OnQuestLoaded(uint64_t questID, bool success, uint32_t /*flags*/) {
    FireQuestDataLoadResult(static_cast<int>(questID), success ? 1 : 0);
}

const ::Cache::Client _cacheClient{::Cache::KIND_QUEST, &OnQuestLoaded};

// Explicit-request path. If the quest is already cached, the engine won't
// invoke a callback, so fire the event now: addons get the same notification
// whatever the cache state, matching modern semantics.
void Request(uint32_t questID) {
    if (::Cache::Track(::Cache::KIND_QUEST, questID, 1))
        FireQuestDataLoadResult(static_cast<int>(questID), 1);
}

int __cdecl Script_RequestLoadQuestByID(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::Error(L,
            "Usage: C_QuestLog.RequestLoadQuestByID(questID)");
    const int questID = static_cast<int>(Game::Lua::ToNumber(L, 1));
    if (questID <= 0)
        return 0;
    Request(static_cast<uint32_t>(questID));
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_QuestLog", "RequestLoadQuestByID",
                                     &Script_RequestLoadQuestByID);
    // QUEST_DATA_LOAD_RESULT name reserved at file scope via AutoReserve.
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::Data
