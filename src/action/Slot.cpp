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

// Every answer is the engine's own CGActionBar function or cache (Offsets.h,
// "C_ActionBar"). The slot is bounded here, before the call, because
// HasAction does not bound it itself.

#include "action/Slot.h"

#include "Offsets.h"

#include <cstdint>

namespace Action::Slot {

namespace {

using SlotTest_t = int(__cdecl *)(uint32_t slot);
using GetSpell_t = int(__cdecl *)(uint32_t slot, int *petSpell);
using GetTexture_t = const char *(__cdecl *)(uint32_t slot);
using HasValidTarget_t = int(__cdecl *)(uint32_t slot, uint64_t target, int *inRange);
using ByID_t = const uint8_t *(__cdecl *)(uint32_t id);

template <typename T> const T *Array(uintptr_t address) { return reinterpret_cast<const T *>(address); }

bool Test(uintptr_t fn, uint32_t slot) { return Valid(slot) && reinterpret_cast<SlotTest_t>(fn)(slot) != 0; }

const char *NameAt(uintptr_t byID, uint32_t id, uint32_t offset) {
    const uint8_t *record = reinterpret_cast<ByID_t>(byID)(id);
    return record != nullptr ? reinterpret_cast<const char *>(record + offset) : nullptr;
}

} // namespace

bool Valid(uint32_t slot) { return slot < static_cast<uint32_t>(Offsets::NUM_ACTION_SLOTS); }

uint32_t Word(uint32_t slot) { return Valid(slot) ? Array<uint32_t>(Offsets::VAR_ACTIONBAR_SLOTS)[slot] : 0; }

uint32_t Tag(uint32_t slot) { return Word(slot) & static_cast<uint32_t>(Offsets::ACTION_TAG_MASK); }

int Spell(uint32_t slot, bool *pet) {
    int petSpell = 0;
    const int spellID =
        Valid(slot) ? reinterpret_cast<GetSpell_t>(Offsets::FUN_ACTIONBAR_GET_SPELL)(slot, &petSpell) : 0;
    if (pet != nullptr)
        *pet = petSpell != 0;
    return spellID;
}

int Item(uint32_t slot) {
    return Valid(slot) ? reinterpret_cast<SlotTest_t>(Offsets::FUN_ACTIONBAR_GET_ITEM)(slot) : 0;
}

bool HasAction(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_HAS_ACTION, slot); }

const char *Texture(uint32_t slot) {
    return Valid(slot) ? reinterpret_cast<GetTexture_t>(Offsets::FUN_ACTIONBAR_GET_TEXTURE)(slot) : nullptr;
}

const char *Text(uint32_t slot) {
    const uint32_t word = Word(slot);
    if (word == 0)
        return nullptr;
    const uint32_t tag = word & static_cast<uint32_t>(Offsets::ACTION_TAG_MASK);
    if (tag == static_cast<uint32_t>(Offsets::ACTION_TAG_MACRO))
        return NameAt(Offsets::FUN_MACRO_BY_ID, word & static_cast<uint32_t>(Offsets::ACTION_MASK_MACRO_ID),
                      Offsets::OFF_MACRO_NAME);
    if (tag == static_cast<uint32_t>(Offsets::ACTION_TAG_EQUIPMENT_SET)) {
        const uint32_t setID = static_cast<uint32_t>(
            reinterpret_cast<SlotTest_t>(Offsets::FUN_ACTIONBAR_GET_EQUIPMENT_SET_ID)(slot));
        return NameAt(Offsets::FUN_EQUIPMENT_SET_BY_ID, setID, Offsets::OFF_EQUIPMENT_SET_NAME);
    }
    return nullptr;
}

bool HasRange(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_HAS_RANGE, slot); }
bool IsAttack(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_ATTACK, slot); }
bool IsRangedAttack(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_RANGED_ATTACK, slot); }
bool IsAutoRepeat(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_AUTO_REPEAT, slot); }
bool IsCurrent(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_CURRENT, slot); }
bool IsEquipped(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_EQUIPPED, slot); }
bool IsConsumable(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_CONSUMABLE, slot); }
bool IsStackable(uint32_t slot) { return Test(Offsets::FUN_ACTIONBAR_IS_STACKABLE, slot); }

bool InRange(uint32_t slot, uint64_t target, bool *inRange) {
    int result = 0;
    if (!Valid(slot) ||
        reinterpret_cast<HasValidTarget_t>(Offsets::FUN_ACTIONBAR_HAS_VALID_TARGET)(slot, target, &result) == 0)
        return false;
    *inRange = result != 0;
    return true;
}

void Cooldown(uint32_t slot, uint32_t *startMs, uint32_t *durationMs, bool *enabled) {
    using GetCooldown_t = void(__cdecl *)(uint32_t slot, uint32_t *start, uint32_t *duration, uint32_t *enable);
    uint32_t start = 0, duration = 0, enable = 0;
    if (Valid(slot))
        reinterpret_cast<GetCooldown_t>(Offsets::FUN_ACTIONBAR_GET_COOLDOWN)(slot, &start, &duration, &enable);
    *startMs = start;
    *durationMs = duration;
    *enabled = enable != 0;
}

bool CachedUsable(uint32_t slot) { return Valid(slot) && Array<int>(Offsets::VAR_ACTIONBAR_SLOT_USABLE)[slot] != 0; }

bool CachedNoMana(uint32_t slot) { return Valid(slot) && Array<int>(Offsets::VAR_ACTIONBAR_SLOT_NO_MANA)[slot] != 0; }

int CachedItemCount(uint32_t slot) {
    return Valid(slot) ? Array<int>(Offsets::VAR_ACTIONBAR_SLOT_ITEM_COUNT)[slot] : 0;
}

} // namespace Action::Slot
