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

#pragma once

// The quest log's display rows (VAR_QUEST_LOG_ENTRIES): every quest in the
// log under a header row per category, in the order GetQuestLogTitle numbers
// them.

#include "Offsets.h"

#include <cstdint>

namespace Quest::Log {

// Rows in the log, headers included: the range of the 0-based rows below.
inline int RowCount() {
    return *reinterpret_cast<const int *>(static_cast<uintptr_t>(Offsets::VAR_QUEST_LOG_COUNT));
}

// The questID in 0-based `row`: 0 for a header row or a row out of range.
inline uint32_t QuestIDForRow(int row) {
    if (row < 0 || row >= RowCount())
        return 0;
    const auto *entry = reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(Offsets::VAR_QUEST_LOG_ENTRIES)) +
                        static_cast<uintptr_t>(row) * Offsets::QUEST_LOG_ENTRY_STRIDE;
    if (*reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_QUEST_LOG_IS_HEADER) != 0)
        return 0;
    return *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_QUEST_LOG_QUEST_ID);
}

// The 1-based row holding `questID`, or 0 when the quest is not in the log:
// the engine's GetQuestIndex.
inline int IndexForQuestID(int questID) {
    using Fn = int(__cdecl *)(int questID);
    return reinterpret_cast<Fn>(Offsets::FUN_QUEST_LOG_GET_QUEST_INDEX)(questID);
}

// True when the quest is in the player's log and ready to hand in: the
// engine's own test (objectives met, or no objectives at all), false for a
// failed or expired quest.
bool IsReadyForTurnIn(uint32_t questID);

// The engine's IsQuestCompleteEx(row, requireObjectives = 1) for the quest's
// row: its objectives are met (false for one not in the log, failed, expired,
// or with nothing to do).
bool ObjectivesComplete(int questID);

// The local player's quest log slot holding the quest (PLAYER_QUEST_LOG_*:
// questID, state, the uint16 objective counts at OFF_PLAYER_QUEST_LOG_COUNTS),
// or null when the quest is not in the log.
const uint8_t *PlayerSlot(int questID);

} // namespace Quest::Log
