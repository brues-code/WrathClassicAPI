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

// GetQuestLogRewardXP([questID]), as modern WoW has it: the XP reward of any
// quest, the selected one without a questID. 3.3.5 and 3.80.2 (FUN_1416FFD60)
// take no argument and read only the selected quest.
//
// A hook on the engine's Script_GetQuestLogRewardXP: a call whose first
// argument is not a number runs the engine's own function untouched. With a
// number, the same calculation (see FUN_SCRIPT_GET_QUEST_LOG_REWARD_XP) runs
// for that quest through the engine's helpers, its record loaded with
// Quest::Data::Load (a miss asks for it, QUEST_LOG_UPDATE on arrival, and
// reads as 0).

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "quest/Data.h"
#include "unit/Player.h"
#include "unit/Position.h"

#include <cmath>
#include <cstdint>

namespace Quest::RewardXP {

namespace {

Game::Lua::CFunction g_original = nullptr;

int Level(const void *unit) {
    return Object::Read<int32_t>(Object::Read<const uint8_t *>(unit, Offsets::OFF_UNIT_DESCRIPTOR),
                                 Offsets::OFF_UNIT_FIELD_LEVEL);
}

int GreenRange(const void *unit) {
    using Fn = int(__fastcall *)(const void *unitFields);
    return reinterpret_cast<Fn>(Offsets::FUN_UNIT_QUEST_GREEN_RANGE)(static_cast<const uint8_t *>(unit) +
                                                                     Offsets::OFF_UNIT_DESCRIPTOR);
}

// A party member whose Recruit-a-Friend link triples the reward.
bool RafPartner(void *player, uint64_t guid, const uint8_t *quest) {
    void *member = Object::ByGuid(guid, Offsets::OBJ_FLAGS_PLAYER);
    if (member == nullptr)
        return false;
    using IsRafPlayer_t = bool(__stdcall *)(uint64_t guid);
    if (!reinterpret_cast<IsRafPlayer_t>(Offsets::FUN_PLAYER_IS_RAF_PLAYER)(guid))
        return false;
    float position[3];
    if (!Unit::Position::Read(member, position))
        return false;
    using DistanceSquared_t = float(__thiscall *)(void *object, const float *position);
    const float distanceSquared =
        reinterpret_cast<DistanceSquared_t>(Offsets::FUN_OBJECT_DISTANCE_SQUARED_TO_POS)(player, position);
    if (!(distanceSquared < Object::ReadGlobal<float>(Offsets::VAR_QUEST_RAF_RANGE_SQ)))
        return false;
    const int questLevel = Object::Read<int32_t>(quest, Offsets::OFF_QUEST_LEVEL);
    if (questLevel == -1)
        return true;
    const int playerLevel = Level(player);
    const int memberLevel = Level(member);
    const int minLevel = Object::Read<int32_t>(quest, Offsets::OFF_QUEST_MIN_LEVEL);
    return playerLevel <= questLevel + GreenRange(player) && memberLevel <= questLevel + GreenRange(member) &&
           playerLevel >= minLevel && memberLevel >= minLevel;
}

int Calculate(int questID) {
    void *player = Unit::LocalPlayer();
    const uint8_t *quest = Data::Load(questID);
    if (player == nullptr || quest == nullptr)
        return 0;
    const int level = Level(player);
    const int maxLevel = Object::Read<int32_t>(Object::Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO),
                                               Offsets::OFF_PLAYER_FIELD_MAX_LEVEL);
    if (level >= maxLevel)
        return 0;

    using CalculateExperience_t = int(__cdecl *)(int questID, int level);
    int xp = reinterpret_cast<CalculateExperience_t>(Offsets::FUN_QUEST_CALCULATE_EXPERIENCE)(questID, level);
    const auto *party = reinterpret_cast<const uint64_t *>(static_cast<uintptr_t>(Offsets::VAR_PARTY_MEMBER_GUIDS));
    for (int i = 0; i < Offsets::PARTY_MEMBER_SLOTS; ++i)
        if (level < Offsets::QUEST_RAF_MAX_LEVEL && RafPartner(player, party[i], quest))
            xp *= 3;

    using Multiplier_t = float(__thiscall *)(void *player);
    const float multiplier = reinterpret_cast<Multiplier_t>(Offsets::FUN_PLAYER_QUEST_XP_MULTIPLIER)(player);
    // The engine stores the product as a float, then rounds it to the nearest
    // integer.
    return static_cast<int>(std::lrint(static_cast<float>(static_cast<double>(multiplier) * xp)));
}

int __cdecl Script_GetQuestLogRewardXP_h(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return g_original(L);
    const int questID = static_cast<int32_t>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 1)));
    Game::Lua::PushNumber(L, static_cast<double>(Calculate(questID)));
    return 1;
}

const Game::HookAutoRegister _hook{Offsets::FUN_SCRIPT_GET_QUEST_LOG_REWARD_XP,
                                   reinterpret_cast<void *>(&Script_GetQuestLogRewardXP_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Quest::RewardXP
