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

// What kind of item an itemInfo names, as 3.80.2's C_Item has it
// (WowClassicGM-China.exe 3.80.2.69496). Each takes an itemInfo
// (Item::Arg::Require) and answers by the rule of 3.3.5's own global of the
// same name, which 3.80.2's follows; the booleans are false where 3.3.5 says
// nil. An item whose stats are not cached answers as having none, and starts
// its query.
//
//   GetItemFamily       (FUN_140ce3c10) the bag family mask; nil while
//                       uncached.
//   IsConsumableItem    (FUN_141b9f3e0, 3.3.5 0x005173E0) ammo or thrown, or
//                       an on-use spell whose charges run out (negative) or
//                       that takes reagents.
//   IsEquippableItem    (FUN_140ce85d0) an inventory type.
//   IsDressableItem     (FUN_141ba1840, 3.3.5 0x00517530) an inventory type, or
//                       a recipe whose spell teaches one that creates an item
//                       with one (the taught spell from the learn effect, else
//                       the item's learn-trigger spell).
//   IsHelpfulItem /     (FUN_140ce8ed0 / FUN_140ce8cb0) the item's spell
//   IsHarmfulItem       (Item::Spell::UseSpellID) is cast at allies / enemies.
//   ItemHasRange        (FUN_140ce9980) that spell has a minimum or maximum
//                       range for the player.
//
// The inventory type comes from the client's Item.dbc where it has the item,
// so stock items answer IsEquippableItem and the first test of
// IsDressableItem at once, as 3.80.2's client-side item data does.

#include "Game.h"
#include "Offsets.h"
#include "item/Arg.h"
#include "item/Data.h"
#include "item/Dbc.h"
#include "item/Spell.h"
#include "spell/Classify.h"
#include "spell/Lookup.h"
#include "unit/Player.h"

#include <cmath>
#include <cstdint>

namespace Item::Traits {

namespace {

uint32_t U32(const uint8_t *record, int offset, int index = 0) {
    return *reinterpret_cast<const uint32_t *>(record + offset + index * 4);
}

int32_t I32(const uint8_t *record, int offset, int index = 0) {
    return *reinterpret_cast<const int32_t *>(record + offset + index * 4);
}

uint32_t ItemIDArg(void *L, const char *usage) {
    const int itemID = Item::Arg::Require(L, 1, usage).itemID;
    return itemID > 0 ? static_cast<uint32_t>(itemID) : 0;
}

// The item's inventory type: Item.dbc's, else the cached stats', else 0.
uint32_t InventoryType(uint32_t itemID) {
    if (itemID == 0)
        return 0;
    if (const uint8_t *row = Item::Dbc::GetRecord(itemID))
        return U32(row, Offsets::OFF_ITEMDBC_INVENTORY_TYPE);
    const uint8_t *stats = Item::Data::Stats(itemID);
    return stats != nullptr ? U32(stats, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE) : 0;
}

int PushBool(void *L, bool value) {
    Game::Lua::PushBool(L, value);
    return 1;
}

// An on-use spell that uses the item up: it has charges that run out, or it
// takes reagents.
bool UsesItUp(const uint8_t *stats, int slot) {
    const uint32_t spellID = U32(stats, Offsets::OFF_ITEMSTATS_SPELL_ID, slot);
    if (spellID == 0 ||
        U32(stats, Offsets::OFF_ITEMSTATS_SPELL_TRIGGER, slot) != Offsets::ITEM_SPELL_TRIGGER_ON_USE)
        return false;
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!::Spell::Lookup::CopyRecord(spellID, spell))
        return false;
    if (I32(stats, Offsets::OFF_ITEMSTATS_SPELL_CHARGES, slot) < 0)
        return true;
    for (int i = 0; i < Offsets::SPELL_REAGENT_SLOTS; ++i) {
        if (I32(spell, Offsets::OFF_SPELL_REAGENT, i) != 0 && I32(spell, Offsets::OFF_SPELL_REAGENT_COUNT, i) > 0)
            return true;
    }
    return false;
}

// A recipe in spell slot `slot`: its spell teaches a spell that creates an
// item with an inventory type.
bool TeachesDressable(const uint8_t *stats, int slot) {
    const uint32_t spellID = U32(stats, Offsets::OFF_ITEMSTATS_SPELL_ID, slot);
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    if (spellID == 0 || !::Spell::Lookup::CopyRecord(spellID, spell) ||
        I32(spell, Offsets::OFF_SPELL_EFFECT) != Offsets::SPELL_EFFECT_LEARN_SPELL)
        return false;
    uint32_t taughtID = U32(spell, Offsets::OFF_SPELL_EFFECT_TRIGGER_SPELL);
    if (taughtID == 0) {
        for (int i = 0; i < Offsets::ITEM_SPELL_SLOTS; ++i) {
            if (U32(stats, Offsets::OFF_ITEMSTATS_SPELL_TRIGGER, i) == Offsets::ITEM_SPELL_TRIGGER_LEARN_SPELL) {
                taughtID = U32(stats, Offsets::OFF_ITEMSTATS_SPELL_ID, i);
                break;
            }
        }
    }
    uint8_t taught[Offsets::SPELL_DBC_RECORD_SIZE];
    if (taughtID == 0 || !::Spell::Lookup::CopyRecord(taughtID, taught) ||
        I32(taught, Offsets::OFF_SPELL_EFFECT) != Offsets::SPELL_EFFECT_CREATE_ITEM)
        return false;
    return InventoryType(U32(taught, Offsets::OFF_SPELL_EFFECT_ITEM_TYPE)) != 0;
}

// The intent of the item's spell (Item::Spell::UseSpellID); Neither for none.
::Spell::Classify::Intent SpellIntent(uint32_t itemID) {
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!::Spell::Lookup::CopyRecord(Item::Spell::UseSpellID(itemID), spell))
        return ::Spell::Classify::Neither;
    return ::Spell::Classify::IntentOf(spell);
}

