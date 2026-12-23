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

// C_QuestInfoSystem, as 3.80.2 has it (WowClassicGM-China.exe 3.80.2.69496,
// registration FUN_140D8D3C0). Each takes an optional questID; without one it
// is the quest selected in the quest log.
//
// The reward spells (FUN_1419C4470, else FUN_1419C4730): the quest's record
// lists them (a miss asks for it); for a quest whose record is not loaded,
// the questgiver panel lists its quest's when questID names that quest. 3.3.5
// has one shown reward spell per quest, with a second spell cast on the
// player at hand-in (Script_GetQuestLogRewardSpell / Script_GetRewardSpell):
//   - GetQuestRewardSpells([questID]): { spellID } or {}; nil when neither
//     source has the quest.
//   - HasQuestRewardSpells([questID]): that list is not empty.
//   - GetQuestRewardSpellInfo([questID], spellID) (FUN_1419C4A50): nil unless
//     spellID is in the list, else { texture, name, isTradeskill,
//     isSpellLearned, hideSpellLearnText, isBoostSpell, genericUnlock, type }.
//     3.80.2 reads the effects off the listed spell; here, as 3.3.5's reward
//     panels do, off the spell cast at hand-in, which is the one that teaches.
//     texture is the icon's path; 3.3.5 has no fileIDs. No quest hides the
//     learn text, nothing is a boost or a follower, type is LegacyBehavior.
// The rest read data 3.3.5 does not have, and only load the record:
//   - HasQuestRewardCurrencies([questID]) (FUN_1416ECE00): no quest rewards a
//     currency.
//   - GetQuestHasShortExpirationWarning([questID]) (FUN_1419C5280) and
//     GetQuestShouldToastCompletion([questID]) (FUN_1419C4CE0): QuestInfo
//     modifiers and world-quest types 3.3.5's QuestInfo.dbc does not have.
// Enum.QuestCompleteSpellType and its Meta, as 3.80.2 registers them.

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "quest/Data.h"
#include "spell/Lookup.h"

#include <cstdint>
#include <iterator>

namespace Quest::InfoSystem {

namespace {

// The optional questID argument.
struct QuestArg {
    int32_t questID = 0;
    bool given = false;
};

QuestArg ReadQuestArg(void *L, const char *usage) {
    QuestArg a;
    a.given = Game::Lua::Type(L, 1) > 0; // neither none nor nil
    Game::Lua::Arg::Int32(L, 1, usage, a.questID, true);
    return a;
}

// The quest a call is about: questID, else the quest log's selected quest.
int QuestOf(QuestArg a) {
    return a.given ? a.questID : Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_LOG_SELECTED_QUEST);
}

struct Rewards {
    bool known = false; // a source has the quest
    int spell = 0;      // the reward spell shown, 0 for none
    int cast = 0;       // the spell cast at hand-in
};

Rewards RewardsOf(QuestArg a) {
    if (const uint8_t *quest = Data::Load(QuestOf(a)))
        return {true, Object::Read<int32_t>(quest, Offsets::OFF_QUEST_REWARD_SPELL),
                Object::Read<int32_t>(quest, Offsets::OFF_QUEST_REWARD_SPELL_CAST)};
    if (a.given && a.questID == Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_FRAME_QUEST_ID))
        return {true, Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_FRAME_REWARD_SPELL),
                Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_FRAME_REWARD_SPELL_CAST)};
    return {};
}

int __cdecl Script_GetQuestRewardSpells(void *L) {
    const Rewards r = RewardsOf(ReadQuestArg(L, "Usage: local spellIDs = C_QuestInfoSystem.GetQuestRewardSpells([questID])"));
    if (!r.known)
        return 0;
    Game::Lua::CreateTable(L, r.spell != 0 ? 1 : 0, 0);
    if (r.spell != 0) {
        Game::Lua::PushNumber(L, r.spell);
        Game::Lua::RawSetI(L, -2, 1);
    }
    return 1;
}

int __cdecl Script_HasQuestRewardSpells(void *L) {
    const Rewards r = RewardsOf(ReadQuestArg(L, "Usage: local hasRewardSpells = C_QuestInfoSystem.HasQuestRewardSpells([questID])"));
    Game::Lua::PushBool(L, r.known && r.spell != 0);
    return 1;
}

