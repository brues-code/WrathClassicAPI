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

#pragma once

#include <cstdint>

// Shared aura-table primitives consumed by `C_UnitAuras.*`. 3.3.5 stores
// per-aura state (duration, expiration, caster GUID, stacks) directly on each
// `CGUnit` for every unit, so a walk is a flat scan of the aura-entry array at
// `unit + 0xC50`; "slot" here is the unfiltered linear index into that array.
//
// The array holds every aura the server ever applied, including ones the
// client's own buff frame never shows an icon for — secondary-skill tracking
// (Find Herbs, ...) and stance/shapeshift-form auras (Defensive Stance, ...).
// Every enumeration here skips those unless the filter asks for them (the
// `HIDDEN` token).

namespace Aura::Data {

// A parsed aura filter string. The tokens are 3.80's, split on spaces and
// `|` and matched without regard to case: HELPFUL / HARMFUL (the last one
// wins; HELPFUL when neither is given), PLAYER, RAID, CANCELABLE,
// NOT_CANCELABLE, and INCLUDE_NAME_PLATE_ONLY (no aura is nameplate-only
// here, so it changes nothing). HIDDEN is ours: it keeps the auras the buff
// frame never shows. Unknown tokens are ignored.
struct Filter {
    bool harmful = false;
    bool polarityGiven = false; // HELPFUL or HARMFUL was named
    bool player = false;        // cast by the player, their pet, or their charm
    bool raid = false;          // a buff the player can cast / a debuff the player can dispel
    bool cancelable = false;    // only auras the player can cancel
    bool notCancelable = false; // only auras the player cannot cancel
    bool includeHidden = false;
};

// Parses `filter` (null or empty = HELPFUL).
Filter ParseFilter(const char *filter);

// How a resolved aura is emitted onto the Lua stack. `Table` builds the
// `AuraData` table (net stack +1); `Positional` pushes the 15-value
// `UnitAura` tuple (net stack +15) with no table allocation, for the
// accessors that avoid the per-call GC churn. Selection and field
// resolution are identical for both — only the terminal leaf differs.
enum class Emit { Table, Positional };

// Number of values `Emit::Positional` pushes.
constexpr int POSITIONAL_COUNT = 15;

// Number of aura entries on `unit`. Walks the inline-vs-overflow
// switch at `unit + OFF_CGUNIT_AURA_INLINE_COUNT`. Returns 0 for
// a null unit pointer.
int SlotCount(const uint8_t *unit);

// Linear pointer into the aura-entry array. Returns nullptr for
// out-of-range slots or a null unit; the entry may be empty.
const uint8_t *EntryAt(const uint8_t *unit, int slot);

// True iff the slot holds a live aura (non-zero spellID, at least one
// effect bit). Empty slots between populated ones are legal.
bool IsSlotPopulated(const uint8_t *unit, int slot);

// `oneBasedIndex`-th live aura on `unit` matching `filter`, or -1.
int FindNthSlot(const uint8_t *unit, int oneBasedIndex, const Filter &filter);

// First live slot with the given spellID matching `filter`, or -1. A null
// `filter` matches either polarity and hidden auras too.
int FindSlotBySpellID(const uint8_t *unit, uint32_t spellID, const Filter *filter);

// First live slot at or after `fromSlot` matching `filter`, or -1 when the
// array holds no more. The enumeration primitive behind GetAuraSlots and
// GetUnitAuras: walking it is linear in the aura count, where repeated
// `FindNthSlot` calls re-walk from slot 0 for every index.
int NextSlot(const uint8_t *unit, int fromSlot, const Filter &filter);

// Emits the aura in the populated slot at `unit + slot` onto the Lua stack:
// the `AuraData` table for `Emit::Table` (net stack +1), or the 15-value
// `UnitAura` tuple for `Emit::Positional` (net stack +15). Caller is
// responsible for having validated that the slot is populated.
//
// The positional tuple carries the same values as the table, in `UnitAura`
// order: name, icon, count, dispelType, duration, expirationTime,
// sourceUnit, isStealable, nameplateShowPersonal, spellId, canApplyAura,
// isBossDebuff, castByPlayer, nameplateShowAll, timeMod.
//
// Table fields carrying real data:
//   name, icon, applications, spellId, dispelName, isHelpful, isHarmful,
//   duration, expirationTime, sourceUnit, isFromPlayerOrPlayerPet,
//   isStealable, isRaid, canActivePlayerDispel, auraInstanceID
//   (Aura::Instance)
//
// Fields with no 3.3.5 source carry AuraData's defaults: points={},
// timeMod=1, isBossAura, isNameplateOnly, nameplateShowAll,
// nameplateShowPersonal, hideOnPartyFrames, canApplyAura, isTankRoleAura,
// isHealerRoleAura, isDPSRoleAura = false.
void Push(void *L, const uint8_t *unit, int slot, Emit emit = Emit::Table);

// `Push` for a slot id that came from an enumeration and may since have gone
// stale: pushes the aura and returns true when the slot still holds a live
// one, or pushes nothing and returns false when it doesn't (caller pushes
// nil). Slot ids are plain aura-array indices, so the fetch is a direct read.
bool PushBySlot(void *L, const uint8_t *unit, int slot, Emit emit);

} // namespace Aura::Data
