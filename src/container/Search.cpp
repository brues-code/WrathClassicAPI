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

// The bag search, as 3.80.2's C_Container has it (WowClassicGM-China.exe
// 3.80.2.69496):
//
//   SetItemSearch(searchString)
//                         (FUN_140BEA5A0) sets the search and fires
//                         INVENTORY_SEARCH_UPDATE when it changes; "" clears
//                         it.
//   IsContainerFiltered(containerIndex)
//                         (FUN_140BE9FF0, FUN_141916B00) true when a search is
//                         set and no item in the container matches it, so an
//                         empty bag, a closed bank and an index that names no
//                         container read as filtered. False with no search.
//   GetContainerItemInfo's isFiltered is IsItemFiltered.
//
// One search covers every container. Both it and the text it is matched
// against are folded through the client's own search fold (Text::Fold), and
// an item matches (FUN_1419156E0, FUN_141915910) when the folded search is in
// any of:
//   - the name of an equipment set holding this very item;
//   - its name, random suffix included;
//   - its subclass's name ("Bow", "Cloth"), except for a cloak and the melee
//     weapon subclasses (ITEMSUBCLASS_FLAG_NO_SEARCH_NAME);
//   - the name of each stat GetItemStats reports for it ("Stamina",
//     "Red Socket");
//   - the name of each bag family it belongs to ("Herbs", "Keys");
//   - its equip slot's name ("Head", "Two-Hand").
// An item not cached yet matches. 3.80.2's other sources (scrapping,
// toys, battle pets, item name descriptions, cooking reagents) have no
// counterpart here.
//
// Where it differs from 3.80.2: a new search equal to the current one once
// both are folded fires no event (3.80.2 compares them case-insensitively
// before folding), and the keyring is searched like the bags. The search is
// kept across /reload and cleared at logout, without the event.

#include "container/Search.h"

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "container/Bag.h"
#include "dbc/Store.h"
#include "event/Custom.h"
#include "item/Class.h"
#include "item/ID.h"
#include "item/Instance.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "storm/List.h"
#include "text/Fold.h"
#include "unit/Player.h"

#include <algorithm>
#include <cstring>

namespace Container::Search {

namespace {

using Object::Read;
using Object::ReadGlobal;

using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);
using InstanceHyperlink_t = const char *(__cdecl *)(const uint8_t *item);
using StatsFromLink_t = int(__thiscall *)(void *stats, const char *link);
using StatKey_t = char *(__cdecl *)(int stat, char *buf, int size);

constexpr char kSearchUpdate[] = "INVENTORY_SEARCH_UPDATE";
const Event::Custom::AutoReserve _event{kSearchUpdate};

// ItemBagFamily IDs 3.80.2 tries: bit (id - 1) of the item's family mask.
constexpr int kLastBagFamily = 27;

// The folded search; "" for none.
char g_search[Text::Fold::kSize] = {};

bool Contains(const char *text) { return Text::Fold::Contains(text, g_search); }

const char *GetText(const char *key) {
    return reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT)(key, -1, 0);
}

// An equipment set that holds this very item, by GUID, with a matching name.
bool InMatchingSet(const uint8_t *item) {
    const uint64_t guid = Item::ID::GuidOf(item);
    for (uintptr_t link = ReadGlobal<uintptr_t>(Offsets::VAR_EQUIPMENT_SET_LIST); Storm::IsNode(link);
         link = Read<uintptr_t>(reinterpret_cast<const void *>(link), Offsets::OFF_EQUIPMENT_SET_NODE_NEXT)) {
        auto *set = Read<const uint8_t *>(reinterpret_cast<const void *>(link), Offsets::OFF_EQUIPMENT_SET_NODE_SET);
        if (set == nullptr)
            continue;
        auto *items = reinterpret_cast<const uint64_t *>(set + Offsets::OFF_EQUIPMENT_SET_ITEMS);
        const uint64_t *end = items + Offsets::EQUIPMENT_SET_SLOTS;
        if (std::find(items, end, guid) != end &&
            Contains(reinterpret_cast<const char *>(set + Offsets::OFF_EQUIPMENT_SET_NAME)))
            return true;
    }
    return false;
}

bool SubClassMatches(const uint8_t *record) {
    if (Read<int32_t>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE) == Offsets::INVTYPE_CLOAK)
        return false;
    const uint8_t *row = Item::Class::SubClassRecord(Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_CLASS),
                                                     Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_SUBCLASS));
    return row != nullptr &&
           (Read<uint32_t>(row, Offsets::OFF_ITEMSUBCLASS_FLAGS) & Offsets::ITEMSUBCLASS_FLAG_NO_SEARCH_NAME) == 0 &&
           Contains(Read<const char *>(row, Offsets::OFF_ITEMSUBCLASS_NAME));
}

