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

// C_Container.SortBags() and SortBankBags(), with the settings that steer
// them (Get/SetSortBagsRightToLeft, Get/SetBackpackAutosortDisabled,
// Get/SetBankAutosortDisabled), as retail has them: 3.80.2 has no bag sort
// (its ContainerFrame's sort button is commented out). Retail asks its server
// to sort; a 3.3.5 server has no such request, so the client plans the layout
// and sends the moves a player's drags would, through Item::Swap's
// caller-named senders. SortBags arranges the backpack and bags 1-4,
// SortBankBags the bank and bank bags 5-11 while a banker is open.
//
// Two phases, because the second reads counts the first changes.
//
// PHASE ONE merges the stacks of each item, fullest first, one packet per
// transfer: a swap moves a whole stack onto another (the server merges two
// stacks of one item rather than swap them), a split moves part of one. An
// item without its record is left alone: its stack size is unknown.
//
// PHASE TWO plans the whole layout, then sends every swap in one frame. It
// tracks where each item will be as the swaps go out instead of reading the
// bags, which do not change until the server answers. Two stacks of one item
// never swap (they would merge), so where an item's partial stack lands is
// settled by moving counts (SettlePartial).
//
// Each phase waits on the client's item lock: every item a phase relocates is
// locked once its packets are out, and the client clears the lock when the
// item's new slot arrives or the server refuses the move
// (SMSG_INVENTORY_CHANGE_FAILURE), as for a dragged item; the icons grey out
// meanwhile. A stack merged away is waited on until its slot is empty: the
// server destroys the item at once but sends the emptied slot with its next
// update. A split moves no item, so its two stacks are waited on until their
// new counts arrive. A deadline that restarts on every answer releases the
// rest if the server goes quiet.
//
// THE ORDER IS THIS MODULE'S: retail's runs on its server. Hearthstone, gear,
// consumables, glyphs, reagents, trade goods and gems, quest items, the rest
// by quality, junk last, filling from the far end. Within a category: item
// class, subclass, name, fuller stacks first, then more charges left first.
// Gear also groups by equip slot ahead of the class (kSlotOrder), and puts
// the better quality first ahead of the name. An item that fits a specialty
// bag (herbs, soul shards, arrows, ...) goes there first. Right to left
// takes the bags last first, each still from its first slot, as retail does:
// the setting picks the bag a sort starts in, and every bag fills from its
// upper left. Junk then collects at the end of the backpack (or bank).
//
// BAG SLOT FLAGS (container/SlotFlags.cpp) steer it as retail's do. A bag
// with DisableAutoSort is left out. A general bag assigned item classes
// (ClassEquipment, ClassConsumables, ClassProfessionGoods, ClassJunk,
// ClassQuestItems, ClassReagents) takes those items first, from its first
// slot, and the rest only once the unassigned bags are full. A specialty bag
// takes what fits it whatever it is assigned.
//
// The settings are saved with the character, in hidden cvars: retail keeps
// them on its server, so no client names a cvar for them. The backpack and
// the bank have no bag slot to carry a "leave out of sorts" flag, so each has
// its own setting.
//
// An item that is locked (on the cursor, in a trade, in flight) or has no
// record yet stays where it is, and its slot is left out of the plan: the
// server would refuse to move it, and one refused swap puts every later one
// in the batch in the wrong place. The next sort places it.
//
// A sort does nothing in combat lockdown, while the player is dead or a ghost
// (the server refuses every move), while one is running, or, for the bank,
// while no banker is open. An item held on
// the cursor is put back first: the engine's swap sender empties the cursor
// without unlocking what it held.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "container/SlotFlags.h"
#include "cursor/Cursor.h"
#include "cvar/CVar.h"
#include "frame/Protection.h"
#include "item/Data.h"
#include "item/ID.h"
#include "item/Instance.h"
#include "item/Lock.h"
#include "item/Swap.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "tick/FrameTick.h"
#include "time/Clock.h"
#include "unit/Player.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace Container::Sort {

