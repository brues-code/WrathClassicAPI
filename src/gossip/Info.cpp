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

// `C_GossipInfo.*` — modern table-shaped wrappers around 3.3.5's
// flat gossip surface (`GetGossipText`, `GetGossipOptions`,
// `GetGossip*Quests`, `SelectGossip*`). The underlying data lives
// in two engine arrays — see `Offsets.h` for the full layout. We
// read the same fields the engine's own `Script_GetGossip*` reads,
// then shape the output as the modern API's `GossipOptionUIInfo`
// / `GossipQuestUIInfo` tables.
//
// Selectors translate the modern arg shape (`gossipOptionID` /
// `questID`) back to the engine's 0-based slot / filtered-index
// and call the engine's own helpers directly, so we share the
// engine's CMSG-send path and error semantics.
//
// There is a SECOND questgiver path this namespace also covers: an NPC
// with only quests and no gossip menu sends SMSG_QUESTGIVER_QUEST_LIST
// instead — the QUEST_GREETING event and the "Greetings / Current Quests
// / Available Quests" panel — whose data lands in storage separate from
// the gossip arrays (VAR_GREETING_* in Offsets.h). Without this, those
// NPCs return empty from C_GossipInfo. We serve whichever session is live:
//   - gossip session live (VAR_GOSSIP_NPC_GUID != 0)   -> gossip arrays
//   - greeting session live (VAR_QUESTGIVER_GUID != 0
//     and == VAR_GREETING_NPC_GUID)                    -> greeting arrays
//   - neither                                          -> empty / ""
// The GUID gates double as staleness protection: both storages persist
// after their frames close (the engine never clears them until the next
// open), so ungated reads would report the previous NPC. Options stay
// gossip-only — greetings have no options.
//
// Fields the 3.3.5 wire protocol doesn't carry get fixed values: option
// `status` is Available and `flags` 0; quest `isIgnored`, `isLegendary`,
// `isImportant` and `isMeta` are false and `questInfoID` 0. `spellID`,
// `overrideIconID` and `failureDescription` stay absent.
//
// 3.80.2 builds each option row in FUN_1419548f0. `flags` is the option
// record's GossipOptionRecFlags from the packet (bit 2 also leaves
// `gossipOptionID` nil). `selectOptionWhenOnlyOption` and `icon` both come
// from the display record of the option's NPC type, so the auto-select bit
// depends on the type alone; the NPC's force-gossip flag is the frame's
// separate `C_GossipInfo.ForceGossip()` check.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "quest/Log.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace Gossip::Info {

