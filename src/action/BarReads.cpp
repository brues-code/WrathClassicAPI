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

// The per-slot C_ActionBar reads, as 3.80.2 has them (WowClassicGM-China.exe
// 3.80.2.69496, registered by FUN_140b200d0), answered from the engine's own
// CGActionBar functions and caches (Action::Slot). The native globals
// (HasAction, GetActionCooldown, IsUsableAction, …) are not touched.
//
// Shape rules from 3.80.2:
//   - actionID is a luaIndex (Game::Lua::Arg::Index): anything but a number
//     from 0 to 4294967295 raises the usage error.
//   - A slot outside the slots returns nothing, except GetSpell (0),
//     GetItemActionOnEquipSpellID (nil) and IsHelpfulAction / IsHarmfulAction
//     (false), which read through bounded helpers. 3.80.2 has 228 slots; this
//     client has 144.
//   - IsHelpfulAction / IsHarmfulAction take useNeutral as a required bool
//     (FUN_140a6cb40 with the required flag): it must be present.
//
//   GetActionTexture        the icon path (retail answers a fileID); nil for an
//                           empty slot, as 3.80.2 pushes nil for fileID 0.
//   GetActionText           a macro's or equipment set's name, else nothing.
//   UsesActionText          the slot holds a macro or an equipment set.
//   GetActionUseCount       the item count the engine caches per slot.
//   GetActionDisplayCount(actionID [, maxDisplayCount, replacementString])
//                           a consumable or stackable action, or one with no
//                           item and a count, shows its count, or
//                           replacementString (default "*") past
//                           maxDisplayCount (default 9999). Any other shows
//                           its charges when it has 2 or more, which no
//                           action has here, so "".
//   GetActionCharges        a SpellChargeInfo with no charges (3.80.2's
//                           FUN_1417fb0b0 for no charge category).
//   GetActionChargeDuration a zero duration object.
//   GetActionCooldown       a SpellCooldownInfo (Spell::Cooldown): the item's
//                           cooldown for a slot with an item, with no category
//                           fields, else the cooldown of the spell it casts.
//   GetActionCooldownDuration(actionID [, ignoreGCD])
//                           that cooldown as a duration object.
//   IsUsableAction          isUsable = usable and not lacking resources;
//                           isLackingResources = the no-mana cache.
//   IsActionInRange(actionID [, target])
//                           CGActionBar::HasValidTarget: a bool, or nil when
//                           there is no answer (no target, no range).
//   IsItemAction            CGActionBar::GetItem is not 0, so a macro whose
//                           #showtooltip shows an item counts (3.80.2's
//                           FUN_1417faf00 is the same rule).
//   GetSpell                CGActionBar::GetSpell; 0 for none.
//   GetItemActionOnEquipSpellID
//                           the first spell of the slot's item with the
//                           on-equip trigger (FUN_1413c5c10); nil for none.
//   GetActionAutocast       autocastAllowed, autocastEnabled of a pet spell
//                           action. 3.80.2's FUN_140b1b920 tests the slot
//                           number in place of the slot's action, so it always
//                           answers false, false; this answers the pet bar's
//                           own flags, as the native GetActionAutocast does.
//   IsHelpfulAction / IsHarmfulAction(actionID, useNeutral)
//                           a spell or item action (harmful also takes an
//                           attack or ranged auto-attack action), classified
//                           by the spell it casts: helpful 1, harmful 2, else
//                           neutral, which counts when useNeutral is set.

#include "Game.h"
#include "Offsets.h"
#include "action/Slot.h"
#include "cache/Cache.h"
#include "duration/Object.h"
#include "lua/Arg.h"
#include "spell/Classify.h"
#include "spell/Cooldown.h"
#include "spell/Lookup.h"

#include <cstdint>
#include <cstdio>

