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

// Where a spell or a pet action sits on the bars, and 3.80.2's pet autocast
// and gear outfit action reads (WowClassicGM-China.exe 3.80.2.69496).
//
//   FindSpellActionButtons(spellID)   the 1-based slots holding the spell, as
//                                     a table, or nothing when none does.
//   HasSpellActionButtons(spellID)    whether any slot does.
//   IsOnBarOrSpecialBar(spellID)      the same, or the spell is on the stance
//                                     and form bar (FUN_140b1f550 reads the
//                                     spellbook's shapeshift list).
//     A slot holds the spell when it is a spell or a macro action and the spell
//     it casts (CGActionBar::GetSpell) is the spell (FUN_14175d650). An item
//     that casts it does not count. 3.80.2 also matches the spell's override;
//     this client has no per-spell overrides.
//
//   GetPetActionPetBarIndices(petActionID)
//                                     the 1-based pet bar slots whose PetAction
//                                     word, without its autocast bits, is
//                                     petActionID, as a table, or nothing
//                                     (FUN_14175d7b0); none without a pet.
//   HasPetActionPetBarIndices(petActionID)
//                                     whether any is.
//   FindPetActionButtons / HasPetActionButtons(petActionID)
//                                     nothing / false: 3.80.2 reads the
//                                     argument and finds no slot.
//   IsAutoCastPetAction / IsEnabledAutoCastPetAction(slotID)
//                                     false; ToggleAutoCastPetAction(slotID)
//                                     does nothing (3.80.2 reads the argument
//                                     only).
//   IsEquippedGearOutfitAction(slotID) the slot holds spell 1247917, the gear
//                                     outfit spell (FUN_140b1f030). No spell
//                                     here has that ID.
//
// spellID is a spellIdentifier (Spell::Arg); petActionID a uint32; slotID a
// luaIndex.

#include "Game.h"
#include "Offsets.h"
#include "action/Slot.h"
#include "lua/Arg.h"
#include "spell/Arg.h"

#include <cstdint>

