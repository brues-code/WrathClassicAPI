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

// `GetAverageItemLevel()` → `avgItemLevel, avgItemLevelEquipped,
// avgItemLevelPvp` and the `PLAYER_AVG_ITEM_LEVEL_UPDATE` event, as 3.80.2 has
// them (WowClassicGM-China.exe 3.80.2.69496). Its Script_GetAverageItemLevel
// (0x1419BF850) pushes three of the active player's AvgItemLevel fields
// (+0x137FC, +0x13800, +0x13808: Enum.AvgItemLevelCategories Base,
// EquippedBase and PvP); the event (slot +0x2A68 of the event table, fired by
// 0x141450320) fires when the server changes them.
//
// A 3.3.5 server sends no such fields, so the client computes them with
// 4.3.4's rule, CGCharacterInfo::CalculateAverageItemLevel (0x0097E0F0,
// wowdecomp15595 Ui/PaperDollInfoFrame.cpp), as ClassicAPI ports it
// (src/item/AverageLevel.cpp):
//   - Walks the player's slots 0..18 (equipped) or 0..73 (everything, to the
//     last bank bag) from the slot GUIDs, which reach the bank without a
//     banker. A bag counts by its contents, not itself.
//   - Skips an item the player cannot use (CGPlayer_C::CanUseItem, the
//     function 4.3.4 calls) or with inventory type 0.
//   - Keeps the best item level per inventory type, and the second best for
//     rings, trinkets, one-handers and two-handers.
//   - Chest takes the better of chest and robe; ranged the best of ranged,
//     thrown, ranged-right and relic.
//   - Weapons: a player who can dual wield takes the two best of main-hand,
//     the best off-hand / shield / held-in-off-hand, the two best one-handers
//     and, with Titan's Grip, the two best two-handers; anyone else takes the
//     better of main-hand and one-hander, and of held-in-off-hand and shield.
//     The answer is the better of (rest + main + off) / 17 and
//     (rest + two-hander) / 16.
//
// The 3.3.5 forms of 4.3.4's class tests:
//   - Dual wield: 4.3.4 lists the classes that learn it; here the engine's
//     dual-wield latch (Spell::IsPlayerSpell::CanDualWield).
//   - Titan's Grip: 4.3.4 pairs two two-handers for every warrior; here for a
//     player with an equip-bypass spell (OFF_PLAYER_EQUIP_BYPASS_SKILL_COUNT).
//   - Quivers (27) are zeroed with the other non-slot types; 3.3.5's are bags,
//     so their contents count.
//
// avgItemLevelPvp: 3.3.5 items have no PvP item level, so it is avgItemLevel.
//
// When: 4.3.4 recomputes on the next call after a container update. Here
// the slot events (PLAYER_EQUIPMENT_CHANGED for the equipment,
// PLAYERBANKSLOTS_CHANGED for the bank, BAG_UPDATE for the rest; see the
// event-ID block in Offsets.h) and what changes which items the player can
// use or wield (UNIT_LEVEL, SPELLS_CHANGED, SKILL_LINES_CHANGED,
// UPDATE_FACTION) mark the answer stale; the frame tick and a call recompute
// it, and the tick fires PLAYER_AVG_ITEM_LEVEL_UPDATE when it differs from
// the answer it last reported.
//
// Missing records: as 4.3.4, a walk asks for every item record not cached
// and gives no answer while any is on its way, so the last one stands. A
// record the server refuses is left out after that; 4.3.4 waits for it.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "event/Custom.h"
#include "event/SignalHook.h"
#include "item/Data.h"
#include "item/ID.h"
#include "object/Object.h"
#include "spell/IsPlayerSpell.h"
#include "tick/FrameTick.h"
#include "unit/Player.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>

