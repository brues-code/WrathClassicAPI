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

// The enchant item context, as the Forever client (1.60.1.70938) has it:
// `C_Spell.TargetSpellIsEnchanting`, `C_Spell.GetTargetSpellID`,
// `C_Item.DoesItemMatchTargetEnchantingSpell`, and the events
// `ENCHANT_SPELL_SELECTED` / `UPDATE_SPELL_TARGET_ITEM_CONTEXT`. 3.80.2
// registers the events and fires neither, has no string for the match or
// GetTargetSpellID, and its TargetSpellIsEnchanting always pushes false.
// ClassicAPI has the same set (src/spell/TargetItem.cpp).
//
// Forever's functions:
//   - GetTargetSpellID (0x1415EE280): the ID of the spell waiting for a
//     target, of any kind, else 0.
//   - TargetSpellIsEnchanting (0x1415F79F0 → 0x141EFDEC0 → 0x141EFDF40): that
//     spell has an enchant effect (53, 54, 156, 301 or 360), whether or not
//     it wants an item.
//   - DoesItemMatchTargetEnchantingSpell (0x141170800 → 0x141EFDC20): the
//     item location must hold an item, else the usage error. Then false
//     unless a spell waits. A charter never matches. The spell's equipped
//     item class and subclass mask, then its inventory type mask, must take
//     the item. Then the enchant's item level range (0x141EF2FE0). Nothing
//     asks that the spell enchant.
// The item rules here are 3.3.5's own, the ones its client makes before it
// sends an item target: the enchant leg of the item click
// (CGGameUI::CastItemSpell 0x005210D0), whose vellum exception stands where
// Forever has an item flag, and the level test (0x007FFB60), which reads the
// spell's BaseLevel and MaxLevel where Forever reads the enchantment's.
// 3.3.5's effects 53, 54 and 156 are Forever's; 301 and 360 do not exist.
//
// Forever fires the events so:
//   - its world frame's per-frame update (0x141C774C0) fires
//     ENCHANT_SPELL_SELECTED when the spell waiting for a target has an
//     enchant effect (0x141EFDF40) and is not the spell it last fired for.
//     That memory resets whenever the waiting spell changes, none included,
//     so each use fires once. It runs while the cvar
//     spellContextBasedCursorEnabled is on (its default); the cvar also
//     switches spell cursors this client does not have.
//   - its cast-end handler (0x141EE8B20; a bound, cancelled or failed cast)
//     fires UPDATE_SPELL_TARGET_ITEM_CONTEXT when the cast that ended is the
//     one waiting for a target, right after it clears that state and resets
//     the cursor. For any such spell, not only an enchant.
//
// 3.3.5 holds the waiting spell at VAR_SPELL_TARGETING_CAST, and every clear
// of it is followed at once by FUN_INPUT_CONTROL_UPDATE_MOUSE_MODE, as its
// start is. A post-hook there fires the update when the spell it saw waiting
// is gone. The frame tick fires the selection, and keeps that sight in step
// across the one clear without the call (Spell_C_Initialize, at login).

#include "Game.h"
#include "Offsets.h"
#include "cache/Cache.h"
#include "event/Custom.h"
#include "item/Class.h"
#include "item/Dbc.h"
#include "item/ID.h"
#include "item/Location.h"
#include "object/Object.h"
#include "spell/Lookup.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Spell::ItemContext {

