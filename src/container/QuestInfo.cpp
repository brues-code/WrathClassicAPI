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

// `C_Container.GetContainerItemQuestInfo(containerIndex, slotIndex)`, as 3.80.2
// has it (WowClassicGM-China.exe 3.80.2.69496, FUN_140BE9600): always a table,
//
//   { isQuestItem = bool, questID = number|nil, isActive = bool }
//
// with 3.3.5's rules (0x005D9400): a quest item is one with quest bonding,
// questID is the quest the item starts, and isActive says that quest is in the
// quest log. An empty slot, or an item whose record is uncached (the miss asks
// for it), gives false, nil, false.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "item/Data.h"
#include "item/ID.h"
#include "object/Object.h"

#include <cstdint>

namespace Container::QuestInfo {

namespace {

using HasQuest_t = int(__cdecl *)(int questID);

int __cdecl Script_GetContainerItemQuestInfo(void *L) {
    const uint8_t *item = Bag::ItemArg(
        L, "Usage: local questInfo = C_Container.GetContainerItemQuestInfo(containerIndex, slotIndex)");
    const int itemID = item != nullptr ? Item::ID::FromCGItem(item) : 0;
    const uint8_t *record = itemID > 0 ? Item::Data::Stats(static_cast<uint32_t>(itemID)) : nullptr;
    const uint32_t questID = record != nullptr ? Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_START_QUEST) : 0;

    Game::Lua::CreateTable(L, 0, 3);
    Game::Lua::SetFieldBool(L, "isQuestItem",
                            record != nullptr &&
                                Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_BONDING) == Offsets::ITEM_BONDING_QUEST);
    if (questID != 0)
        Game::Lua::SetFieldNumber(L, "questID", static_cast<double>(questID));
    Game::Lua::SetFieldBool(L, "isActive",
                            questID != 0 && reinterpret_cast<HasQuest_t>(Offsets::FUN_QUEST_LOG_HAS_QUEST)(
                                                static_cast<int>(questID)) != 0);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemQuestInfo", &Script_GetContainerItemQuestInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::QuestInfo