namespace {

using Object::Read;

// The containers SortBags and SortBankBags arrange.
constexpr int kInventoryBags[] = {Offsets::BAG_INDEX_BACKPACK, 1, 2, 3, 4};
constexpr int kBankBags[] = {Offsets::BAG_INDEX_BANK, 5, 6, 7, 8, 9, 10, 11};

// The running sort's containers, without those its settings leave out.
std::vector<int> g_bags;
bool g_bank = false;

// The settings (RegisterLuaFunctions creates them).
CVar::Handle g_rightToLeft = nullptr;
CVar::Handle g_backpackAutosortDisabled = nullptr;
CVar::Handle g_bankAutosortDisabled = nullptr;

bool IsOn(CVar::Handle cvar) { return cvar != nullptr && CVar::Int(cvar) != 0; }

// Item classes and qualities the order uses.
constexpr uint32_t kClassConsumable = 0;
constexpr uint32_t kClassContainer = 1;
constexpr uint32_t kClassGem = 3;
constexpr uint32_t kClassArmor = 4;
constexpr uint32_t kClassReagent = 5;
constexpr uint32_t kClassTradeGoods = 7;
constexpr uint32_t kClassQuiver = 11;
constexpr uint32_t kClassQuest = 12;

constexpr uint32_t kQualityPoor = 0;
constexpr uint32_t kQualityUncommon = 2;
constexpr uint32_t kQualityRare = 3;
constexpr uint32_t kQualityEpic = 4;

constexpr uint32_t kHearthstoneItemID = 6948;

// The primary key. Lower sorts nearer the first slot.
enum Category : uint8_t {
    kCatHearthstone,
    kCatGear,
    kCatConsumable,
    kCatGlyph,
    kCatReagent,
    kCatTradeGoods,
    kCatQuest,
    kCatOtherEpic,
    kCatOtherRare,
    kCatOtherUncommon,
    kCatOtherPlain,
    kCatJunk,
};

// The bag assignment (Enum.BagSlotFlags Class*) that takes an item of this
// category, 0 for none.
uint32_t AssignmentFor(uint8_t category) {
    switch (category) {
    case kCatGear:
        return SlotFlags::CLASS_EQUIPMENT;
    case kCatConsumable:
        return SlotFlags::CLASS_CONSUMABLES;
    case kCatReagent:
        return SlotFlags::CLASS_REAGENTS;
    case kCatTradeGoods:
        return SlotFlags::CLASS_PROFESSION_GOODS;
    case kCatQuest:
        return SlotFlags::CLASS_QUEST_ITEMS;
    case kCatJunk:
        return SlotFlags::CLASS_JUNK;
    default:
        return 0;
    }
}

uint8_t CategoryFor(uint32_t itemID, uint32_t itemClass, uint32_t quality) {
    if (itemID == kHearthstoneItemID)
        return kCatHearthstone;
    if (quality == kQualityPoor)
        return kCatJunk;
    switch (itemClass) {
    case Offsets::ITEM_CLASS_WEAPON:
    case kClassArmor:
        return kCatGear;
    case kClassConsumable:
        return kCatConsumable;
    case Offsets::ITEM_CLASS_GLYPH:
        return kCatGlyph;
    case kClassReagent:
        return kCatReagent;
    case kClassTradeGoods:
    case kClassGem:
        return kCatTradeGoods;
    case kClassQuest:
        return kCatQuest;
    default:
        break;
    }
    if (quality >= kQualityEpic)
        return kCatOtherEpic;
    if (quality == kQualityRare)
        return kCatOtherRare;
    if (quality == kQualityUncommon)
        return kCatOtherUncommon;
    return kCatOtherPlain;
}

// Gear's slot key: the inventory type (INVTYPE_*) in the order its pieces
// sort, not its number, which does not follow the character pane: robe (20)
// sits with chest (5), cloak (16) with shoulder. Weapons by hand, ranged,
// thrown, ammo and relics, armor head to foot, then jewelry, shirt, tabard,
// bag, none. It runs ahead of the item class, so shields, held-in-off-hand
// items and relics (armor class) stay with the weapons.
constexpr uint8_t kSlotOrder[] = {
    17, 13, 21, 14, 23, 26, 22, 15, 25, 24, 27, 28, // weapons, ranged, relic
    1, 3, 16, 5, 20, 9, 10, 6, 7, 8,                // head .. feet
    2, 11, 12, 4, 19, 18, 0,                        // jewelry, shirt, tabard, bag, none
};

uint8_t SlotRank(uint32_t inventoryType) {
    for (uint8_t i = 0; i < sizeof kSlotOrder; ++i)
        if (kSlotOrder[i] == inventoryType)
            return i;
    return static_cast<uint8_t>(sizeof kSlotOrder);
}

// The bag families the item fits, for a specialty bag: the server refuses a
// bag or a quiver in one whatever its families.
uint32_t FamilyOf(const uint8_t *record) {
    const uint32_t itemClass = Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_CLASS);
    if (itemClass == kClassContainer || itemClass == kClassQuiver)
        return 0;
    return Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_BAG_FAMILY);
}