namespace {

uint64_t ReadU64(uintptr_t va) {
    return *reinterpret_cast<const uint64_t *>(va);
}

// A gossip session is live from SMSG_GOSSIP_MESSAGE until the close
// worker (FUN_0058A550) zeroes the GUID and fires GOSSIP_CLOSED.
bool GossipSessionActive() {
    return ReadU64(Offsets::VAR_GOSSIP_NPC_GUID) != 0;
}

// A quest-greeting session is live while the questgiver GUID is set AND
// the greeting arrays were filled for that same NPC. The second check
// matters because a gossip-menu quest click opens a questgiver panel
// without touching the greeting arrays — without it, leftovers from an
// older greeting NPC would leak through.
bool GreetingSessionActive() {
    const uint64_t giver = ReadU64(Offsets::VAR_QUESTGIVER_GUID);
    return giver != 0 && giver == ReadU64(Offsets::VAR_GREETING_NPC_GUID);
}

const uint8_t *GreetingEntry(bool active, int slot) {
    const uintptr_t base = active ? Offsets::VAR_GREETING_ACTIVE_ENTRIES
                                  : Offsets::VAR_GREETING_AVAILABLE_ENTRIES;
    return reinterpret_cast<const uint8_t *>(
        base + static_cast<uintptr_t>(slot) *
                   static_cast<uintptr_t>(Offsets::GREETING_QUESTS_STRIDE));
}

int GreetingCount(bool active) {
    const int count = *reinterpret_cast<const int *>(static_cast<uintptr_t>(
        active ? Offsets::VAR_GREETING_ACTIVE_COUNT
               : Offsets::VAR_GREETING_AVAILABLE_COUNT));
    return (count < 0) ? 0
           : (count > Offsets::GREETING_QUESTS_MAX)
               ? Offsets::GREETING_QUESTS_MAX
               : count;
}

const uint8_t *OptionEntry(int slot) {
    return reinterpret_cast<const uint8_t *>(
        static_cast<uintptr_t>(Offsets::VAR_GOSSIP_OPTIONS) +
        static_cast<uintptr_t>(slot) *
            static_cast<uintptr_t>(Offsets::GOSSIP_OPTIONS_STRIDE));
}

const uint8_t *QuestEntry(int slot) {
    return reinterpret_cast<const uint8_t *>(
        static_cast<uintptr_t>(Offsets::VAR_GOSSIP_QUESTS) +
        static_cast<uintptr_t>(slot) *
            static_cast<uintptr_t>(Offsets::GOSSIP_QUESTS_STRIDE));
}

int32_t OptionIndex(const uint8_t *entry) {
    return *reinterpret_cast<const int32_t *>(
        entry + Offsets::OFF_GOSSIP_OPTION_INDEX);
}

uint32_t QuestID(const uint8_t *entry) {
    return *reinterpret_cast<const uint32_t *>(
        entry + Offsets::OFF_GOSSIP_QUEST_ID);
}

uint32_t QuestStatus(const uint8_t *entry) {
    return *reinterpret_cast<const uint32_t *>(
        entry + Offsets::OFF_GOSSIP_QUEST_STATUS);
}

// Engine's filter: status 3 or 4 = active (in player's log); any
// other non-zero status = available (offered but not yet taken).
// Matches both engine count helpers (FUN_0058A5D0 / FUN_0058A6C0).
bool IsActiveQuest(uint32_t status) {
    return status == Offsets::GOSSIP_QUEST_STATUS_ACTIVE ||
           status == Offsets::GOSSIP_QUEST_STATUS_ACTIVE_ALT;
}

// The engine's name for an option's gossip type ("gossip", "vendor",
// "taxi", ...), as GetGossipOptions returns it; "gossip" for the
// unnamed types.
const char *TypeName(const uint8_t *entry) {
    const int32_t type = *reinterpret_cast<const int32_t *>(
        entry + Offsets::OFF_GOSSIP_OPTION_TYPE);
    if (type < 0 || type >= Offsets::GOSSIP_TYPE_NAMES_COUNT)
        return "gossip";
    const char *name = reinterpret_cast<const char *const *>(
        static_cast<uintptr_t>(Offsets::VAR_GOSSIP_TYPE_NAMES))[type];
    return (name != nullptr) ? name : "gossip";
}

// The gossip NPC's creature flag that keeps the gossip window open even for
// a single non-gossip option. The engine's ForceGossip (FUN_0058AB50) does
// the same: the unit at the gossip GUID, false when it is not in the world.
bool GossipNpcForcesGossip() {
    void *npc = Guid::ResolveObject(Guid::Split(ReadU64(Offsets::VAR_GOSSIP_NPC_GUID)),
                                    Offsets::OBJ_FLAGS_UNIT);
    if (npc == nullptr)
        return false;
    using IsForceGossip_t = bool(__thiscall *)(void *unit);
    return reinterpret_cast<IsForceGossip_t>(
        static_cast<uintptr_t>(Offsets::FUN_UNIT_IS_FORCE_GOSSIP))(npc);
}

bool IsTrivialLevel(int32_t questLevel) {
    using IsLowLevel_t = int(__cdecl *)(int32_t level);
    return reinterpret_cast<IsLowLevel_t>(
        static_cast<uintptr_t>(Offsets::FUN_QUEST_IS_LOW_LEVEL))(questLevel) != 0;
}

// Enum.QuestFrequency: Default 0, Daily 1, Weekly 2.
constexpr uint32_t QUEST_FLAG_WEEKLY = 0x8000;
int Frequency(uint32_t questFlags) {
    if (questFlags & Offsets::QUEST_FLAG_DAILY)
        return 1;
    if (questFlags & QUEST_FLAG_WEEKLY)
        return 2;
    return 0;
}

// One GossipQuestUIInfo row, into the table on top of the stack. Active
// rows also carry `isComplete`, from the quest log as the engine's own
// GetGossipActiveQuests computes it.
void SetQuestFields(void *L, uint32_t questID, const char *title,
                    int32_t questLevel, uint32_t questFlags, bool repeatable,
                    bool active) {
    Game::Lua::SetFieldString(L, "title", title);
    Game::Lua::SetFieldNumber(L, "questLevel", static_cast<double>(questLevel));
    Game::Lua::SetFieldBool(L, "isTrivial", IsTrivialLevel(questLevel));
    Game::Lua::SetFieldNumber(L, "frequency", static_cast<double>(Frequency(questFlags)));
    Game::Lua::SetFieldBool(L, "repeatable", repeatable);
    if (active)
        Game::Lua::SetFieldBool(L, "isComplete", Quest::Log::IsReadyForTurnIn(questID));
    Game::Lua::SetFieldBool(L, "isLegendary", false);
    Game::Lua::SetFieldBool(L, "isIgnored", false);
    Game::Lua::SetFieldNumber(L, "questID", static_cast<double>(questID));
    Game::Lua::SetFieldBool(L, "isImportant", false);
    Game::Lua::SetFieldBool(L, "isMeta", false);
    Game::Lua::SetFieldNumber(L, "questInfoID", 0);
}

// The greeting string of whichever questgiver session is live: the gossip
// buffer for a gossip session, the quest-greeting buffer for a greeting
// session, "" when neither is open. Both persist after close, so the gates
// keep stale text from the previous NPC out.
int __cdecl Script_GetText(void *L) {
    uintptr_t buf = 0;
    if (GossipSessionActive())
        buf = Offsets::VAR_GOSSIP_GREETING_TEXT;
    else if (GreetingSessionActive())
        buf = Offsets::VAR_QUEST_GREETING_TEXT;
    Game::Lua::PushString(
        L, (buf != 0) ? reinterpret_cast<const char *>(buf) : "");
    return 1;
}

// Modern shape per option:
//   gossipOptionID  — engine's `optionIndex` (the same value the
//                     server expects for `SelectGossipOption`).
//   name            — option text.
//   icon            — the gossip-type icon texture path the stock
//                     GossipFrame builds, for example
//                     "Interface\GossipFrame\vendorGossipIcon";
//                     usable with SetTexture.
//   status          — 0 (Available).
//   flags           — 0.
//   selectOptionWhenOnlyOption — a non-"gossip" type: the per-option half
//                     of the stock GossipFrame's auto-select rule. The
//                     NPC half is ForceGossip.
//   orderIndex      — 1-based display position; equals the slot + 1
//                     that GOSSIP_CONFIRM / GOSSIP_ENTER_CODE pass, and
//                     what `SelectOptionByIndex` accepts.
//   moneyCost       — copper the option charges.
int __cdecl Script_GetOptions(void *L) {
    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);
    if (!GossipSessionActive())
        return 1; // greeting sessions have no options; stale data stays hidden