namespace Action::BarReads {

namespace {

namespace Arg = Game::Lua::Arg;

constexpr int32_t kDefaultMaxDisplayCount = 9999;
constexpr const char *kDefaultReplacement = "*";

// The 0-based slot at stack[1]; false when the call returns nothing (the slot
// is outside the slots). A bad argument raises the usage error.
bool SlotArg(void *L, const char *usage, uint32_t &slot) {
    return Arg::Index(L, 1, usage, slot) && Slot::Valid(slot);
}

int PushBool(void *L, bool b) {
    Game::Lua::PushBool(L, b);
    return 1;
}

int BoolRead(void *L, const char *usage, bool (*test)(uint32_t)) {
    uint32_t slot = 0;
    return SlotArg(L, usage, slot) ? PushBool(L, test(slot)) : 0;
}

// --- Contents -------------------------------------------------------------------

int __cdecl Script_HasAction(void *L) {
    return BoolRead(L, "Usage: local hasAction = C_ActionBar.HasAction(actionID)", &Slot::HasAction);
}

int __cdecl Script_GetActionTexture(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local textureFileID = C_ActionBar.GetActionTexture(actionID)", slot))
        return 0;
    const char *texture = Slot::Texture(slot);
    if (texture != nullptr)
        Game::Lua::PushString(L, texture);
    else
        Game::Lua::PushNil(L);
    return 1;
}

int __cdecl Script_GetActionText(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local text = C_ActionBar.GetActionText(actionID)", slot))
        return 0;
    const char *text = Slot::Text(slot);
    if (text == nullptr)
        return 0;
    Game::Lua::PushString(L, text);
    return 1;
}

bool UsesText(uint32_t slot) {
    const uint32_t tag = Slot::Tag(slot);
    return Slot::Word(slot) != 0 && (tag == static_cast<uint32_t>(Offsets::ACTION_TAG_MACRO) ||
                                     tag == static_cast<uint32_t>(Offsets::ACTION_TAG_EQUIPMENT_SET));
}

int __cdecl Script_UsesActionText(void *L) {
    return BoolRead(L, "Usage: local usesActionText = C_ActionBar.UsesActionText(actionID)", &UsesText);
}

int __cdecl Script_GetSpell(void *L) {
    uint32_t slot = 0;
    Arg::Index(L, 1, "Usage: local spellID = C_ActionBar.GetSpell(actionID)", slot);
    Game::Lua::PushNumber(L, static_cast<double>(Slot::Spell(slot)));
    return 1;
}

bool IsItem(uint32_t slot) { return Slot::Item(slot) != 0; }

int __cdecl Script_IsItemAction(void *L) {
    return BoolRead(L, "Usage: local isItemAction = C_ActionBar.IsItemAction(actionID)", &IsItem);
}

int __cdecl Script_GetItemActionOnEquipSpellID(void *L) {
    uint32_t slot = 0;
    Arg::Index(L, 1, "Usage: local onEquipSpellID = C_ActionBar.GetItemActionOnEquipSpellID(actionID)", slot);
    const uint8_t *record = Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(Slot::Item(slot)));
    if (record != nullptr) {
        const auto *spells = reinterpret_cast<const int *>(record + Offsets::OFF_ITEMSTATS_SPELL_ID);
        const auto *triggers = reinterpret_cast<const int *>(record + Offsets::OFF_ITEMSTATS_SPELL_TRIGGER);
        for (int i = 0; i < Offsets::ITEMSTATS_SPELL_SLOTS; ++i) {
            if (spells[i] > 0 && triggers[i] == Offsets::ITEM_SPELLTRIGGER_ON_EQUIP) {
                Game::Lua::PushNumber(L, static_cast<double>(spells[i]));
                return 1;
            }
        }
    }
    Game::Lua::PushNil(L);
    return 1;
}

// --- Counts ---------------------------------------------------------------------

int __cdecl Script_GetActionUseCount(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local count = C_ActionBar.GetActionUseCount(actionID)", slot))
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(Slot::CachedItemCount(slot)));
    return 1;
}

int __cdecl Script_GetActionDisplayCount(void *L) {
    const char *usage = "Usage: local displayCount = C_ActionBar.GetActionDisplayCount(actionID [, "
                        "maxDisplayCount, replacementString])";
    uint32_t slot = 0;
    int32_t maxDisplayCount = kDefaultMaxDisplayCount;
    const char *replacement = kDefaultReplacement;
    Arg::Index(L, 1, usage, slot);
    Arg::Int32(L, 2, usage, maxDisplayCount, true);
    Arg::String(L, 3, usage, replacement, true);
    if (!Slot::Valid(slot))
        return 0;
    const int count = Slot::CachedItemCount(slot);
    if (!Slot::IsConsumable(slot) && !Slot::IsStackable(slot) && (Slot::Item(slot) != 0 || count < 1)) {
        Game::Lua::PushString(L, ""); // the charges branch: no action has charges
    } else if (maxDisplayCount < count) {
        Game::Lua::PushString(L, replacement);
    } else {
        char text[16];
        std::snprintf(text, sizeof text, "%d", count);
        Game::Lua::PushString(L, text);
    }
    return 1;
}

int __cdecl Script_GetActionCharges(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local chargeInfo = C_ActionBar.GetActionCharges(actionID)", slot))
        return 0;
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "currentCharges", 0);
    Game::Lua::SetFieldNumber(L, "maxCharges", 0);
    Game::Lua::SetFieldNumber(L, "cooldownStartTime", 0);
    Game::Lua::SetFieldNumber(L, "cooldownDuration", 0);
    Game::Lua::SetFieldNumber(L, "chargeModRate", 1.0);
    Game::Lua::SetFieldBool(L, "isActive", false);
    return 1;
}