namespace {

using Object::Read;

constexpr const char *kSelected = "ENCHANT_SPELL_SELECTED";
constexpr const char *kContext = "UPDATE_SPELL_TARGET_ITEM_CONTEXT";
const Event::Custom::AutoReserve _reserveSelected{kSelected};
const Event::Custom::AutoReserve _reserveContext{kContext};

const void *WaitingCast() {
    return *reinterpret_cast<const void *const *>(static_cast<uintptr_t>(Offsets::VAR_SPELL_TARGETING_CAST));
}

uint32_t WaitingSpell() {
    const void *cast = WaitingCast();
    return cast != nullptr ? Read<uint32_t>(cast, Offsets::OFF_PENDING_CAST_SPELL_ID) : 0;
}

int32_t Effect(const uint8_t *spell, int i) { return Read<int32_t>(spell, Offsets::OFF_SPELL_EFFECT + i * 4); }

bool IsEnchantEffect(int32_t effect) {
    return effect == Offsets::SPELL_EFFECT_ENCHANT_ITEM || effect == Offsets::SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY ||
           effect == Offsets::SPELL_EFFECT_ENCHANT_ITEM_PRISMATIC;
}

bool Enchants(uint32_t spellID) {
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    if (spellID == 0 || !Spell::Lookup::CopyRecord(spellID, spell))
        return false;
    for (int i = 0; i < 3; ++i) {
        if (IsEnchantEffect(Effect(spell, i)))
            return true;
    }
    return false;
}

uint32_t Field(const uint8_t *row, uintptr_t offset) { return row != nullptr ? Read<uint32_t>(row, offset) : 0; }

// An enchant effect whose misc B names this trade-goods subclass (a vellum)
// puts the enchant on it whatever the masks say.
bool IsVellumFor(const uint8_t *spell, uint32_t itemClass, uint32_t itemSubClass) {
    if (itemClass != Offsets::ITEM_CLASS_TRADE_GOODS ||
        Item::Class::SubClassRecord(itemClass, itemSubClass) == nullptr)
        return false;
    for (int i = 0; i < 3; ++i) {
        if (IsEnchantEffect(Effect(spell, i)) &&
            Read<uint32_t>(spell, Offsets::OFF_SPELL_EFFECT_MISC_VALUE_B + i * 4) == itemSubClass)
            return true;
    }
    return false;
}

// Whether the spell `cast` waits with can be put on `item`.
bool ItemMatches(const void *cast, const uint8_t *item) {
    uint8_t spell[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(Read<uint32_t>(cast, Offsets::OFF_PENDING_CAST_SPELL_ID), spell))
        return false;
    const uint32_t itemID = static_cast<uint32_t>(Item::ID::FromCGItem(item));
    if ((Field(Cache::Record(Cache::KIND_ITEM, itemID), Offsets::OFF_ITEMSTATS_FLAGS) & Offsets::ITEM_FLAG_PETITION) !=
        0)
        return false;
    const uint8_t *row = Item::Dbc::GetRecord(itemID);
    const uint32_t itemClass = Field(row, Offsets::OFF_ITEMDBC_CLASS);
    const uint32_t itemSubClass = Field(row, Offsets::OFF_ITEMDBC_SUBCLASS);
    if (!IsVellumFor(spell, itemClass, itemSubClass)) {
        const uint32_t subMask = Read<uint32_t>(spell, Offsets::OFF_SPELL_EQUIPPED_ITEM_SUBCLASS_MASK);
        if (subMask != 0 && (Read<uint32_t>(spell, Offsets::OFF_SPELL_EQUIPPED_ITEM_CLASS) != itemClass ||
                             (subMask & (1u << (itemSubClass & 0x1F))) == 0))
            return false;
        const uint32_t invMask = Read<uint32_t>(spell, Offsets::OFF_SPELL_EQUIPPED_ITEM_INV_TYPE_MASK);
        if (invMask != 0 && (invMask & (1u << (Field(row, Offsets::OFF_ITEMDBC_INVENTORY_TYPE) & 0x1F))) == 0)
            return false;
    }
    using CheckItemRequirement_t = bool(__cdecl *)(const void *cast, const uint8_t *spell, uint32_t guidLo,
                                                   uint32_t guidHi, int32_t *reason);
    const uint64_t guid = Item::ID::GuidOf(item);
    int32_t reason = 0;
    return reinterpret_cast<CheckItemRequirement_t>(Offsets::FUN_SPELL_CHECK_ITEM_REQUIREMENT)(
        cast, spell, static_cast<uint32_t>(guid), static_cast<uint32_t>(guid >> 32), &reason);
}

int __cdecl Script_TargetSpellIsEnchanting(void *L) {
    Game::Lua::PushBool(L, Enchants(WaitingSpell()));
    return 1;
}

int __cdecl Script_GetTargetSpellID(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(WaitingSpell()));
    return 1;
}

int __cdecl Script_DoesItemMatchTargetEnchantingSpell(void *L) {
    const uint8_t *item = Item::Location::RequireItem(
        L, 1, "Usage: local matchesTargetEnchantingSpell = C_Item.DoesItemMatchTargetEnchantingSpell(itemLoc)");
    const void *cast = WaitingCast();
    Game::Lua::PushBool(L, cast != nullptr && ItemMatches(cast, item));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "TargetSpellIsEnchanting", &Script_TargetSpellIsEnchanting);
    Game::Lua::RegisterTableFunction("C_Spell", "GetTargetSpellID", &Script_GetTargetSpellID);
    Game::Lua::RegisterTableFunction("C_Item", "DoesItemMatchTargetEnchantingSpell",
                                     &Script_DoesItemMatchTargetEnchantingSpell);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

void Fire(const char *name) { Event::Custom::Fire(Event::Custom::Lookup(name), ""); }

// Whether a spell was waiting for a target when last looked at.
bool g_waiting = false;

using UpdateMouseMode_t = void(__fastcall *)(void *input, void *edx, int force);
UpdateMouseMode_t g_original = nullptr;

void __fastcall UpdateMouseMode_h(void *input, void *edx, int force) {
    g_original(input, edx, force);
    const bool waiting = WaitingCast() != nullptr;
    const bool ended = g_waiting && !waiting;
    g_waiting = waiting;
    if (ended)
        Fire(kContext);
}

const Game::HookAutoRegister _hook{Offsets::FUN_INPUT_CONTROL_UPDATE_MOUSE_MODE,
                                   reinterpret_cast<void *>(&UpdateMouseMode_h),
                                   reinterpret_cast<void **>(&g_original)};

// The spell last seen waiting, 0 for none.
uint32_t g_waitingSpell = 0;

void OnFrame() {
    const uint32_t spellID = WaitingSpell();
    g_waiting = WaitingCast() != nullptr;
    if (spellID == g_waitingSpell)
        return;
    g_waitingSpell = spellID;
    if (Enchants(spellID))
        Fire(kSelected);
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

} // namespace

} // namespace Spell::ItemContext