int __cdecl Script_GetItemFamily(void *L) {
    const uint8_t *stats = Item::Data::Stats(ItemIDArg(L, "Usage: local result = C_Item.GetItemFamily(itemInfo)"));
    if (stats == nullptr)
        Game::Lua::PushNil(L);
    else
        Game::Lua::PushNumber(L, static_cast<double>(U32(stats, Offsets::OFF_ITEMSTATS_BAG_FAMILY)));
    return 1;
}

int __cdecl Script_IsConsumableItem(void *L) {
    const uint8_t *stats =
        Item::Data::Stats(ItemIDArg(L, "Usage: local result = C_Item.IsConsumableItem(itemInfo)"));
    if (stats == nullptr)
        return PushBool(L, false);
    const uint32_t invType = U32(stats, Offsets::OFF_ITEMSTATS_INVENTORY_TYPE);
    if (invType == Offsets::INVTYPE_AMMO || invType == Offsets::INVTYPE_THROWN)
        return PushBool(L, true);
    for (int i = 0; i < Offsets::ITEM_SPELL_SLOTS; ++i) {
        if (UsesItUp(stats, i))
            return PushBool(L, true);
    }
    return PushBool(L, false);
}

int __cdecl Script_IsEquippableItem(void *L) {
    return PushBool(L, InventoryType(ItemIDArg(L, "Usage: local result = C_Item.IsEquippableItem(itemInfo)")) != 0);
}

int __cdecl Script_IsDressableItem(void *L) {
    const uint32_t itemID = ItemIDArg(L, "Usage: local result = C_Item.IsDressableItem(itemInfo)");
    if (InventoryType(itemID) != 0)
        return PushBool(L, true);
    const uint8_t *stats = Item::Data::Stats(itemID);
    if (stats == nullptr)
        return PushBool(L, false);
    for (int i = 0; i < Offsets::ITEM_SPELL_SLOTS; ++i) {
        if (TeachesDressable(stats, i))
            return PushBool(L, true);
    }
    return PushBool(L, false);
}

int __cdecl Script_IsHelpfulItem(void *L) {
    const uint32_t itemID = ItemIDArg(L, "Usage: local result = C_Item.IsHelpfulItem(itemInfo)");
    return PushBool(L, SpellIntent(itemID) == ::Spell::Classify::Helpful);
}

int __cdecl Script_IsHarmfulItem(void *L) {
    const uint32_t itemID = ItemIDArg(L, "Usage: local result = C_Item.IsHarmfulItem(itemInfo)");
    return PushBool(L, SpellIntent(itemID) == ::Spell::Classify::Harmful);
}

int __cdecl Script_ItemHasRange(void *L) {
    using MinMaxRange_t = void(__cdecl *)(void *caster, const uint8_t *record, float *min, float *max, void *target);
    const uint32_t itemID = ItemIDArg(L, "Usage: local result = C_Item.ItemHasRange(itemInfo)");
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    void *player = Unit::LocalPlayer();
    if (player == nullptr || !::Spell::Lookup::CopyRecord(Item::Spell::UseSpellID(itemID), spell))
        return PushBool(L, false);
    float minRange = 0.0f;
    float maxRange = 0.0f;
    reinterpret_cast<MinMaxRange_t>(Offsets::FUN_SPELL_GET_MIN_MAX_RANGE)(player, spell, &minRange, &maxRange, nullptr);
    // 3.80.2's test: either is at least 2^-22 from zero.
    constexpr float kEpsilon = 2.3841858e-07f;
    return PushBool(L, std::fabs(minRange) >= kEpsilon || std::fabs(maxRange) >= kEpsilon);
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemFamily", &Script_GetItemFamily);
    Game::Lua::RegisterTableFunction("C_Item", "IsConsumableItem", &Script_IsConsumableItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsEquippableItem", &Script_IsEquippableItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsDressableItem", &Script_IsDressableItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsHelpfulItem", &Script_IsHelpfulItem);
    Game::Lua::RegisterTableFunction("C_Item", "IsHarmfulItem", &Script_IsHarmfulItem);
    Game::Lua::RegisterTableFunction("C_Item", "ItemHasRange", &Script_ItemHasRange);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Traits