namespace Action::Find {

namespace {

namespace Arg = Game::Lua::Arg;

constexpr int kGearOutfitSpell = 1247917;

// Pushes `count` 0-based indices as a table of 1-based ones.
void PushIndices(void *L, const uint32_t *indices, int count) {
    Game::Lua::CreateTable(L, count, 0);
    for (int i = 0; i < count; ++i) {
        Game::Lua::PushNumber(L, static_cast<double>(indices[i] + 1));
        Game::Lua::RawSetI(L, -2, i + 1);
    }
}

bool SlotHolds(uint32_t slot, int spellID) {
    const uint32_t tag = Slot::Tag(slot);
    return Slot::Word(slot) != 0 &&
           (tag == static_cast<uint32_t>(Offsets::ACTION_TAG_SPELL) ||
            tag == static_cast<uint32_t>(Offsets::ACTION_TAG_MACRO)) &&
           Slot::Spell(slot) == spellID;
}

// The slots holding the spell, up to `max`.
int SpellSlots(int spellID, uint32_t *out, int max) {
    int count = 0;
    for (uint32_t slot = 0; slot < static_cast<uint32_t>(Offsets::NUM_ACTION_SLOTS) && count < max; ++slot) {
        if (SlotHolds(slot, spellID))
            out[count++] = slot;
    }
    return count;
}

bool OnFormBar(int spellID) {
    const int count = *reinterpret_cast<const int *>(static_cast<uintptr_t>(Offsets::VAR_SHAPESHIFT_SPELL_COUNT));
    const auto *data = *reinterpret_cast<const uint8_t *const *>(
        static_cast<uintptr_t>(Offsets::VAR_SHAPESHIFT_SPELL_DATA));
    for (int i = 0; data != nullptr && i < count; ++i) {
        if (*reinterpret_cast<const int *>(data + i * Offsets::SHAPESHIFT_SPELL_STRIDE) == spellID)
            return true;
    }
    return false;
}

// The pet bar slots holding the pet action, up to NUM_PET_ACTION_SLOTS.
int PetBarSlots(uint32_t petActionID, uint32_t *out) {
    using PetActionAt_t = const uint32_t *(__cdecl *)(uint32_t index);
    int count = 0;
    for (uint32_t i = 0; i < static_cast<uint32_t>(Offsets::NUM_PET_ACTION_SLOTS); ++i) {
        const uint32_t *action = reinterpret_cast<PetActionAt_t>(Offsets::FUN_PET_ACTION_AT)(i);
        if (action != nullptr && ((petActionID ^ *action) & Offsets::PET_ACTION_MASK_ACTION) == 0)
            out[count++] = i;
    }
    return count;
}

int __cdecl Script_FindSpellActionButtons(void *L) {
    const int spellID =
        Spell::Arg::ResolveSpellID(L, 1, "Usage: local slots = C_ActionBar.FindSpellActionButtons(spellID)");
    uint32_t slots[Offsets::NUM_ACTION_SLOTS];
    const int count = SpellSlots(spellID, slots, Offsets::NUM_ACTION_SLOTS);
    if (count == 0)
        return 0;
    PushIndices(L, slots, count);
    return 1;
}

int __cdecl Script_HasSpellActionButtons(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(
        L, 1, "Usage: local hasSpellActionButtons = C_ActionBar.HasSpellActionButtons(spellID)");
    uint32_t slot = 0;
    Game::Lua::PushBool(L, SpellSlots(spellID, &slot, 1) != 0);
    return 1;
}

int __cdecl Script_IsOnBarOrSpecialBar(void *L) {
    const int spellID = Spell::Arg::ResolveSpellID(
        L, 1, "Usage: local isOnBarOrSpecialBar = C_ActionBar.IsOnBarOrSpecialBar(spellID)");
    uint32_t slot = 0;
    Game::Lua::PushBool(L, SpellSlots(spellID, &slot, 1) != 0 || OnFormBar(spellID));
    return 1;
}

int __cdecl Script_GetPetActionPetBarIndices(void *L) {
    uint32_t petActionID = 0;
    Arg::UInt32(L, 1, "Usage: local slots = C_ActionBar.GetPetActionPetBarIndices(petActionID)", petActionID);
    uint32_t slots[Offsets::NUM_PET_ACTION_SLOTS];
    const int count = PetBarSlots(petActionID, slots);
    if (count == 0)
        return 0;
    PushIndices(L, slots, count);
    return 1;
}

int __cdecl Script_HasPetActionPetBarIndices(void *L) {
    uint32_t petActionID = 0;
    Arg::UInt32(L, 1,
                "Usage: local hasPetActionPetBarIndices = C_ActionBar.HasPetActionPetBarIndices(petActionID)",
                petActionID);
    uint32_t slots[Offsets::NUM_PET_ACTION_SLOTS];
    Game::Lua::PushBool(L, PetBarSlots(petActionID, slots) != 0);
    return 1;
}

int __cdecl Script_FindPetActionButtons(void *L) {
    uint32_t petActionID = 0;
    Arg::UInt32(L, 1, "Usage: local slots = C_ActionBar.FindPetActionButtons(petActionID)", petActionID);
    return 0;
}

int __cdecl Script_HasPetActionButtons(void *L) {
    uint32_t petActionID = 0;
    Arg::UInt32(L, 1, "Usage: local hasPetActionButtons = C_ActionBar.HasPetActionButtons(petActionID)",
                petActionID);
    Game::Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_IsAutoCastPetAction(void *L) {
    uint32_t slot = 0;
    Arg::Index(L, 1, "Usage: local isAutoCastPetAction = C_ActionBar.IsAutoCastPetAction(slotID)", slot);
    Game::Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_IsEnabledAutoCastPetAction(void *L) {
    uint32_t slot = 0;
    Arg::Index(L, 1, "Usage: local isEnabledAutoCastPetAction = C_ActionBar.IsEnabledAutoCastPetAction(slotID)",
               slot);
    Game::Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_ToggleAutoCastPetAction(void *L) {
    uint32_t slot = 0;
    Arg::Index(L, 1, "Usage: C_ActionBar.ToggleAutoCastPetAction(slotID)", slot);
    return 0;
}

int __cdecl Script_IsEquippedGearOutfitAction(void *L) {
    uint32_t slot = 0;
    Arg::Index(L, 1,
               "Usage: local isEquippedGearOutfitAction = C_ActionBar.IsEquippedGearOutfitAction(slotID)", slot);
    const uint32_t word = Slot::Word(slot);
    Game::Lua::PushBool(L, word != 0 && Slot::Tag(slot) == static_cast<uint32_t>(Offsets::ACTION_TAG_SPELL) &&
                               static_cast<int>(word) == kGearOutfitSpell);
    return 1;
}

void RegisterLuaFunctions() {
    const struct {
        const char *name;
        Game::Lua::CFunction fn;
    } kFunctions[] = {
        {"FindSpellActionButtons", &Script_FindSpellActionButtons},
        {"HasSpellActionButtons", &Script_HasSpellActionButtons},
        {"IsOnBarOrSpecialBar", &Script_IsOnBarOrSpecialBar},
        {"GetPetActionPetBarIndices", &Script_GetPetActionPetBarIndices},
        {"HasPetActionPetBarIndices", &Script_HasPetActionPetBarIndices},
        {"FindPetActionButtons", &Script_FindPetActionButtons},
        {"HasPetActionButtons", &Script_HasPetActionButtons},
        {"IsAutoCastPetAction", &Script_IsAutoCastPetAction},
        {"IsEnabledAutoCastPetAction", &Script_IsEnabledAutoCastPetAction},
        {"ToggleAutoCastPetAction", &Script_ToggleAutoCastPetAction},
        {"IsEquippedGearOutfitAction", &Script_IsEquippedGearOutfitAction},
    };
    for (const auto &f : kFunctions)
        Game::Lua::RegisterTableFunction("C_ActionBar", f.name, f.fn);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Action::Find