    int outIdx = 0;
    for (int slot = 0; slot < Offsets::GOSSIP_OPTIONS_MAX; ++slot) {
        const uint8_t *entry = OptionEntry(slot);
        if (OptionIndex(entry) < 0)
            continue;
        ++outIdx;

        Game::Lua::PushNumber(L, static_cast<double>(outIdx));
        Game::Lua::NewTable(L);

        Game::Lua::SetFieldNumber(L, "gossipOptionID",
            static_cast<double>(OptionIndex(entry)));
        const char *name = *reinterpret_cast<const char *const *>(
            entry + Offsets::OFF_GOSSIP_OPTION_NAME);
        Game::Lua::SetFieldString(L, "name", (name != nullptr) ? name : "");
        const char *typeName = TypeName(entry);
        char icon[64];
        std::snprintf(icon, sizeof(icon), "Interface\\GossipFrame\\%sGossipIcon", typeName);
        Game::Lua::SetFieldString(L, "icon", icon);
        Game::Lua::SetFieldNumber(L, "status", 0);
        Game::Lua::SetFieldNumber(L, "flags", 0);
        Game::Lua::SetFieldBool(L, "selectOptionWhenOnlyOption",
            std::strcmp(typeName, "gossip") != 0);
        Game::Lua::SetFieldNumber(L, "orderIndex",
            static_cast<double>(outIdx));
        Game::Lua::SetFieldNumber(L, "moneyCost",
            static_cast<double>(*reinterpret_cast<const uint32_t *>(
                entry + Offsets::OFF_GOSSIP_OPTION_BOX_MONEY)));

        Game::Lua::RawSet(L, -3);
    }
    return 1;
}