// Whether an item of `itemFamily` may go in a bag of `bagFamily`: any item in
// a general bag (family 0), one that shares a family in a specialty bag.
bool Fits(uint32_t itemFamily, uint32_t bagFamily) { return bagFamily == 0 || (itemFamily & bagFamily) != 0; }

const uint8_t *ItemByGuid(uint64_t guid) {
    return static_cast<const uint8_t *>(Object::ByGuid(guid, Offsets::OBJ_FLAGS_ITEM));
}

// A stack whose count field is unset counts as one.
uint32_t StackCount(const uint8_t *item) {
    const int n = Item::ID::StackCount(item);
    return n <= 0 ? 1u : static_cast<uint32_t>(n);
}

uint32_t MaxStack(const uint8_t *record) { return Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_STACK_COUNT); }

// --- waiting on the server ----------------------------------------------------

// One answer the running phase waits for.
struct Wait {
    enum Kind : uint8_t {
        kMoved,  // the client clearing the item's lock: its new slot has arrived
        kMerged, // the item's slot no longer holding it: a whole-stack merge
        kCount,  // the item's stack count reaching `count`
    } kind;
    uint64_t guid;
    uint32_t count;
    int bag, slot;
};

std::vector<Wait> g_waiting;

void ExpectMove(uint64_t guid) {
    Item::Lock::Set(guid, true);
    g_waiting.push_back({Wait::kMoved, guid, 0, 0, 0});
}

// A merge destroys its source as soon as the server merges, but the emptied
// slot arrives with the next update, and a plan made in between would see
// the slot taken by an item that no longer exists. So the wait is on the
// slot. The item is locked meanwhile, to grey it out.
void ExpectMerged(uint64_t guid, int bag, int slot) {
    Item::Lock::Set(guid, true);
    g_waiting.push_back({Wait::kMerged, guid, 0, bag, slot});
}

void ExpectCount(uint64_t guid, uint32_t count) { g_waiting.push_back({Wait::kCount, guid, count, 0, 0}); }

bool Pending(const Wait &w) {
    if (w.kind == Wait::kMerged) {
        Bag::View view;
        return Bag::ViewFor(w.bag, view) && Bag::SlotGuid(view, static_cast<uint32_t>(w.slot - 1)) == w.guid;
    }
    const uint8_t *item = ItemByGuid(w.guid);
    if (item == nullptr)
        return false;
    if (w.kind == Wait::kMoved)
        return Item::Instance::IsLocked(item);
    return StackCount(item) != w.count;
}

// --- phase one: merge stacks --------------------------------------------------

struct Stack {
    const uint8_t *item;
    uint64_t guid;
    int bag, slot;
    uint32_t count;
};

struct Group {
    uint32_t itemID;
    uint32_t maxStack;
    std::vector<Stack> stacks;
};

// Every stackable item in the bags, by itemID. A locked item is left out: the
// server would refuse to move it.
std::vector<Group> GatherGroups() {
    std::vector<Group> groups;
    for (const int bag : g_bags) {
        Bag::View view;
        if (!Bag::ViewFor(bag, view))
            continue;
        for (int i = 0; i < view.count; ++i) {
            const uint8_t *item = Bag::ItemAt(view, static_cast<uint32_t>(i));
            if (item == nullptr || Item::Instance::IsLocked(item))
                continue;
            const int itemID = Item::ID::FromCGItem(item);
            if (itemID <= 0)
                continue;
            const uint8_t *record = Item::Data::Stats(static_cast<uint32_t>(itemID));
            if (record == nullptr || MaxStack(record) <= 1)
                continue;
            auto group = std::find_if(groups.begin(), groups.end(),
                                      [&](const Group &g) { return g.itemID == static_cast<uint32_t>(itemID); });
            if (group == groups.end()) {
                groups.push_back({static_cast<uint32_t>(itemID), MaxStack(record), {}});
                group = groups.end() - 1;
            }
            group->stacks.push_back({item, Item::ID::GuidOf(item), bag, i + 1, StackCount(item)});
        }
    }
    return groups;
}

