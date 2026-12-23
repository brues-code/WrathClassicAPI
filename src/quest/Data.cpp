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

// Loading quest records (the quest cache, through src/cache/Cache.cpp), the two
// ways a load reports back:
//   - QUEST_LOG_UPDATE, for the quest reads (Load). 3.80.2 passes the quest
//     log's own callback (FUN_1416E7B30) on a miss, which queues
//     QUEST_LOG_UPDATE when the record arrives (FUN_140EC2C50), as 3.3.5's
//     QuestQueryCallback (0x005DE930) does.
//   - QUEST_DATA_LOAD_RESULT(questID, success), for the modern
//     C_QuestLog.RequestLoadQuestByID, at once when the quest is cached.
//
// HaveQuestData(questID), as 3.80.2 has it (FUN_1416FAF10): whether the
// record is cached; a miss asks for it.

#include "quest/Data.h"

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "event/Custom.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Quest::Data {

namespace {

// Cache::Track flags: who is waiting for the record.
constexpr uint32_t kLogUpdate = 1;  // a quest read: QUEST_LOG_UPDATE
constexpr uint32_t kLoadResult = 2; // RequestLoadQuestByID: QUEST_DATA_LOAD_RESULT

constexpr const char *kQuestDataLoadResult = "QUEST_DATA_LOAD_RESULT";
const Event::Custom::AutoReserve _reserve{kQuestDataLoadResult};

void FireQuestDataLoadResult(int questID, int success) {
    const int eventID = Event::Custom::Lookup(kQuestDataLoadResult);
    Event::Custom::Fire(eventID, "%d%b", questID, success);
}

// The cache answers with the record, or with the server's "no such quest"
// reply.
void OnQuestLoaded(uint64_t questID, bool success, uint32_t flags) {
    if ((flags & kLogUpdate) != 0 && success) {
        using SendUniqueSignal_t = void(__cdecl *)(int eventID);
        const int eventID = Event::Custom::Lookup("QUEST_LOG_UPDATE");
        if (eventID >= 0)
            reinterpret_cast<SendUniqueSignal_t>(Offsets::FUN_SCRIPT_SEND_UNIQUE_SIGNAL)(eventID);
    }
    if ((flags & kLoadResult) != 0)
        FireQuestDataLoadResult(static_cast<int>(questID), success ? 1 : 0);
}

const ::Cache::Client _cacheClient{::Cache::KIND_QUEST, &OnQuestLoaded};

// Explicit-request path. If the quest is already cached, the engine won't
// invoke a callback, so fire the event now: addons get the same notification
// whatever the cache state, matching modern semantics.
void Request(uint32_t questID) {
    if (::Cache::Track(::Cache::KIND_QUEST, questID, kLoadResult))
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

int __cdecl Script_HaveQuestData(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::Error(L, "Usage: HaveQuestData(questID");
    const int questID = static_cast<int32_t>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 1)));
    Game::Lua::PushBool(L, Load(questID) != nullptr);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_QuestLog", "RequestLoadQuestByID",
                                     &Script_RequestLoadQuestByID);
    Game::Lua::RegisterGlobalFunction("HaveQuestData", &Script_HaveQuestData);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

const uint8_t *Load(int questID) {
    if (questID <= 0)
        return nullptr;
    const auto key = static_cast<uint32_t>(questID);
    if (const uint8_t *record = ::Cache::Record(::Cache::KIND_QUEST, key))
        return record;
    ::Cache::Track(::Cache::KIND_QUEST, key, kLogUpdate);
    return nullptr;
}

} // namespace Quest::Data