// Greeting-session variant: walks the pre-split greeting array for the
// wanted side. Same table shape as the gossip rows so consumers can't
// tell the sources apart.
int PushGreetingQuestList(void *L, bool wantActive) {
    const int count = GreetingCount(wantActive);
    for (int slot = 0; slot < count; ++slot) {
        const uint8_t *entry = GreetingEntry(wantActive, slot);

        Game::Lua::PushNumber(L, static_cast<double>(slot + 1));
        Game::Lua::NewTable(L);
        SetQuestFields(L,
            *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_GREETING_QUEST_ID),
            reinterpret_cast<const char *>(entry + Offsets::OFF_GREETING_QUEST_TITLE),
            *reinterpret_cast<const int32_t *>(entry + Offsets::OFF_GREETING_QUEST_LEVEL),
            *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_GREETING_QUEST_FLAGS),
            *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_GREETING_QUEST_REPEATABLE) != 0,
            wantActive);
        Game::Lua::RawSet(L, -3);
    }
    return 1;
}

// Shared body for `GetAvailableQuests` / `GetActiveQuests`. Walks
// the unified backing array; `wantActive` inverts the status filter.
int PushQuestList(void *L, bool wantActive) {
    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L);

    if (!GossipSessionActive()) {
        if (GreetingSessionActive())
            return PushGreetingQuestList(L, wantActive);
        return 1; // no questgiver session — empty table, never stale data
    }

    int outIdx = 0;
    for (int slot = 0; slot < Offsets::GOSSIP_QUESTS_MAX; ++slot) {
        const uint8_t *entry = QuestEntry(slot);
        const uint32_t questID = QuestID(entry);
        if (questID == 0)
            break;
        if (IsActiveQuest(QuestStatus(entry)) != wantActive)
            continue;
        ++outIdx;

        Game::Lua::PushNumber(L, static_cast<double>(outIdx));
        Game::Lua::NewTable(L);
        SetQuestFields(L, questID,
            reinterpret_cast<const char *>(entry + Offsets::OFF_GOSSIP_QUEST_TITLE),
            *reinterpret_cast<const int32_t *>(entry + Offsets::OFF_GOSSIP_QUEST_LEVEL),
            *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_GOSSIP_QUEST_FLAGS),
            *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_GOSSIP_QUEST_REPEATABLE) != 0,
            wantActive);
        Game::Lua::RawSet(L, -3);
    }
    return 1;
}

int __cdecl Script_GetAvailableQuests(void *L) {
    return PushQuestList(L, /*wantActive=*/false);
}

int __cdecl Script_GetActiveQuests(void *L) {
    return PushQuestList(L, /*wantActive=*/true);
}

int CountOptions() {
    if (!GossipSessionActive())
        return 0;
    int count = 0;
    for (int slot = 0; slot < Offsets::GOSSIP_OPTIONS_MAX; ++slot) {
        if (OptionIndex(OptionEntry(slot)) >= 0)
            ++count;
    }
    return count;
}

int CountQuests(bool wantActive) {
    if (!GossipSessionActive())
        return GreetingSessionActive() ? GreetingCount(wantActive) : 0;
    int count = 0;
    for (int slot = 0; slot < Offsets::GOSSIP_QUESTS_MAX; ++slot) {
        const uint8_t *entry = QuestEntry(slot);
        if (QuestID(entry) == 0)
            break;
        if (IsActiveQuest(QuestStatus(entry)) == wantActive)
            ++count;
    }
    return count;
}

int __cdecl Script_GetNumOptions(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(CountOptions()));
    return 1;
}

int __cdecl Script_GetNumAvailableQuests(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(CountQuests(false)));
    return 1;
}

int __cdecl Script_GetNumActiveQuests(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(CountQuests(true)));
    return 1;
}

// Engine helpers — see Offsets.h for the signature derivations.
using SelectOption_t = void(__cdecl *)(int slot0Based, const char *code,
                                        int confirmed);
using SelectQuest_t = void(__cdecl *)(int filteredIdx0Based);

void EngineSelectOption(int slot0Based, const char *code, bool confirmed) {
    auto fn = reinterpret_cast<SelectOption_t>(
        static_cast<uintptr_t>(Offsets::FUN_GOSSIP_SELECT_OPTION));
    fn(slot0Based, code, confirmed ? 1 : 0);
}

void EngineSelectAvailableQuest(int idx0Based) {
    auto fn = reinterpret_cast<SelectQuest_t>(
        static_cast<uintptr_t>(Offsets::FUN_GOSSIP_SELECT_AVAILABLE_QUEST));
    fn(idx0Based);
}