// Per item, the stacks fullest first, poured from the back into the front
// until they meet: 9 and 2 with a stack size of 10 become 10 and 1. A packed
// group (every stack full but the last) sends nothing, so a sort of sorted
// bags sends nothing here.
//
// The packet comes from this model, never from the live count: no answer
// has arrived while the batch goes out, so the item still shows its old
// count, and a split of what is really the rest of a stack would be refused
// ("Couldn't split those items").
void Merge() {
    std::vector<Stack> emptied;
    for (Group &group : GatherGroups()) {
        if (group.stacks.size() < 2)
            continue;
        std::sort(group.stacks.begin(), group.stacks.end(),
                  [](const Stack &a, const Stack &b) { return a.count > b.count; });
        std::vector<uint32_t> before;
        for (const Stack &s : group.stacks)
            before.push_back(s.count);

        size_t lo = 0, hi = group.stacks.size() - 1;
        while (lo < hi) {
            Stack &into = group.stacks[lo];
            Stack &from = group.stacks[hi];
            const uint32_t space = group.maxStack > into.count ? group.maxStack - into.count : 0;
            if (space == 0) {
                ++lo;
                continue;
            }
            const bool whole = space >= from.count;
            const uint32_t moved = whole ? from.count : space;
            const bool sent = whole ? Item::Swap::ContainersFrom(from.item, from.bag, from.slot, into.bag, into.slot)
                                    : Item::Swap::SplitFrom(from.item, from.bag, from.slot, into.bag, into.slot,
                                                            static_cast<int>(moved));
            // An emptied source is waited on by its slot; a stack that keeps
            // a count changes no slot, so it is waited on by its count below.
            if (sent && whole)
                emptied.push_back(from);
            into.count += moved;
            from.count -= moved;
            if (from.count == 0)
                --hi;
            else
                ++lo;
        }

        for (size_t k = 0; k < group.stacks.size(); ++k) {
            const Stack &s = group.stacks[k];
            if (s.count != 0 && s.count != before[k])
                ExpectCount(s.guid, s.count);
        }
    }
    // Locked once the batch is out, so no sender sees a lock it set.
    for (const Stack &s : emptied)
        ExpectMerged(s.guid, s.bag, s.slot);
}

// --- phase two: plan the layout and send the swaps ----------------------------

struct Entry {
    const uint8_t *item; // stays valid through the batch
    uint64_t guid;
    int startBag, startSlot;
    int curBag, curSlot; // where the item is once the swaps sent so far land
    // Unassigned while destSlot is below 0. Never test destBag for it: bagID
    // -1 is the bank.
    int destBag, destSlot;
    uint32_t itemID;
    uint32_t family;
    uint32_t itemClass, subClass, quality, count, maxStack, charges;
    const char *name;
    uint8_t category;
    uint8_t slotRank;
};

struct Cell {
    int bag, slot;
};

// A missing name sorts after every present one.
int CompareNames(const char *a, const char *b) {
    if (a == b)
        return 0;
    if (a == nullptr)
        return 1;
    if (b == nullptr)
        return -1;
    return _stricmp(a, b);
}

bool Precedes(const Entry &a, const Entry &b) {
    if (a.category != b.category)
        return a.category < b.category;
    const bool gear = a.category == kCatGear;
    if (gear && a.slotRank != b.slotRank)
        return a.slotRank < b.slotRank;
    if (a.itemClass != b.itemClass)
        return a.itemClass < b.itemClass;
    if (a.subClass != b.subClass)
        return a.subClass < b.subClass;
    if (gear && a.quality != b.quality)
        return a.quality > b.quality;
    const int byName = CompareNames(a.name, b.name);
    if (byName != 0)
        return byName < 0;
    if (a.count != b.count)
        return a.count > b.count;
    if (a.charges != b.charges)
        return a.charges > b.charges;
    return a.itemID < b.itemID; // a total order, so the result is stable
}