int __cdecl Script_GetActionChargeDuration(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local duration = C_ActionBar.GetActionChargeDuration(actionID)", slot))
        return 0;
    Duration::Object::PushFromMs(L, 0, 0);
    return 1;
}

// --- Cooldowns ------------------------------------------------------------------

// FUN_1417fb4a0's choice, which is CGActionBar::GetCooldown's: the item's
// cooldown for a slot with an item (no category), else its spell's.
Spell::Cooldown::Info ActionCooldown(uint32_t slot) {
    if (Slot::Item(slot) != 0) {
        uint32_t start = 0, duration = 0;
        bool enabled = false;
        Slot::Cooldown(slot, &start, &duration, &enabled);
        return Spell::Cooldown::FromTimes(start, duration, enabled);
    }
    bool pet = false;
    const int spellID = Slot::Spell(slot, &pet);
    return spellID != 0 ? Spell::Cooldown::ForSpell(spellID, pet) : Spell::Cooldown::Info{};
}

int __cdecl Script_GetActionCooldown(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local cooldownInfo = C_ActionBar.GetActionCooldown(actionID)", slot))
        return 0;
    Spell::Cooldown::PushInfo(L, ActionCooldown(slot));
    return 1;
}

int __cdecl Script_GetActionCooldownDuration(void *L) {
    const char *usage = "Usage: local duration = C_ActionBar.GetActionCooldownDuration(actionID [, ignoreGCD])";
    uint32_t slot = 0;
    bool ignoreGCD = false;
    Arg::Index(L, 1, usage, slot);
    Arg::Bool(L, 2, usage, ignoreGCD, true);
    if (!Slot::Valid(slot))
        return 0;
    Spell::Cooldown::PushDuration(L, ActionCooldown(slot), ignoreGCD);
    return 1;
}

// --- State ----------------------------------------------------------------------

int __cdecl Script_IsUsableAction(void *L) {
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local isUsable, isLackingResources = C_ActionBar.IsUsableAction(actionID)", slot))
        return 0;
    const bool noMana = Slot::CachedNoMana(slot);
    Game::Lua::PushBool(L, Slot::CachedUsable(slot) && !noMana);
    Game::Lua::PushBool(L, noMana);
    return 2;
}

int __cdecl Script_IsActionInRange(void *L) {
    const char *usage = "Usage: local isInRange = C_ActionBar.IsActionInRange(actionID [, target])";
    uint32_t slot = 0;
    uint64_t target = 0;
    Arg::Index(L, 1, usage, slot);
    Arg::UnitToken(L, 2, usage, target, true);
    if (!Slot::Valid(slot))
        return 0;
    bool inRange = false;
    if (Slot::InRange(slot, target, &inRange))
        Game::Lua::PushBool(L, inRange);
    else
        Game::Lua::PushNil(L);
    return 1;
}

int __cdecl Script_HasRangeRequirements(void *L) {
    return BoolRead(L, "Usage: local hasRangeRequirements = C_ActionBar.HasRangeRequirements(actionID)",
                    &Slot::HasRange);
}

int __cdecl Script_IsCurrentAction(void *L) {
    return BoolRead(L, "Usage: local isCurrentAction = C_ActionBar.IsCurrentAction(actionID)", &Slot::IsCurrent);
}

int __cdecl Script_IsAutoRepeatAction(void *L) {
    return BoolRead(L, "Usage: local isAutoRepeatAction = C_ActionBar.IsAutoRepeatAction(actionID)",
                    &Slot::IsAutoRepeat);
}

int __cdecl Script_IsAttackAction(void *L) {
    return BoolRead(L, "Usage: local isAttackAction = C_ActionBar.IsAttackAction(actionID)", &Slot::IsAttack);
}

int __cdecl Script_IsEquippedAction(void *L) {
    return BoolRead(L, "Usage: local isEquippedAction = C_ActionBar.IsEquippedAction(actionID)",
                    &Slot::IsEquipped);
}

int __cdecl Script_IsConsumableAction(void *L) {
    return BoolRead(L, "Usage: local isConsumableAction = C_ActionBar.IsConsumableAction(actionID)",
                    &Slot::IsConsumable);
}

int __cdecl Script_IsStackableAction(void *L) {
    return BoolRead(L, "Usage: local isStackableAction = C_ActionBar.IsStackableAction(actionID)",
                    &Slot::IsStackable);
}