void EngineSelectActiveQuest(int idx0Based) {
    auto fn = reinterpret_cast<SelectQuest_t>(
        static_cast<uintptr_t>(Offsets::FUN_GOSSIP_SELECT_ACTIVE_QUEST));
    fn(idx0Based);
}

// Greeting-session selectors — the workers Script_Select{Available,Active}Quest
// call. Index straight into the corresponding greeting array (they validate
// the questgiver GUID internally before sending the CMSG).
void EngineSelectGreetingQuest(bool wantActive, int idx0Based) {
    auto fn = reinterpret_cast<SelectQuest_t>(static_cast<uintptr_t>(
        wantActive ? Offsets::FUN_GREETING_SELECT_ACTIVE_QUEST
                   : Offsets::FUN_GREETING_SELECT_AVAILABLE_QUEST));
    fn(idx0Based);
}

// The shared `(option [, text, confirmed])` arguments: arg 1 a number,
// arg 2 nil or a string (the typed code), arg 3 any value read for its
// truth (the confirm-popup answer). Raises `usage` on a bad arg 1 or 2.
struct SelectArgs {
    int option;
    const char *code;
    bool confirmed;
};

SelectArgs ParseSelectArgs(void *L, const char *usage) {
    if (!Game::Lua::IsNumber(L, 1))
        Game::Lua::ArgError(L, 1, usage);
    const int textType = Game::Lua::Type(L, 2);
    if (textType != Game::Lua::TYPE_NONE && textType != Game::Lua::TYPE_NIL &&
        !Game::Lua::IsString(L, 2))
        Game::Lua::ArgError(L, 2, usage);
    SelectArgs args;
    args.option = static_cast<int>(Game::Lua::ToNumber(L, 1));
    args.code = Game::Lua::IsString(L, 2) ? Game::Lua::ToString(L, 2) : nullptr;
    args.confirmed = Game::Lua::ToBoolean(L, 3) != 0;
    return args;
}

// `C_GossipInfo.SelectOption(gossipOptionID [, text, confirmed])`.
// Walks the options array to find the matching `gossipOptionID`, then
// calls the engine selector with the 0-based slot. `text` is the code a
// coded option asks for; `confirmed` answers an option's confirm popup.
// Without them the engine fires GOSSIP_ENTER_CODE / GOSSIP_CONFIRM
// instead of selecting.
int __cdecl Script_SelectOption(void *L) {
    const SelectArgs args = ParseSelectArgs(L,
        "Usage: C_GossipInfo.SelectOption(optionID [, text, confirmed])");
    if (!GossipSessionActive())
        return 0; // stale option slots must not send a CMSG

    for (int slot = 0; slot < Offsets::GOSSIP_OPTIONS_MAX; ++slot) {
        const uint8_t *entry = OptionEntry(slot);
        const int32_t idx = OptionIndex(entry);
        if (idx < 0)
            continue;
        if (idx == args.option) {
            EngineSelectOption(slot, args.code, args.confirmed);
            return 0;
        }
    }
    return 0;
}

// `C_GossipInfo.SelectOptionByIndex(orderIndex [, text, confirmed])`.
// `orderIndex` is the 1-based display position emitted by `GetOptions()`
// (and arg 1 of GOSSIP_CONFIRM / GOSSIP_ENTER_CODE). The engine helper
// takes the 0-based array slot — empty slots are SKIPPED in the
// orderIndex sequence, so walk to the Nth populated slot.
int __cdecl Script_SelectOptionByIndex(void *L) {
    const SelectArgs args = ParseSelectArgs(L,
        "Usage: C_GossipInfo.SelectOptionByIndex(optionID [, text, confirmed])");
    const int target = args.option;
    if (target < 1 || !GossipSessionActive())
        return 0;

    int seen = 0;
    for (int slot = 0; slot < Offsets::GOSSIP_OPTIONS_MAX; ++slot) {
        if (OptionIndex(OptionEntry(slot)) < 0)
            continue;
        ++seen;
        if (seen == target) {
            EngineSelectOption(slot, args.code, args.confirmed);
            return 0;
        }
    }
    return 0;
}