// A same-item run in the sorted list, [first, last), and the cell planned for
// its emptiest stack: the last of the run, as fuller stacks sort first.
struct Run {
    size_t first, last;
    Cell partialCell;
};

// Puts a run's partial stack in its cell by moving counts, not items: a split
// from the full stack that the swaps left in that cell into the partial one
// fills the partial's slot and leaves the cell holding the partial count, the
// layout a swap would have given. Only a packed run (every stack full but
// one), which phase one leaves.
bool SettlePartial(const std::vector<Entry> &items, const Run &run) {
    const Entry *partial = nullptr;
    const Entry *holder = nullptr;
    for (size_t k = run.first; k < run.last; ++k) {
        const Entry &e = items[k];
        if (e.destSlot < 0)
            return false;
        if (e.count < e.maxStack) {
            if (partial != nullptr)
                return false;
            partial = &e;
        }
        if (e.curBag == run.partialCell.bag && e.curSlot == run.partialCell.slot)
            holder = &e;
    }
    if (partial == nullptr || holder == nullptr || holder == partial)
        return false;
    const uint32_t fill = partial->maxStack - partial->count;
    if (!Item::Swap::SplitFrom(holder->item, holder->curBag, holder->curSlot, partial->curBag, partial->curSlot,
                               static_cast<int>(fill)))
        return false;
    ExpectCount(holder->guid, partial->count);
    ExpectCount(partial->guid, partial->maxStack);
    return true;
}

// A specialty bag's free cells, for the items whose families share a bit with
// the bag's.
struct Pool {
    uint32_t family;
    std::vector<Cell> cells;
    size_t next;
};

// A general bag assigned item classes (SlotFlags::CLASSES bits), with its cells.
struct Assigned {
    uint32_t classes;
    std::vector<Cell> cells;
    size_t next;
};