int __cdecl Script_GetQuestRewardSpellInfo(void *L) {
    static const char kUsage[] = "Usage: local info = C_QuestInfoSystem.GetQuestRewardSpellInfo([questID], spellID)";
    const QuestArg a = ReadQuestArg(L, kUsage);
    int32_t spellID = 0;
    Game::Lua::Arg::Int32(L, 2, kUsage, spellID);
    const Rewards r = RewardsOf(a);
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!r.known || r.spell == 0 || spellID != r.spell ||
        !Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), spell))
        return 0;

    bool learned = false, unlock = false;
    uint8_t cast[Offsets::SPELL_DBC_RECORD_SIZE];
    if (r.cast != 0 && Spell::Lookup::CopyRecord(static_cast<uint32_t>(r.cast), cast)) {
        for (int i = 0; i < Offsets::SPELL_EFFECT_COUNT; ++i) {
            const int effect = Object::Read<int32_t>(cast, Offsets::OFF_SPELL_EFFECT + i * sizeof(int32_t));
            if (effect == Offsets::SPELL_EFFECT_LEARN_SPELL || effect == Offsets::SPELL_EFFECT_LEARN_PET_SPELL) {
                learned = true;
                break;
            }
            if (effect == Offsets::SPELL_EFFECT_QUEST_COMPLETE) {
                unlock = true;
                break;
            }
        }
    }

    const char *texture = Spell::Lookup::IconPath(Object::Read<uint32_t>(spell, Offsets::OFF_SPELL_ICON_DBC_ID));
    const char *name = Object::Read<const char *>(spell, Offsets::OFF_SPELL_NAME);
    Game::Lua::CreateTable(L, 0, 8);
    if (texture != nullptr)
        Game::Lua::SetFieldString(L, "texture", texture);
    Game::Lua::SetFieldString(L, "name", name != nullptr ? name : "");
    Game::Lua::SetFieldBool(L, "isTradeskill",
                            (Object::Read<uint32_t>(spell, Offsets::OFF_SPELL_RECORD_ATTRIBUTES) &
                             Offsets::SPELL_ATTR0_TRADESPELL) != 0);
    Game::Lua::SetFieldBool(L, "isSpellLearned", learned);
    Game::Lua::SetFieldBool(L, "hideSpellLearnText", false);
    Game::Lua::SetFieldBool(L, "isBoostSpell", false);
    Game::Lua::SetFieldBool(L, "genericUnlock", unlock);
    Game::Lua::SetFieldNumber(L, "type", 0); // Enum.QuestCompleteSpellType.LegacyBehavior
    return 1;
}

int __cdecl Script_HasQuestRewardCurrencies(void *L) {
    const QuestArg a =
        ReadQuestArg(L, "Usage: local hasQuestRewardCurrencies = C_QuestInfoSystem.HasQuestRewardCurrencies([questID])");
    if (!a.given || a.questID != Object::ReadGlobal<int32_t>(Offsets::VAR_QUEST_FRAME_QUEST_ID))
        Data::Load(QuestOf(a));
    Game::Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_GetQuestHasShortExpirationWarning(void *L) {
    Data::Load(QuestOf(ReadQuestArg(
        L, "Usage: local hasShortExpirationWarning = C_QuestInfoSystem.GetQuestHasShortExpirationWarning([questID])")));
    Game::Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_GetQuestShouldToastCompletion(void *L) {
    Data::Load(QuestOf(ReadQuestArg(
        L, "Usage: local shouldToast = C_QuestInfoSystem.GetQuestShouldToastCompletion([questID])")));
    Game::Lua::PushBool(L, false);
    return 1;
}

constexpr Game::Lua::EnumIntegerEntry kCompleteSpellType[] = {
    {"LegacyBehavior", 0},  {"Follower", 1},         {"Tradeskill", 2},          {"Ability", 3},
    {"Aura", 4},            {"Spell", 5},            {"Unlock", 6},              {"Companion", 7},
    {"QuestlineUnlock", 8}, {"QuestlineReward", 9}, {"QuestlineUnlockPart", 10}, {"PossibleReward", 11},
};
constexpr Game::Lua::EnumIntegerEntry kCompleteSpellTypeMeta[] = {
    {"NumValues", 12}, {"MinValue", 0}, {"MaxValue", 11},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_QuestInfoSystem", "GetQuestHasShortExpirationWarning",
                                     &Script_GetQuestHasShortExpirationWarning);
    Game::Lua::RegisterTableFunction("C_QuestInfoSystem", "GetQuestRewardSpellInfo", &Script_GetQuestRewardSpellInfo);
    Game::Lua::RegisterTableFunction("C_QuestInfoSystem", "GetQuestRewardSpells", &Script_GetQuestRewardSpells);
    Game::Lua::RegisterTableFunction("C_QuestInfoSystem", "GetQuestShouldToastCompletion",
                                     &Script_GetQuestShouldToastCompletion);
    Game::Lua::RegisterTableFunction("C_QuestInfoSystem", "HasQuestRewardCurrencies", &Script_HasQuestRewardCurrencies);
    Game::Lua::RegisterTableFunction("C_QuestInfoSystem", "HasQuestRewardSpells", &Script_HasQuestRewardSpells);
    Game::Lua::RegisterIntegerEnum("Enum", "QuestCompleteSpellType", kCompleteSpellType,
                                   static_cast<int>(std::size(kCompleteSpellType)));
    Game::Lua::RegisterIntegerEnum("Enum", "QuestCompleteSpellTypeMeta", kCompleteSpellTypeMeta,
                                   static_cast<int>(std::size(kCompleteSpellTypeMeta)));
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Quest::InfoSystem
