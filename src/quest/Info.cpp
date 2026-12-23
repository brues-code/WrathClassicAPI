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

// Reads of a quest's record by questID, any quest, in the log or not. As
// 3.80.2 has them (WowClassicGM-China.exe 3.80.2.69496), each loads the record
// through Quest::Data::Load (a miss asks for it and answers as uncached):
//   - GetQuestTagInfo(questID) (FUN_1416F9D90): tagID, tagName — the quest's
//     QuestInfo.dbc row and its name; nothing when the quest has no tag or
//     is uncached. 3.80.2 adds five world-quest values for a quest whose
//     QuestInfo type is a world quest's; QuestInfo.dbc has no type here.
//   - CanAbandonQuest(questID) (FUN_1416EBDF0): false for an uncached quest.
//     3.80.2's other refusals are a quest flagged "no abandon once begun"
//     (QuestFlagsEx 0x800) and world-quest QuestInfo types; 3.3.5 quests have
//     neither, so a cached quest can be abandoned.
// Both raise their "Usage:" line (luaL_error) for a missing or non-number
// questID.

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "quest/Data.h"

#include <cstdint>
#include <iterator>

namespace Quest::Info {

namespace {

int QuestIDArg(void *L) {
    return static_cast<int32_t>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 1)));
}

int __cdecl Script_GetQuestTagInfo(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::Error(L, "Usage: GetQuestTagInfo(questID)");
    const uint8_t *quest = Data::Load(QuestIDArg(L));
    if (quest == nullptr)
        return 0;
    const int tagID = Object::Read<int32_t>(quest, Offsets::OFF_QUEST_INFO_ID);
    const uint8_t *tag = DBC::Record(Offsets::VAR_QUESTINFO_DBC_MIN_INDEX, Offsets::VAR_QUESTINFO_DBC_MAX_INDEX,
                                     Offsets::VAR_QUESTINFO_DBC_INDEX_TABLE, tagID);
    if (tag == nullptr)
        return 0;
    const char *name = Object::Read<const char *>(tag, Offsets::OFF_QUESTINFO_NAME);
    Game::Lua::PushNumber(L, static_cast<double>(tagID));
    Game::Lua::PushString(L, name != nullptr ? name : "");
    return 2;
}

int __cdecl Script_CanAbandonQuest(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::Error(L, "Usage: CanAbandonQuest(questID)");
    Game::Lua::PushBool(L, Data::Load(QuestIDArg(L)) != nullptr);
    return 1;
}

// Enum.QuestTag and its Meta, as C_QuestLog's registration (FUN_140D8E400)
// has them. QuestInfo.dbc also has Life (21), World Event (82) and Escort
// (84), which the enum leaves out.
constexpr Game::Lua::EnumIntegerEntry kQuestTag[] = {
    {"Group", 1},       {"PvP", 41},     {"Raid", 62},     {"Dungeon", 81},   {"Legendary", 83}, {"Heroic", 85},
    {"Raid10", 88},     {"Raid25", 89},  {"Scenario", 98}, {"Account", 102},  {"Delve", 288},
};
constexpr Game::Lua::EnumIntegerEntry kQuestTagMeta[] = {
    {"NumValues", 11}, {"MinValue", 1}, {"MaxValue", 288},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetQuestTagInfo", &Script_GetQuestTagInfo);
    Game::Lua::RegisterGlobalFunction("CanAbandonQuest", &Script_CanAbandonQuest);
    Game::Lua::RegisterIntegerEnum("Enum", "QuestTag", kQuestTag, static_cast<int>(std::size(kQuestTag)));
    Game::Lua::RegisterIntegerEnum("Enum", "QuestTagMeta", kQuestTagMeta, static_cast<int>(std::size(kQuestTagMeta)));
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::Info