// The stats GetItemStats reports for the item's link.
bool StatMatches(const uint8_t *item) {
    const char *link = reinterpret_cast<InstanceHyperlink_t>(Offsets::FUN_ITEM_INSTANCE_HYPERLINK)(item);
    alignas(4) uint8_t stats[Offsets::ITEM_STATS_SIZE] = {};
    if (link == nullptr || reinterpret_cast<StatsFromLink_t>(Offsets::FUN_ITEM_STATS_FROM_LINK)(stats, link) == 0)
        return false;
    auto *values = reinterpret_cast<const float *>(stats) + 1; // after the DPS
    char key[Text::Fold::kSize];
    for (int stat = 0; stat < Offsets::ITEM_STAT_COUNT; ++stat) {
        if (stat == Offsets::ITEM_STAT_UNREPORTED_1 || stat == Offsets::ITEM_STAT_UNREPORTED_2 || values[stat] == 0.0f)
            continue;
        key[0] = '\0';
        reinterpret_cast<StatKey_t>(Offsets::FUN_ITEM_STAT_KEY)(stat, key, sizeof key);
        if (key[0] != '\0' && Contains(GetText(key)))
            return true;
    }
    return false;
}

bool BagFamilyMatches(const uint8_t *record) {
    const uint32_t families = Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_BAG_FAMILY);
    for (int id = 1; id <= kLastBagFamily; ++id) {
        if ((families & (1u << (id - 1))) == 0)
            continue;
        const uint8_t *row = DBC::Record(Offsets::VAR_ITEMBAGFAMILY_DBC_MIN_INDEX, Offsets::VAR_ITEMBAGFAMILY_DBC_MAX_INDEX,
                                         Offsets::VAR_ITEMBAGFAMILY_DBC_INDEX_TABLE, id);
        if (row != nullptr && Contains(Read<const char *>(row, Offsets::OFF_ITEMBAGFAMILY_NAME)))
            return true;
    }
    return false;
}

bool SlotMatches(const uint8_t *record) {
    const int invType = Read<int32_t>(record, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE);
    if (invType < 0 || invType > Offsets::INVTYPE_TABLE_MAX_INDEX)
        return false;
    const char *key = reinterpret_cast<const char *const *>(Offsets::VAR_INVTYPE_STRING_TABLE)[invType];
    return key != nullptr && key[0] != '\0' && Contains(GetText(key));
}

bool Matches(const uint8_t *item) {
    if (InMatchingSet(item))
        return true;
    const int itemID = Item::ID::FromCGItem(item);
    const uint8_t *record = itemID > 0 ? Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID)) : nullptr;
    if (record == nullptr)
        return true;
    char name[Text::Fold::kSize];
    Item::Instance::Name(item, record, name, sizeof name);
    return Contains(name) || SubClassMatches(record) || BagFamilyMatches(record) || SlotMatches(record) ||
           StatMatches(item);
}

int __cdecl Script_SetItemSearch(void *L) {
    const char *text = nullptr;
    Game::Lua::Arg::String(L, 1, "Usage: C_Container.SetItemSearch(searchString)", text);
    char folded[Text::Fold::kSize];
    Text::Fold::Fold(text, folded);
    if (std::strcmp(folded, g_search) == 0)
        return 0;
    std::memcpy(g_search, folded, sizeof g_search);
    Event::Custom::Fire(Event::Custom::Lookup(kSearchUpdate), "");
    return 0;
}

int __cdecl Script_IsContainerFiltered(void *L) {
    const int bagID =
        Bag::BagArg(L, 1, "Usage: local isFiltered = C_Container.IsContainerFiltered(containerIndex)");
    bool filtered = false;
    if (g_search[0] != '\0' && Unit::LocalPlayer() != nullptr) {
        filtered = true;
        Bag::View view;
        if (Bag::ViewFor(bagID, view) && (bagID != Offsets::BAG_INDEX_BANK || Bag::BankerOpen())) {
            for (int slot0 = 0; slot0 < view.count && filtered; ++slot0) {
                const uint8_t *item = Bag::ItemAt(view, static_cast<uint32_t>(slot0));
                filtered = item == nullptr || !Matches(item);
            }
        }
    }
    Game::Lua::PushBool(L, filtered);
    return 1;
}

void ClearAtLogout() { g_search[0] = '\0'; }

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "SetItemSearch", &Script_SetItemSearch);
    Game::Lua::RegisterTableFunction("C_Container", "IsContainerFiltered", &Script_IsContainerFiltered);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _glue{&ClearAtLogout};

} // namespace

bool IsItemFiltered(const uint8_t *item) { return g_search[0] != '\0' && item != nullptr && !Matches(item); }

} // namespace Container::Search