// Walks `GOSSIP_QUESTS`, counting rows whose status matches
// `wantActive`. On a `questID` match, calls the right engine
// helper with the 0-based position into THAT FILTERED list —
// which is the index shape the helper's own internal walk
// expects (FUN_0058B070 / FUN_0058B120 both iterate the array
// applying the same status filter and stop at the Nth match).
int SelectQuestByID(void *L, bool wantActive, const char *errUsage) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1, errUsage);
    const uint32_t target = static_cast<uint32_t>(Game::Lua::ToNumber(L, 1));

    if (!GossipSessionActive()) {
        if (!GreetingSessionActive())
            return 0;
        const int count = GreetingCount(wantActive);
        for (int slot = 0; slot < count; ++slot) {
            const uint32_t questID = *reinterpret_cast<const uint32_t *>(
                GreetingEntry(wantActive, slot) + Offsets::OFF_GREETING_QUEST_ID);
            if (questID == target) {
                EngineSelectGreetingQuest(wantActive, slot);
                return 0;
            }
        }
        return 0;
    }

    int idx = 0;
    for (int slot = 0; slot < Offsets::GOSSIP_QUESTS_MAX; ++slot) {
        const uint8_t *entry = QuestEntry(slot);
        const uint32_t questID = QuestID(entry);
        if (questID == 0)
            break;
        if (IsActiveQuest(QuestStatus(entry)) != wantActive)
            continue;
        if (questID == target) {
            if (wantActive)
                EngineSelectActiveQuest(idx);
            else
                EngineSelectAvailableQuest(idx);
            return 0;
        }
        ++idx;
    }
    return 0;
}

int __cdecl Script_SelectAvailableQuest(void *L) {
    return SelectQuestByID(L, /*wantActive=*/false,
        "Usage: C_GossipInfo.SelectAvailableQuest(optionID)");
}

int __cdecl Script_SelectActiveQuest(void *L) {
    return SelectQuestByID(L, /*wantActive=*/true,
        "Usage: C_GossipInfo.SelectActiveQuest(optionID)");
}

int __cdecl Script_ForceGossip(void *L) {
    Game::Lua::PushBool(L, GossipNpcForcesGossip());
    return 1;
}

// Delegate to the engine's `Script_CloseGossip` Lua C function
// directly — its body is just `local buf[2] = {0,0};
// FUN_0058A550(&buf); return 0`, so reusing it shares the engine's
// CMSG-send path verbatim.
using EngineScriptFn_t = int(__cdecl *)(void *L);
int __cdecl Script_CloseGossip(void *L) {
    auto fn = reinterpret_cast<EngineScriptFn_t>(
        static_cast<uintptr_t>(Offsets::FUN_SCRIPT_CLOSE_GOSSIP));
    return fn(L);
}

const Game::Lua::EnumIntegerEntry kGossipOptionStatus[] = {
    {"Available", 0}, {"Unavailable", 1}, {"Locked", 2}, {"AlreadyComplete", 3},
};

const Game::Lua::EnumIntegerEntry kGossipOptionRecFlags[] = {
    {"QuestLabelPrepend", 1}, {"HideOptionIDFromClient", 2}, {"PlayMovieLabelPrepend", 4},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterIntegerEnum("Enum", "GossipOptionStatus", kGossipOptionStatus,
        static_cast<int>(sizeof(kGossipOptionStatus) / sizeof(kGossipOptionStatus[0])));
    Game::Lua::RegisterIntegerEnum("Enum", "GossipOptionRecFlags", kGossipOptionRecFlags,
        static_cast<int>(sizeof(kGossipOptionRecFlags) / sizeof(kGossipOptionRecFlags[0])));
    Game::Lua::RegisterTableFunction("C_GossipInfo", "ForceGossip", &Script_ForceGossip);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetText", &Script_GetText);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetOptions",
                                     &Script_GetOptions);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetAvailableQuests",
                                     &Script_GetAvailableQuests);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetActiveQuests",
                                     &Script_GetActiveQuests);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetNumOptions",
                                     &Script_GetNumOptions);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetNumAvailableQuests",
                                     &Script_GetNumAvailableQuests);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "GetNumActiveQuests",
                                     &Script_GetNumActiveQuests);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "SelectOption",
                                     &Script_SelectOption);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "SelectOptionByIndex",
                                     &Script_SelectOptionByIndex);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "SelectAvailableQuest",
                                     &Script_SelectAvailableQuest);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "SelectActiveQuest",
                                     &Script_SelectActiveQuest);
    Game::Lua::RegisterTableFunction("C_GossipInfo", "CloseGossip",
                                     &Script_CloseGossip);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Gossip::Info
