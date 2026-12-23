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

// Quest log events, as 3.80.2 fires them (WowClassicGM-China.exe 3.80.2.69496;
// QuestLogDocumentation):
//   - QUEST_ACCEPTED(questIndex, questID): the engine's event with the
//     questID after the index. It fires once the log rebuild holds the
//     quest, so the index names the quest's row.
//   - QUEST_WATCH_LIST_CHANGED(questID, added): AddQuestWatch adding a quest
//     to the watch list, RemoveQuestWatch taking one off (FUN_1416EACF0 /
//     FUN_1416EAE40, which the Lua calls drive). The restore of the saved
//     watches at login and the drop of quests that left the log stay silent,
//     as in 3.80.2, which adds those without the event and has no Lua path
//     for them.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"
#include "object/Object.h"
#include "quest/Log.h"

#include <cstdarg>
#include <cstdint>

namespace Quest::LogEvents {

namespace {

// QUEST_ACCEPTED ---------------------------------------------------------------

// The fire reads the payload during the call; nothing nests a second one.
int g_accepted[2] = {0, 0};

void AcceptedPayload(const char **format, va_list *args) {
    const int index = *reinterpret_cast<const int *>(*args);
    g_accepted[0] = index;
    g_accepted[1] = static_cast<int>(Log::QuestIDForRow(index - 1));
    *format = "%d%d";
    *args = reinterpret_cast<va_list>(g_accepted);
}

const Event::SignalHook::AutoPayload _accepted{Offsets::EVENT_QUEST_ACCEPTED, &AcceptedPayload};

// QUEST_WATCH_LIST_CHANGED -----------------------------------------------------

constexpr const char *kWatchListChanged = "QUEST_WATCH_LIST_CHANGED";
const Event::Custom::AutoReserve _reserve{kWatchListChanged};

struct Watches {
    int count = 0;
    int questIDs[Offsets::QUEST_WATCHES_MAX] = {};

    bool Has(int questID) const {
        for (int i = 0; i < count; ++i)
            if (questIDs[i] == questID)
                return true;
        return false;
    }
};

Watches Read() {
    Watches w;
    const int count = Object::ReadGlobal<int>(Offsets::VAR_QUEST_WATCH_COUNT);
    for (int i = 0; i < count && i < Offsets::QUEST_WATCHES_MAX; ++i)
        w.questIDs[w.count++] = Object::ReadGlobal<int>(Offsets::VAR_QUEST_WATCHES + i * Offsets::QUEST_WATCH_STRIDE);
    return w;
}

// Fires for every quest the call added to (or took off) the list.
void FireChanges(const Watches &before, const Watches &after) {
    const int eventID = Event::Custom::Lookup(kWatchListChanged);
    for (int i = 0; i < after.count; ++i)
        if (!before.Has(after.questIDs[i]))
            Event::Custom::Fire(eventID, "%d%b", after.questIDs[i], 1);
    for (int i = 0; i < before.count; ++i)
        if (!after.Has(before.questIDs[i]))
            Event::Custom::Fire(eventID, "%d%b", before.questIDs[i], 0);
}

Game::Lua::CFunction AddQuestWatch_o = nullptr;
Game::Lua::CFunction RemoveQuestWatch_o = nullptr;

int __cdecl AddQuestWatch_h(void *L) {
    const Watches before = Read();
    const int results = AddQuestWatch_o(L);
    FireChanges(before, Read());
    return results;
}

int __cdecl RemoveQuestWatch_h(void *L) {
    const Watches before = Read();
    const int results = RemoveQuestWatch_o(L);
    FireChanges(before, Read());
    return results;
}

const Game::HookAutoRegister _addHook{Offsets::FUN_SCRIPT_ADD_QUEST_WATCH, reinterpret_cast<void *>(&AddQuestWatch_h),
                                      reinterpret_cast<void **>(&AddQuestWatch_o)};
const Game::HookAutoRegister _removeHook{Offsets::FUN_SCRIPT_REMOVE_QUEST_WATCH,
                                         reinterpret_cast<void *>(&RemoveQuestWatch_h),
                                         reinterpret_cast<void **>(&RemoveQuestWatch_o)};

} // namespace
} // namespace Quest::LogEvents