namespace Item::AverageLevel {

namespace {

constexpr const char *kUpdateEvent = "PLAYER_AVG_ITEM_LEVEL_UPDATE";
const Event::Custom::AutoReserve _reserveUpdate{kUpdateEvent};

// Inventory types (the record's InventoryType).
constexpr uint32_t kTypeBody = 4;
constexpr uint32_t kTypeChest = 5;
constexpr uint32_t kTypeFinger = 11;
constexpr uint32_t kTypeTrinket = 12;
constexpr uint32_t kTypeWeapon = 13;
constexpr uint32_t kTypeShield = 14;
constexpr uint32_t kTypeRanged = 15;
constexpr uint32_t kType2HWeapon = 17;
constexpr uint32_t kTypeBag = 18;
constexpr uint32_t kTypeTabard = 19;
constexpr uint32_t kTypeRobe = 20;
constexpr uint32_t kTypeWeaponMainHand = 21;
constexpr uint32_t kTypeWeaponOffHand = 22;
constexpr uint32_t kTypeHoldable = 23;
constexpr uint32_t kTypeAmmo = 24;
constexpr uint32_t kTypeThrown = 25;
constexpr uint32_t kTypeRangedRight = 26;
constexpr uint32_t kTypeQuiver = 27;
constexpr uint32_t kTypeRelic = 28;
constexpr int kTypeCount = 29;

constexpr int kLastEquippedSlot = 18; // INVSLOT_TABARD, 0-based

using CanUseItem_t = int(__thiscall *)(const void *player, const uint8_t *record, int32_t *error);
using GetContainer_t = const uint8_t *(__thiscall *)(const uint8_t *item);

struct Answer {
    float total = 0.0f;
    float equipped = 0.0f;
};

bool operator==(const Answer &a, const Answer &b) { return a.total == b.total && a.equipped == b.equipped; }

// Something the answer depends on changed since it was computed.
bool g_stale = true;
// Item IDs the last walk asked for whose records have not arrived.
std::vector<uint32_t> g_waiting;
// Item IDs the server has no record for.
std::vector<uint32_t> g_refused;
// The last complete answer, and the one PLAYER_AVG_ITEM_LEVEL_UPDATE last reported.
Answer g_answer;
Answer g_reported;

bool Contains(const std::vector<uint32_t> &ids, uint32_t id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

struct Levels {
    int32_t byType[kTypeCount] = {};
    int32_t secondFinger = 0;
    int32_t secondTrinket = 0;
    int32_t secondWeapon = 0;
    int32_t secondTwoHand = 0;
};

struct Walk {
    const void *player;
    Levels levels;
    bool incomplete = false; // a record is on its way
};

// UpdateBestItemLevel (4.3.4 0x0097B360).
void UpdateBest(int32_t level, int32_t *best, int32_t *second) {
    if (second == nullptr) {
        *best = std::max(*best, level);
    } else if (level > *best) {
        *second = *best;
        *best = level;
    } else if (level > *second) {
        *second = level;
    }
}

// The item's record, or null: refused, or asked for (the walk is then
// incomplete).
const uint8_t *RecordOf(Walk &walk, const uint8_t *item) {
    const int itemID = Item::ID::FromCGItem(item);
    if (itemID <= 0 || Contains(g_refused, static_cast<uint32_t>(itemID)))
        return nullptr;
    if (const uint8_t *record = Item::Data::Stats(static_cast<uint32_t>(itemID)))
        return record;
    walk.incomplete = true;
    if (!Contains(g_waiting, static_cast<uint32_t>(itemID)))
        g_waiting.push_back(static_cast<uint32_t>(itemID));
    return nullptr;
}

uint32_t InventoryType(const uint8_t *record) {
    return Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE);
}

// The player can use the item and it has an inventory type.
bool Counts(const Walk &walk, const uint8_t *record) {
    int32_t error = 0;
    return reinterpret_cast<CanUseItem_t>(Offsets::FUN_PLAYER_CAN_USE_ITEM)(walk.player, record, &error) != 0 &&
           InventoryType(record) != 0;
}

void Bucket(Levels &levels, const uint8_t *record) {
    const uint32_t type = InventoryType(record);
    if (type >= static_cast<uint32_t>(kTypeCount))
        return;
    int32_t *second = nullptr;
    switch (type) {
    case kTypeFinger:
        second = &levels.secondFinger;
        break;
    case kTypeTrinket:
        second = &levels.secondTrinket;
        break;
    case kTypeWeapon:
        second = &levels.secondWeapon;
        break;
    case kType2HWeapon:
        second = &levels.secondTwoHand;
        break;
    default:
        break;
    }
    UpdateBest(static_cast<int32_t>(Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_ITEM_LEVEL)),
               &levels.byType[type], second);
}

const uint8_t *ItemAt(const Container::Bag::View &view, int slot) {
    return static_cast<const uint8_t *>(
        Object::ByGuid(Container::Bag::SlotGuid(view, static_cast<uint32_t>(slot)), Offsets::OBJ_FLAGS_ITEM));
}

// A bag's contents.
void WalkBag(Walk &walk, const uint8_t *list) {
    const Container::Bag::View view{
        list, 0, static_cast<int>(Object::Read<uint32_t>(list, Offsets::OFF_INVMGR_SLOT_COUNT)), nullptr};
    for (int slot = 0; slot < view.count; ++slot) {
        const uint8_t *item = ItemAt(view, slot);
        if (item == nullptr)
            continue;
        const uint8_t *record = RecordOf(walk, item);
        if (record != nullptr && Counts(walk, record))
            Bucket(walk.levels, record);
    }
}

// CalculateAverageItemLevel; false while a record is on its way.
bool Calculate(const void *player, bool equippedOnly, float &out) {
    Walk walk{player};
    const Container::Bag::View inventory{
        static_cast<const uint8_t *>(player) + Offsets::OFF_PLAYER_INVENTORY_MANAGER, 0,
        (equippedOnly ? kLastEquippedSlot : static_cast<int>(Offsets::INVMGR_BANK_BAG_LAST_SLOT)) + 1, nullptr};
    for (int slot = 0; slot < inventory.count; ++slot) {
        const uint8_t *item = ItemAt(inventory, slot);
        if (item == nullptr)
            continue;
        const uint8_t *record = RecordOf(walk, item);
        const uint8_t *bag = Object::Virtual<GetContainer_t>(item, Offsets::VTBL_ITEM_GET_CONTAINER)(item);
        // A bag whose own record is on its way is walked anyway, to ask for
        // its contents' records in this same pass (ClassicAPI); 4.3.4 asks
        // for them only once the bag's record has come.
        if (record == nullptr) {
            if (bag != nullptr)
                WalkBag(walk, bag);
            continue;
        }
        if (!Counts(walk, record))
            continue;
        if (bag != nullptr)
            WalkBag(walk, bag);
        else
            Bucket(walk.levels, record);
    }
    if (walk.incomplete)
        return false;

    int32_t *lv = walk.levels.byType;
    const int32_t ranged = std::max({lv[kTypeRangedRight], lv[kTypeRelic], lv[kTypeThrown], lv[kTypeRanged]});
    const int32_t twoHand = lv[kType2HWeapon];
    int32_t mainHand;
    int32_t offHand;
    if (Spell::IsPlayerSpell::CanDualWield()) {
        const bool titansGrip = Object::Read<uint32_t>(player, Offsets::OFF_PLAYER_EQUIP_BYPASS_SKILL_COUNT) != 0;
        int32_t weapons[6] = {
            lv[kTypeWeaponMainHand],
            std::max({lv[kTypeShield], lv[kTypeWeaponOffHand], lv[kTypeHoldable]}),
            lv[kTypeWeapon],
            walk.levels.secondWeapon,
            titansGrip ? lv[kType2HWeapon] : 0,
            titansGrip ? walk.levels.secondTwoHand : 0,
        };
        std::sort(std::begin(weapons), std::end(weapons), std::greater<int32_t>());
        mainHand = weapons[0];
        offHand = weapons[1];
    } else {
        mainHand = std::max(lv[kTypeWeaponMainHand], lv[kTypeWeapon]);
        offHand = std::max(lv[kTypeHoldable], lv[kTypeShield]);
    }

    for (uint32_t type : {0u, kTypeBody, kTypeRelic, kType2HWeapon, kTypeBag, kTypeTabard, kTypeWeapon, kTypeShield,
                          kTypeRanged, kTypeWeaponMainHand, kTypeWeaponOffHand, kTypeHoldable, kTypeAmmo,
                          kTypeThrown, kTypeRangedRight, kTypeQuiver})
        lv[type] = 0;
    lv[kTypeChest] = std::max(lv[kTypeChest], lv[kTypeRobe]);
    lv[kTypeRobe] = 0;

    int32_t total = 0;
    for (int type = 1; type < kTypeCount; ++type)
        total += lv[type];
    total += walk.levels.secondFinger + walk.levels.secondTrinket + ranged;
    const float oneHanded = static_cast<float>(total + mainHand + offHand) * (1.0f / 17.0f);
    const float twoHanded = static_cast<float>(total + twoHand) * (1.0f / 16.0f);
    out = oneHanded > twoHanded ? oneHanded : twoHanded;
    return true;
}

// Recomputes a stale answer once no record it asked for is on its way.
void Refresh() {
    if (!g_stale || !g_waiting.empty() || !Object::InWorld())
        return;
    const void *player = Unit::LocalPlayer();
    if (player == nullptr)
        return;
    g_stale = false;
    Answer answer;
    // Both walks either way, so one pass asks for every missing record.
    const bool total = Calculate(player, false, answer.total);
    const bool equipped = Calculate(player, true, answer.equipped);
    if (total && equipped)
        g_answer = answer;
}

void MarkStale() { g_stale = true; }

const Event::SignalHook::AutoObserve _onBagUpdate{Offsets::EVENT_BAG_UPDATE, &MarkStale};
const Event::SignalHook::AutoObserve _onEquipmentChanged{Offsets::EVENT_PLAYER_EQUIPMENT_CHANGED, &MarkStale};
const Event::SignalHook::AutoObserve _onBankSlotsChanged{Offsets::EVENT_PLAYERBANKSLOTS_CHANGED, &MarkStale};
const Event::SignalHook::AutoObserve _onUnitLevel{Offsets::EVENT_UNIT_LEVEL, &MarkStale};
const Event::SignalHook::AutoObserve _onSpellsChanged{Offsets::EVENT_SPELLS_CHANGED, &MarkStale};
const Event::SignalHook::AutoObserve _onSkillLinesChanged{Offsets::EVENT_SKILL_LINES_CHANGED, &MarkStale};
const Event::SignalHook::AutoObserve _onUpdateFaction{Offsets::EVENT_UPDATE_FACTION, &MarkStale};

void OnItemLoaded(uint32_t itemID, bool success) {
    const auto it = std::find(g_waiting.begin(), g_waiting.end(), itemID);
    if (it == g_waiting.end())
        return;
    g_waiting.erase(it);
    if (!success)
        g_refused.push_back(itemID);
    if (g_waiting.empty())
        g_stale = true;
}

const Item::Data::LoadObserver _onItemLoaded{&OnItemLoaded};

void OnTick() {
    Refresh();
    if (g_answer == g_reported)
        return;
    g_reported = g_answer;
    Event::Custom::Fire(Event::Custom::Lookup(kUpdateEvent), "");
}

const Tick::FrameTick::AutoSubscribe _tick{&OnTick};

int __cdecl Script_GetAverageItemLevel(void *L) {
    Refresh();
    Game::Lua::PushNumber(L, g_answer.total);
    Game::Lua::PushNumber(L, g_answer.equipped);
    Game::Lua::PushNumber(L, g_answer.total);
    return 3;
}

void RegisterLuaFunctions() {
    // A new UI (login or /reload): the item cache forgot the old one's
    // requests, and the character may be another.
    g_stale = true;
    g_waiting.clear();
    g_refused.clear();
    g_answer = {};
    g_reported = {};
    Game::Lua::RegisterGlobalFunction("GetAverageItemLevel", &Script_GetAverageItemLevel);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Item::AverageLevel
