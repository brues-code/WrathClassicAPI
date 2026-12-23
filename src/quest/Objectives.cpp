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

// C_QuestLog.GetQuestObjectives(questID), as 3.80.2 has it
// (WowClassicGM-China.exe 3.80.2.69496, FUN_140D8DA10 → FUN_141700630): nil
// for a quest whose record is not loaded (the miss asks for it), else an
// array with one table per objective line,
//
//   { text = string, type = string, finished = bool,
//     numFulfilled = number, numRequired = number }
//
// The lines are the quest log's: GetNumQuestLeaderBoards of them, each
// filled by GetQuestLeaderBoardByID with its text ("Kobold Vermin slain:
// 3/10"), type and done flag, the way the quest log shows them. A line the
// engine has nothing for stays "", "", false, 0, 0, as 3.80.2 leaves it.
//
// The counts follow 3.80.2's lines (FUN_1416F01D0): a creature, game object
// or player line counts the kills against the number needed, an item line
// the items carried (bank included, at most the number needed); an event,
// intermediate item, reputation or "log" line is 1 of 1 when done, else 0
// of 1. 3.80.2 reads the progress by questID, so a quest in the log counts
// from its log slot and any other quest counts 0. 3.80.2 never marks its
// event line done (it reads no log slot for it); here it is done when the
// quest log says so.

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "quest/Data.h"
#include "quest/Log.h"
#include "unit/Player.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace Quest::Objectives {