// True when it sent anything.
bool Place() {
    std::vector<Entry> items;
    std::vector<Cell> general;
    std::vector<Pool> specialty;
    std::vector<Assigned> assigned;
    std::vector<std::pair<int, uint32_t>> bagFamilies;
    auto familyOfBag = [&](int bag) {
        for (const auto &[id, family] : bagFamilies)
            if (id == bag)
                return family;
        return 0u;
    };

    std::vector<int> order = g_bags;
    if (IsOn(g_rightToLeft))
        std::reverse(order.begin(), order.end());
    for (const int bag : order) {
        Bag::View view;
        if (!Bag::ViewFor(bag, view))
            continue;
        const uint32_t bagFamily = Bag::Family(view);
        bagFamilies.emplace_back(bag, bagFamily);
        // A specialty bag takes what fits it, whatever it is assigned.
        const uint32_t classes = bagFamily == 0 ? SlotFlags::Of(bag) & SlotFlags::CLASSES : 0;
        if (classes != 0)
            assigned.push_back({classes, {}, 0});
        for (int i = 0; i < view.count; ++i) {
            const int slot = i + 1;
            const uint64_t guid = Bag::SlotGuid(view, static_cast<uint32_t>(i));
            const uint8_t *item = nullptr;
            const uint8_t *record = nullptr;
            int itemID = 0;
            if (guid != 0) {
                // An occupied slot whose item the client lacks, or a locked or
                // unrecorded item: pinned, its slot left out of the plan.
                item = ItemByGuid(guid);
                if (item == nullptr || Item::Instance::IsLocked(item))
                    continue;
                itemID = Item::ID::FromCGItem(item);
                if (itemID <= 0)
                    continue;
                record = Item::Data::Stats(static_cast<uint32_t>(itemID));
                if (record == nullptr)
                    continue;
            }

            if (classes != 0) {
                assigned.back().cells.push_back({bag, slot});
            } else if (bagFamily == 0) {
                general.push_back({bag, slot});
            } else {
                auto pool = std::find_if(specialty.begin(), specialty.end(),
                                         [&](const Pool &p) { return p.family == bagFamily; });
                if (pool == specialty.end()) {
                    specialty.push_back({bagFamily, {}, 0});
                    pool = specialty.end() - 1;
                }
                pool->cells.push_back({bag, slot});
            }
            if (item == nullptr)
                continue;

            Entry e{};
            e.item = item;
            e.guid = guid;
            e.startBag = e.curBag = bag;
            e.startSlot = e.curSlot = slot;
            e.destBag = 0;
            e.destSlot = -1;
            e.itemID = static_cast<uint32_t>(itemID);
            e.family = FamilyOf(record);
            e.itemClass = Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_CLASS);
            e.subClass = Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_SUBCLASS);
            e.quality = Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_QUALITY);
            e.slotRank = SlotRank(Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE));
            e.count = StackCount(item);
            e.maxStack = MaxStack(record);
            const int charges = Item::Instance::SpellCharges(item);
            e.charges = static_cast<uint32_t>(charges < 0 ? -charges : charges);
            e.name = Read<const char *>(record, Offsets::OFF_ITEMSTATS_NAME);
            e.category = CategoryFor(e.itemID, e.itemClass, e.quality);
            items.push_back(e);
        }
    }
    if (items.empty())
        return false;

    std::sort(items.begin(), items.end(), Precedes);

    // Each pass places, in the sort order, what the passes before it left. An
    // item with no cell at the end stays where it is.
    auto place = [](Entry &e, const Cell &cell) {
        e.destBag = cell.bag;
        e.destSlot = cell.slot;
    };
    auto placeFrontBack = [&](std::vector<Cell> &cells) {
        // Everything but junk from the front, junk from the far end: the two
        // never claim the same cell.
        size_t front = 0, back = cells.size();
        for (Entry &e : items)
            if (e.destSlot < 0 && e.category != kCatJunk && front < back)
                place(e, cells[front++]);
        for (auto it = items.rbegin(); it != items.rend(); ++it)
            if (it->destSlot < 0 && it->category == kCatJunk && front < back)
                place(*it, cells[--back]);
    };

    // 1. A specialty bag the item fits (junk aside).
    for (Entry &e : items) {
        if (e.category == kCatJunk || e.family == 0)
            continue;
        for (Pool &p : specialty) {
            if (Fits(e.family, p.family) && p.next < p.cells.size()) {
                place(e, p.cells[p.next++]);
                break;
            }
        }
    }
    // 2. The bags assigned the item's class, each from its first slot.
    for (Entry &e : items) {
        const uint32_t assignment = AssignmentFor(e.category);
        if (e.destSlot >= 0 || assignment == 0)
            continue;
        for (Assigned &a : assigned) {
            if ((a.classes & assignment) != 0 && a.next < a.cells.size()) {
                place(e, a.cells[a.next++]);
                break;
            }
        }
    }
    // 3. The bags with no assignment.
    placeFrontBack(general);
    // 4. The assigned bags' free cells, once the others are full.
    std::vector<Cell> spare;
    for (const Assigned &a : assigned)
        spare.insert(spare.end(), a.cells.begin() + static_cast<std::ptrdiff_t>(a.next), a.cells.end());
    placeFrontBack(spare);

    // Never plan a swap of two stacks of one item: the server merges them,
    // or evens out their counts, and leaves both where they are, so every
    // later move in the batch would land wrong. The stacks are alike, so
    // within a run each destination goes to the member already in it. A run
    // is contiguous: identical items agree on every key ahead of the count.
    //
    // Items that stack to one cannot merge, so the server really swaps them
    // and the trade only saves a packet; those trade only when their charges
    // match, or the charges order would be undone.
    //
    // The trade ignores counts, so it can leave the partial stack ahead of a
    // full one; SettlePartial moves the counts after the swaps.
    std::vector<Run> runs;
    for (size_t i = 0; i < items.size();) {
        size_t j = i;
        while (j < items.size() && items[j].itemID == items[i].itemID)
            ++j;
        if (j - i > 1 && items[j - 1].destSlot >= 0)
            runs.push_back({i, j, {items[j - 1].destBag, items[j - 1].destSlot}});
        for (size_t m = i; m < j; ++m) {
            for (size_t n = i; n < j; ++n) {
                if (n == m || items[n].destSlot < 0)
                    continue;
                if (items[m].maxStack <= 1 && items[n].charges != items[m].charges)
                    continue;
                if (items[n].destBag == items[m].curBag && items[n].destSlot == items[m].curSlot) {
                    std::swap(items[m].destBag, items[n].destBag);
                    std::swap(items[m].destSlot, items[n].destSlot);
                    break;
                }
            }
        }
        i = j;
    }

    // The batch. The item in a destination takes the mover's old slot, as the
    // swap does, so a swap goes out only when that item fits there: one the
    // server refused would put every later move in the wrong place. A mover
    // held back goes in a later pass, once the items ahead of it have moved
    // its destination's occupant on. A mover that goes stays: no other item
    // has its destination. So the passes end.
    bool sent = false;
    for (bool progress = true; progress;) {
        progress = false;
        for (Entry &e : items) {
            if (e.destSlot < 0 || (e.destBag == e.curBag && e.destSlot == e.curSlot))
                continue;
            Entry *occupant = nullptr;
            for (Entry &o : items) {
                if (&o != &e && o.curBag == e.destBag && o.curSlot == e.destSlot) {
                    occupant = &o;
                    break;
                }
            }
            if (occupant != nullptr && !Fits(occupant->family, familyOfBag(e.curBag)))
                continue;
            const int fromBag = e.curBag, fromSlot = e.curSlot;
            if (!Item::Swap::ContainersFrom(e.item, fromBag, fromSlot, e.destBag, e.destSlot))
                continue;
            sent = progress = true;
            e.curBag = e.destBag;
            e.curSlot = e.destSlot;
            if (occupant != nullptr) {
                occupant->curBag = fromBag;
                occupant->curSlot = fromSlot;
            }
        }
    }

    // After the swaps, so the server applies them to the slots those left.
    for (const Run &run : runs)
        sent = SettlePartial(items, run) || sent;

    // What ends somewhere else: its last slot held another GUID, so that
    // slot's update clears the lock. An item that moved and came back is not
    // locked: its slot does not change, and nothing would clear it.
    for (const Entry &e : items)
        if (e.curBag != e.startBag || e.curSlot != e.startSlot)
            ExpectMove(e.guid);
    return sent;
}