int __cdecl Script_GetActionAutocast(void *L) {
    using PetSpellAction_t = const uint32_t *(__cdecl *)(int spellID);
    uint32_t slot = 0;
    if (!SlotArg(L, "Usage: local autocastAllowed, autocastEnabled = C_ActionBar.GetActionAutocast(actionID)",
                 slot))
        return 0;
    bool pet = false;
    const int spellID = Slot::Spell(slot, &pet);
    const uint32_t *action =
        pet ? reinterpret_cast<PetSpellAction_t>(Offsets::FUN_PET_SPELL_ACTION)(spellID) : nullptr;
    const uint32_t flags = action != nullptr ? *action : 0;
    Game::Lua::PushBool(L, (flags & static_cast<uint32_t>(Offsets::PET_ACTION_AUTOCAST_ALLOWED)) != 0);
    Game::Lua::PushBool(L, (flags & static_cast<uint32_t>(Offsets::PET_ACTION_AUTOCAST_ENABLED)) != 0);
    return 2;
}

// --- Helpful / harmful ----------------------------------------------------------

int Classified(void *L, const char *usage, Spell::Classify::Intent wanted) {
    uint32_t slot = 0;
    bool useNeutral = false;
    Arg::Index(L, 1, usage, slot);
    Arg::Bool(L, 2, usage, useNeutral);
    const bool harmful = wanted == Spell::Classify::Harmful;
    const uint32_t tag = Slot::Tag(slot);
    const bool counts =
        Slot::Word(slot) != 0 &&
        (tag == static_cast<uint32_t>(Offsets::ACTION_TAG_SPELL) ||
         tag == static_cast<uint32_t>(Offsets::ACTION_TAG_ITEM) ||
         (harmful && (Slot::IsAttack(slot) || Slot::IsRangedAttack(slot))));
    bool answer = false;
    if (counts) {
        Spell::Classify::Intent intent = Spell::Classify::Neither;
        uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
        const int spellID = Slot::Spell(slot);
        if (spellID > 0 && Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record))
            intent = Spell::Classify::IntentOf(record);
        answer = intent == wanted || (intent == Spell::Classify::Neither && useNeutral);
    }
    return PushBool(L, answer);
}

int __cdecl Script_IsHelpfulAction(void *L) {
    return Classified(L, "Usage: local isHelpful = C_ActionBar.IsHelpfulAction(actionID, useNeutral)",
                      Spell::Classify::Helpful);
}

int __cdecl Script_IsHarmfulAction(void *L) {
    return Classified(L, "Usage: local isHarmful = C_ActionBar.IsHarmfulAction(actionID, useNeutral)",
                      Spell::Classify::Harmful);
}

void RegisterLuaFunctions() {
    const struct {
        const char *name;
        Game::Lua::CFunction fn;
    } kReads[] = {
        {"HasAction", &Script_HasAction},
        {"GetActionTexture", &Script_GetActionTexture},
        {"GetActionText", &Script_GetActionText},
        {"UsesActionText", &Script_UsesActionText},
        {"GetSpell", &Script_GetSpell},
        {"IsItemAction", &Script_IsItemAction},
        {"GetItemActionOnEquipSpellID", &Script_GetItemActionOnEquipSpellID},
        {"GetActionUseCount", &Script_GetActionUseCount},
        {"GetActionDisplayCount", &Script_GetActionDisplayCount},
        {"GetActionCharges", &Script_GetActionCharges},
        {"GetActionChargeDuration", &Script_GetActionChargeDuration},
        {"GetActionCooldown", &Script_GetActionCooldown},
        {"GetActionCooldownDuration", &Script_GetActionCooldownDuration},
        {"IsUsableAction", &Script_IsUsableAction},
        {"IsActionInRange", &Script_IsActionInRange},
        {"HasRangeRequirements", &Script_HasRangeRequirements},
        {"IsCurrentAction", &Script_IsCurrentAction},
        {"IsAutoRepeatAction", &Script_IsAutoRepeatAction},
        {"IsAttackAction", &Script_IsAttackAction},
        {"IsEquippedAction", &Script_IsEquippedAction},
        {"IsConsumableAction", &Script_IsConsumableAction},
        {"IsStackableAction", &Script_IsStackableAction},
        {"GetActionAutocast", &Script_GetActionAutocast},
        {"IsHelpfulAction", &Script_IsHelpfulAction},
        {"IsHarmfulAction", &Script_IsHarmfulAction},
    };
    for (const auto &r : kReads)
        Game::Lua::RegisterTableFunction("C_ActionBar", r.name, r.fn);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Action::BarReads