namespace {

// QuestLogLeaderBoardParams.
struct Params {
    int32_t index;
    int32_t requireLogEntry;
    int32_t countEmpty;
    int32_t showProgress;
    void *callbacks[4];
    void *param;
    char text[4096];
    char type[64];
    int32_t complete;
};
static_assert(offsetof(Params, text) == 0x24 && offsetof(Params, type) == 0x1024 &&
                  offsetof(Params, complete) == 0x1064 && sizeof(Params) == 0x1068,
              "QuestLogLeaderBoardParams layout");

enum class Kind { None, Event, Kill, Item, Intermediate, Players, Reputation, Log };

struct Line {
    Kind kind = Kind::None;
    int slot = 0;
};

template <typename T> T Field(const uint8_t *quest, uintptr_t offset, int slot = 0) {
    return Object::Read<T>(quest, offset + static_cast<uintptr_t>(slot) * sizeof(T));
}

bool IsCollectLine(const uint8_t *quest, int slot) {
    const int item = Field<int32_t>(quest, Offsets::OFF_QUEST_COLLECT_ITEM_ID, slot);
    return item > 0 && (item != Field<int32_t>(quest, Offsets::OFF_QUEST_STARTING_ITEM) ||
                        Field<int32_t>(quest, Offsets::OFF_QUEST_COLLECT_ITEM_COUNT, slot) > 1);
}

// Line `index` as GetQuestLeaderBoardByID walks to it: which kind, and
// which of its slots.
Line LineAt(const uint8_t *quest, int questID, int index) {
    int found = -1;
    if (Field<char>(quest, Offsets::OFF_QUEST_END_TEXT) != '\0') {
        found = 0;
        if (index == 0)
            return {Kind::Event, 0};
    }
    for (int i = 0; i < Offsets::QUEST_OBJECTIVES; ++i)
        if (Field<int32_t>(quest, Offsets::OFF_QUEST_OBJECTIVE_ID, i) != 0 && ++found == index)
            return {Kind::Kill, i};
    for (int i = 0; i < Offsets::QUEST_COLLECT_ITEMS; ++i)
        if (IsCollectLine(quest, i) && ++found == index)
            return {Kind::Item, i};
    const bool complete = Log::ObjectivesComplete(questID);
    if (!complete)
        for (int i = 0; i < Offsets::QUEST_INTERMEDIATE_ITEMS; ++i)
            if (Field<int32_t>(quest, Offsets::OFF_QUEST_INTERMEDIATE_ITEM_ID, i) > 0 && ++found == index)
                return {Kind::Intermediate, i};
    if (Field<uint32_t>(quest, Offsets::OFF_QUEST_PLAYERS_KILLED) != 0)
        return {Kind::Players, 0};
    const int faction = Field<int32_t>(quest, Offsets::OFF_QUEST_FRIENDLY_FACTION);
    if (faction != 0 && DBC::Record(Offsets::VAR_FACTION_DBC_MIN_INDEX, Offsets::VAR_FACTION_DBC_MAX_INDEX,
                                    Offsets::VAR_FACTION_DBC_INDEX_TABLE, faction) != nullptr)
        return {Kind::Reputation, 0};
    if (complete)
        return {Kind::Log, 0};
    return {};
}

int Kills(const uint8_t *slot, int objective) {
    return slot != nullptr
               ? Object::Read<uint16_t>(slot, Offsets::OFF_PLAYER_QUEST_LOG_COUNTS + objective * sizeof(uint16_t))
               : 0;
}

int ItemsCarried(int itemID) {
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return 0;
    using BagCount_t = int(__thiscall *)(void *bag, int itemID, uint32_t flags);
    return reinterpret_cast<BagCount_t>(Offsets::FUN_BAG_GET_ITEM_TYPE_COUNT)(
        player + Offsets::OFF_PLAYER_INVENTORY_MANAGER, itemID, Offsets::BAG_SEARCH_BANK);
}

struct Progress {
    int fulfilled;
    int required;
};

Progress ProgressOf(const uint8_t *quest, const uint8_t *slot, Line line, bool finished) {
    switch (line.kind) {
    case Kind::Kill:
        return {Kills(slot, line.slot), Field<int32_t>(quest, Offsets::OFF_QUEST_OBJECTIVE_COUNT, line.slot)};
    case Kind::Players:
        return {Kills(slot, 0), Field<int32_t>(quest, Offsets::OFF_QUEST_PLAYERS_KILLED)};
    case Kind::Item: {
        const int required = Field<int32_t>(quest, Offsets::OFF_QUEST_COLLECT_ITEM_COUNT, line.slot);
        return {std::min(ItemsCarried(Field<int32_t>(quest, Offsets::OFF_QUEST_COLLECT_ITEM_ID, line.slot)), required),
                required};
    }
    case Kind::Event:
    case Kind::Intermediate:
    case Kind::Reputation:
    case Kind::Log:
        return {finished ? 1 : 0, 1};
    case Kind::None:
        break;
    }
    return {0, 0};
}

int __cdecl Script_GetQuestObjectives(void *L) {
    int32_t questID = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: local objectives = C_QuestLog.GetQuestObjectives(questID)", questID);
    const uint8_t *quest = Data::Load(questID);
    if (quest == nullptr)
        return 0;

    using NumLines_t = int(__cdecl *)(int questID, void *callback, void *param);
    using LineByID_t = int(__cdecl *)(int questID, Params *params);
    using ParamsCtor_t = void(__thiscall *)(Params *params);

    const uint8_t *slot = Log::PlayerSlot(questID);
    const int count = std::max(reinterpret_cast<NumLines_t>(Offsets::FUN_QUEST_NUM_LEADERBOARDS)(questID, nullptr, nullptr), 0);
    Game::Lua::CreateTable(L, count, 0);
    for (int i = 0; i < count; ++i) {
        Params params;
        reinterpret_cast<ParamsCtor_t>(Offsets::FUN_QUEST_LEADERBOARD_PARAMS_CTOR)(&params);
        params.index = i;
        params.requireLogEntry = slot != nullptr ? 1 : 0;
        const bool ok = reinterpret_cast<LineByID_t>(Offsets::FUN_QUEST_LEADERBOARD_BY_ID)(questID, &params) != 0;
        const bool finished = ok && params.complete != 0;
        const Progress progress = ok ? ProgressOf(quest, slot, LineAt(quest, questID, i), finished) : Progress{0, 0};

        Game::Lua::CreateTable(L, 0, 5);
        Game::Lua::SetFieldString(L, "text", ok ? params.text : "");
        Game::Lua::SetFieldString(L, "type", ok ? params.type : "");
        Game::Lua::SetFieldBool(L, "finished", finished);
        Game::Lua::SetFieldNumber(L, "numFulfilled", progress.fulfilled);
        Game::Lua::SetFieldNumber(L, "numRequired", progress.required);
        Game::Lua::RawSetI(L, -2, i + 1);
    }
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetQuestObjectives", &Script_GetQuestObjectives);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::Objectives