// --- sequencing ---------------------------------------------------------------

// How long the waits may go without an answer before the rest is released.
// Each answer restarts it, so it covers one round trip, not the batch.
constexpr uint32_t kSettleMs = 3000;

enum Phase { kIdle, kMerging, kPlacing };
Phase g_phase = kIdle;
size_t g_lastPending = 0;
uint32_t g_deadline = 0;

// A bank sort also needs the banker: the server refuses a bank move without one.
bool CanSort() {
    return !Frame::Protection::InCombatLockdown() && !Unit::LocalPlayerDeadOrGhost() &&
           (!g_bank || Bag::BankerOpen());
}

void PutBackCursor() {
    if (Object::ReadGlobal<int32_t>(Offsets::VAR_CURSOR_TYPE) != 0)
        Cursor::Clear(true);
}

void BeginWait(Phase phase) {
    g_phase = phase;
    g_lastPending = g_waiting.size();
    g_deadline = Time::Clock::NowMs() + kSettleMs;
}

void RunPlacement() {
    g_waiting.clear();
    if (!CanSort()) {
        g_phase = kIdle;
        return;
    }
    PutBackCursor();
    if (Place())
        BeginWait(kPlacing);
    else
        g_phase = kIdle;
}

// Ends the running phase once nothing it waits on is pending, or once the
// server has gone quiet past the deadline: the stragglers' locks are cleared
// then, so nothing stays greyed out on a lost answer.
void OnFrame() {
    if (g_phase == kIdle)
        return;
    size_t pending = 0;
    for (const Wait &w : g_waiting)
        if (Pending(w))
            ++pending;
    if (pending != 0) {
        const uint32_t now = Time::Clock::NowMs();
        if (pending != g_lastPending) {
            g_lastPending = pending;
            g_deadline = now + kSettleMs;
            return;
        }
        if (static_cast<int32_t>(now - g_deadline) < 0)
            return;
        for (const Wait &w : g_waiting)
            if (w.kind != Wait::kCount && Pending(w))
                Item::Lock::Set(w.guid, false);
    }
    if (g_phase == kMerging) {
        RunPlacement();
    } else {
        g_waiting.clear();
        g_phase = kIdle;
    }
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

// Whether a sort leaves the container alone.
bool LeftOut(int bag) {
    if (bag == Offsets::BAG_INDEX_BACKPACK)
        return IsOn(g_backpackAutosortDisabled);
    if (bag == Offsets::BAG_INDEX_BANK)
        return IsOn(g_bankAutosortDisabled);
    return (SlotFlags::Of(bag) & SlotFlags::DISABLE_AUTO_SORT) != 0;
}

// One sort at a time, of the bags or of the bank: a call while one runs does
// nothing.
template <size_t N> void StartSort(const int (&bags)[N], bool bank) {
    if (g_phase != kIdle)
        return;
    g_bank = bank;
    g_bags.clear();
    for (const int bag : bags)
        if (!LeftOut(bag))
            g_bags.push_back(bag);
    if (g_bags.empty() || !CanSort())
        return;
    PutBackCursor();
    g_waiting.clear();
    Merge();
    if (!g_waiting.empty())
        BeginWait(kMerging);
    else
        RunPlacement();
}

// C_Container.SortBags() / SortBankBags(): no arguments, no returns. The work
// spans several frames.
int __cdecl Script_SortBags(void * /*L*/) {
    StartSort(kInventoryBags, false);
    return 0;
}

int __cdecl Script_SortBankBags(void * /*L*/) {
    StartSort(kBankBags, true);
    return 0;
}

// The setters take any value, as a bool argument does; nil is the usage error.
// A change applies to the next sort.
int SetSetting(void *L, CVar::Handle cvar, const char *usage) {
    bool value = false;
    Game::Lua::Arg::Bool(L, 1, usage, value);
    CVar::Set(cvar, value ? "1" : "0", true);
    return 0;
}

int GetSetting(void *L, CVar::Handle cvar) {
    Game::Lua::PushBool(L, IsOn(cvar));
    return 1;
}

int __cdecl Script_SetSortBagsRightToLeft(void *L) {
    return SetSetting(L, g_rightToLeft, "Usage: C_Container.SetSortBagsRightToLeft(enable)");
}

int __cdecl Script_GetSortBagsRightToLeft(void *L) { return GetSetting(L, g_rightToLeft); }

int __cdecl Script_SetBackpackAutosortDisabled(void *L) {
    return SetSetting(L, g_backpackAutosortDisabled, "Usage: C_Container.SetBackpackAutosortDisabled(disable)");
}

int __cdecl Script_GetBackpackAutosortDisabled(void *L) { return GetSetting(L, g_backpackAutosortDisabled); }

int __cdecl Script_SetBankAutosortDisabled(void *L) {
    return SetSetting(L, g_bankAutosortDisabled, "Usage: C_Container.SetBankAutosortDisabled(disable)");
}

int __cdecl Script_GetBankAutosortDisabled(void *L) { return GetSetting(L, g_bankAutosortDisabled); }

CVar::Handle RegisterSetting(const char *name) {
    return CVar::Register(name, nullptr, "0", nullptr, Offsets::CVAR_FLAG_CHARACTER | Offsets::CVAR_FLAG_HIDDEN);
}

// Runs on every login and reload: a sort in flight ends, since its items may
// be gone.
void RegisterLuaFunctions() {
    g_phase = kIdle;
    g_waiting.clear();
    g_rightToLeft = RegisterSetting("sortBagsRightToLeft");
    g_backpackAutosortDisabled = RegisterSetting("backpackAutosortDisabled");
    g_bankAutosortDisabled = RegisterSetting("bankAutosortDisabled");

    Game::Lua::RegisterTableFunction("C_Container", "SortBags", &Script_SortBags);
    Game::Lua::RegisterTableFunction("C_Container", "SortBankBags", &Script_SortBankBags);
    Game::Lua::RegisterTableFunction("C_Container", "SetSortBagsRightToLeft", &Script_SetSortBagsRightToLeft);
    Game::Lua::RegisterTableFunction("C_Container", "GetSortBagsRightToLeft", &Script_GetSortBagsRightToLeft);
    Game::Lua::RegisterTableFunction("C_Container", "SetBackpackAutosortDisabled",
                                     &Script_SetBackpackAutosortDisabled);
    Game::Lua::RegisterTableFunction("C_Container", "GetBackpackAutosortDisabled",
                                     &Script_GetBackpackAutosortDisabled);
    Game::Lua::RegisterTableFunction("C_Container", "SetBankAutosortDisabled", &Script_SetBankAutosortDisabled);
    Game::Lua::RegisterTableFunction("C_Container", "GetBankAutosortDisabled", &Script_GetBankAutosortDisabled);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Sort
