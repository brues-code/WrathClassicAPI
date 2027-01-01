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

// The 3.80.2 client's player interaction manager: which NPC window is open,
// `PLAYER_INTERACTION_MANAGER_FRAME_SHOW(type)` / `_HIDE(type)`,
// `Enum.PlayerInteractionType`, and
// `C_PlayerInteractionManager.IsInteractingWithNpcOfType`. The 3.80.2 side is
// in ClassicAPI's docs/notes/player-interaction-3802.md.
//
// 3.80.2's manager (FUN_140233A30) holds the GUID and the type of the open
// interaction. Start (FUN_14173E3A0) opens one and fires SHOW after the
// window's own open event; Clear (FUN_14173E640) fires HIDE(type) after its
// close event and empties the manager. Start's rules, in order:
//   - The same GUID does nothing unless the open type is Gossip,
//     AdventureMap or PlayerChoice (a new gossip page fires SHOW again, a
//     merchant or stable re-list fires nothing). A BattleMaster list with no
//     NPC is "bare" and always proceeds.
//   - An empty GUID (not bare) only clears.
//   - An open interaction is cleared first, unless its type is Gossip,
//     AdventureMap or GarrMission: gossip to merchant fires no HIDE(Gossip).
//   - Then the new one is stored and SHOW fires.
// Item text and quest pages use a second start (FUN_14173E270): clear, then
// store, with no SHOW. So every quest page change fires HIDE(QuestGiver).
// Clear with the NPC still the world interaction object fires a second
// HIDE(0) in 3.80.2; that echo is left out here.
//
// 3.3.5 has no manager but one interaction target (VAR_INTERACT_TARGET_GUID),
// which is 3.80.2's world interaction object. Every window's opener calls
// SetInteractTarget and then fires its open event, so:
//   - Start runs at each open event: its clearing part before the event's
//     handlers, SHOW after them. The GUID is the interaction target
//     (m_battlemaster for BATTLEFIELDS_SHOW, which also fires without an NPC).
//   - Clear runs when CGGameUI::CloseInteraction ends the target the manager
//     holds: a window closed from Lua or by the server, the walk-away check, a
//     dying NPC, leaving the world. HIDE follows the window's close event. The
//     quest frame fires QUEST_FINISHED only after it has ended the target, so
//     its Clear waits for that event, as 3.80.2's quest close (0x14144CB90)
//     fires it before HIDE.
//   - A close that SetInteractTarget makes for a new target belongs to the
//     new interaction, so it is left to Start at the new open event: the old
//     window's close event, then HIDE(old) if Start clears, the new open
//     event, SHOW(new), in 3.80.2's order.
//   - If no open event follows (a trade request that is never opened), the
//     frame tick clears a manager whose GUID is no longer the target.
// 3.80.2's +0x0D gate on Start's clear is 1 from construction and set again by
// each Clear, so it is always open here.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "tick/FrameTick.h"

#include <cstdarg>
#include <cstdint>
#include <iterator>

namespace Interaction::Manager {

namespace {

constexpr const char *kShow = "PLAYER_INTERACTION_MANAGER_FRAME_SHOW";
constexpr const char *kHide = "PLAYER_INTERACTION_MANAGER_FRAME_HIDE";
const Event::Custom::AutoReserve _show{kShow};
const Event::Custom::AutoReserve _hide{kHide};

// Enum.PlayerInteractionType, the values this file names.
enum Type : int {
    TradePartner = 1,
    Item = 2,
    Gossip = 3,
    QuestGiver = 4,
    Merchant = 5,
    TaxiNode = 6,
    Trainer = 7,
    Banker = 8,
    GuildBanker = 10,
    Registrar = 11,
    GuildTabardVendor = 14,
    MailInfo = 17,
    Auctioneer = 21,
    StableMaster = 22,
    BattleMaster = 23,
    AdventureMap = 28,
    GarrMission = 32,
    PlayerChoice = 37,
};
constexpr uint32_t kMaxType = 79;

uint64_t g_guid = 0; // the open interaction's NPC or object; 0 for none
int g_type = 0;      // its type; 0 once cleared

// The GUID a SetInteractTarget call is starting; 0 outside one.
uint64_t g_starting = 0;

// The quest frame's interaction has ended; Clear at its QUEST_FINISHED.
bool g_clearAtQuestFinished = false;

// The SHOW each open event's handlers wait for (-1 none), one per nested
// open event.
constexpr int kDepth = 8;
int g_pendingShow[kDepth];
int g_depth = 0;

uint64_t InteractTarget() { return Object::ReadGlobal<uint64_t>(Offsets::VAR_INTERACT_TARGET_GUID); }

// FUN_14173E640 with no type: HIDE, then empty the manager.
void Clear() {
    g_clearAtQuestFinished = false;
    if (g_guid == 0)
        return;
    Event::Custom::Fire(Event::Custom::Lookup(kHide), "%d", g_type);
    g_guid = 0;
    g_type = 0;
}

// FUN_14173E3A0 up to its SHOW: whether SHOW fires.
bool Start(uint64_t guid, int type) {
    const bool same = guid == g_guid;
    const bool repeat = g_type == Gossip || g_type == AdventureMap || g_type == PlayerChoice;
    const bool bare = type == BattleMaster && guid == 0;
    if (same && !repeat && !bare)
        return false;
    if (guid == 0 && !bare) {
        Clear();
        return false;
    }
    if (g_guid != 0 && g_type != Gossip && g_type != AdventureMap && g_type != GarrMission)
        Clear();
    g_guid = guid;
    g_type = type;
    return true;
}

// FUN_14173E270: the item text and quest page start, with no SHOW.
void StartWithoutShow(uint64_t guid, int type) {
    Clear();
    g_guid = guid;
    g_type = type;
}

void BeforeOpen(int type) {
    const uint64_t guid = type == BattleMaster ? Object::ReadGlobal<uint64_t>(Offsets::VAR_BATTLEMASTER_GUID)
                                               : InteractTarget();
    bool show = false;
    if (type == Item || type == QuestGiver)
        StartWithoutShow(guid, type);
    else
        show = Start(guid, type);
    if (g_depth < kDepth)
        g_pendingShow[g_depth] = show ? type : -1;
    ++g_depth;
}

void AfterOpen() {
    if (g_depth == 0)
        return;
    --g_depth;
    if (g_depth < kDepth && g_pendingShow[g_depth] >= 0)
        Event::Custom::Fire(Event::Custom::Lookup(kShow), "%d", g_pendingShow[g_depth]);
}

// One window open event and the interaction type it starts.
template <int EventID, int InteractionType> struct Opener {
    static void Before() { BeforeOpen(InteractionType); }
    static void After(const char *, va_list) { AfterOpen(); }
    Event::SignalHook::AutoObserve before{EventID, &Before};
    Event::SignalHook::AutoObserveAfter after{EventID, &After};
};

const Opener<Offsets::EVENT_TRADE_SHOW, TradePartner> _trade;
const Opener<Offsets::EVENT_ITEM_TEXT_BEGIN, Item> _itemText;
const Opener<Offsets::EVENT_GOSSIP_SHOW, Gossip> _gossip;
const Opener<Offsets::EVENT_QUEST_GREETING, QuestGiver> _questGreeting;
const Opener<Offsets::EVENT_QUEST_DETAIL, QuestGiver> _questDetail;
const Opener<Offsets::EVENT_QUEST_PROGRESS, QuestGiver> _questProgress;
const Opener<Offsets::EVENT_QUEST_COMPLETE, QuestGiver> _questComplete;
const Opener<Offsets::EVENT_MERCHANT_SHOW, Merchant> _merchant;
const Opener<Offsets::EVENT_TAXIMAP_OPENED, TaxiNode> _taxi;
const Opener<Offsets::EVENT_TRAINER_SHOW, Trainer> _trainer;
const Opener<Offsets::EVENT_BANKFRAME_OPENED, Banker> _bank;
const Opener<Offsets::EVENT_GUILDBANKFRAME_OPENED, GuildBanker> _guildBank;
const Opener<Offsets::EVENT_GUILD_REGISTRAR_SHOW, Registrar> _guildRegistrar;
// The arena charter window, which 3.80.2 opens as a Registrar.
const Opener<Offsets::EVENT_PETITION_VENDOR_SHOW, Registrar> _arenaRegistrar;
const Opener<Offsets::EVENT_OPEN_TABARD_FRAME, GuildTabardVendor> _tabard;
const Opener<Offsets::EVENT_MAIL_SHOW, MailInfo> _mail;
const Opener<Offsets::EVENT_AUCTION_HOUSE_SHOW, Auctioneer> _auction;
const Opener<Offsets::EVENT_PET_STABLE_SHOW, StableMaster> _stable;
const Opener<Offsets::EVENT_BATTLEFIELDS_SHOW, BattleMaster> _battlefields;

using SetInteractTarget_t = void(__cdecl *)(const uint64_t *guid);
SetInteractTarget_t g_setOriginal = nullptr;

void __cdecl SetInteractTarget_h(const uint64_t *guid) {
    const uint64_t outer = g_starting;
    g_starting = *guid;
    g_setOriginal(guid);
    g_starting = outer;
}

using CloseInteraction_t = void(__cdecl *)();
CloseInteraction_t g_closeOriginal = nullptr;

void __cdecl CloseInteraction_h() {
    const uint64_t target = InteractTarget();
    g_closeOriginal();
    if (g_starting != 0 || target == 0 || target != g_guid)
        return;
    if (g_type == QuestGiver)
        g_clearAtQuestFinished = true;
    else
        Clear();
}

void AfterQuestFinished(const char *, va_list) {
    if (g_clearAtQuestFinished)
        Clear();
}

const Event::SignalHook::AutoObserveAfter _questFinished{Offsets::EVENT_QUEST_FINISHED, &AfterQuestFinished};

const Game::HookAutoRegister _setHook{Offsets::FUN_GAMEUI_SET_INTERACT_TARGET,
                                      reinterpret_cast<void *>(&SetInteractTarget_h),
                                      reinterpret_cast<void **>(&g_setOriginal)};
const Game::HookAutoRegister _closeHook{Offsets::FUN_GAMEUI_CLOSE_INTERACTION,
                                        reinterpret_cast<void *>(&CloseInteraction_h),
                                        reinterpret_cast<void **>(&g_closeOriginal)};

void OnFrame() {
    if (g_guid != 0 && g_guid != InteractTarget())
        Clear();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

int __cdecl Script_IsInteractingWithNpcOfType(void *L) {
    uint32_t type = 0;
    Game::Lua::Arg::Enum32(L, 1, "Usage: local interacting = C_PlayerInteractionManager.IsInteractingWithNpcOfType(type)",
                           kMaxType, type);
    Game::Lua::PushBool(L, g_type == static_cast<int>(type));
    return 1;
}

// Enum.PlayerInteractionType and its Meta, as FUN_140D730A0 registers them.
constexpr Game::Lua::EnumIntegerEntry kPlayerInteractionType[] = {
    {"None", 0},
    {"TradePartner", 1},
    {"Item", 2},
    {"Gossip", 3},
    {"QuestGiver", 4},
    {"Merchant", 5},
    {"TaxiNode", 6},
    {"Trainer", 7},
    {"Banker", 8},
    {"AlliedRaceDetailsGiver", 9},
    {"GuildBanker", 10},
    {"Registrar", 11},
    {"Vendor", 12},
    {"PetitionVendor", 13},
    {"GuildTabardVendor", 14},
    {"TalentMaster", 15},
    {"SpecializationMaster", 16},
    {"MailInfo", 17},
    {"SpiritHealer", 18},
    {"AreaSpiritHealer", 19},
    {"Binder", 20},
    {"Auctioneer", 21},
    {"StableMaster", 22},
    {"BattleMaster", 23},
    {"Transmogrifier", 24},
    {"LFGDungeon", 25},
    {"VoidStorageBanker", 26},
    {"BlackMarketAuctioneer", 27},
    {"AdventureMap", 28},
    {"WorldMap", 29},
    {"GarrArchitect", 30},
    {"GarrTradeskill", 31},
    {"GarrMission", 32},
    {"ShipmentCrafter", 33},
    {"GarrRecruitment", 34},
    {"GarrTalent", 35},
    {"Trophy", 36},
    {"PlayerChoice", 37},
    {"ArtifactForge", 38},
    {"ObliterumForge", 39},
    {"ScrappingMachine", 40},
    {"ContributionCollector", 41},
    {"AzeriteRespec", 42},
    {"IslandQueue", 43},
    {"ItemInteraction", 44},
    {"ChromieTime", 45},
    {"CovenantPreview", 46},
    {"AnimaDiversion", 47},
    {"LegendaryCrafting", 48},
    {"WeeklyRewards", 49},
    {"Soulbind", 50},
    {"CovenantSanctum", 51},
    {"NewPlayerGuide", 52},
    {"ItemUpgrade", 53},
    {"AdventureJournal", 54},
    {"Renown", 55},
    {"AzeriteForge", 56},
    {"PerksProgramVendor", 57},
    {"ProfessionsCraftingOrder", 58},
    {"Professions", 59},
    {"ProfessionsCustomerOrder", 60},
    {"TraitSystem", 61},
    {"BarbersChoice", 62},
    {"JailersTowerBuffs", 63},
    {"MajorFactionRenown", 64},
    {"PersonalTabardVendor", 65},
    {"ForgeMaster", 66},
    {"CharacterBanker", 67},
    {"AccountBanker", 68},
    {"ProfessionRespec", 69},
    {"CornerstoneInteraction", 70},
    {"RenameNeighborhood", 71},
    {"HousingBulletinBoard", 72},
    {"HousingPedestal", 73},
    {"CreateGuildNeighborhood", 74},
    {"NeighborhoodCharter", 75},
    {"GuildRename", 76},
    {"OpenNeighborhoodCharterConfirmation", 77},
    {"OpenHouseFinder", 78},
    {"TieredEntrance", 79},
};
static_assert(std::size(kPlayerInteractionType) == kMaxType + 1);
constexpr Game::Lua::EnumIntegerEntry kPlayerInteractionTypeMeta[] = {
    {"NumValues", 80},
    {"MinValue", 0},
    {"MaxValue", 79},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_PlayerInteractionManager", "IsInteractingWithNpcOfType",
                                     &Script_IsInteractingWithNpcOfType);
    Game::Lua::RegisterIntegerEnum("Enum", "PlayerInteractionType", kPlayerInteractionType,
                                   static_cast<int>(std::size(kPlayerInteractionType)));
    Game::Lua::RegisterIntegerEnum("Enum", "PlayerInteractionTypeMeta", kPlayerInteractionTypeMeta,
                                   static_cast<int>(std::size(kPlayerInteractionTypeMeta)));
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Interaction::Manager
