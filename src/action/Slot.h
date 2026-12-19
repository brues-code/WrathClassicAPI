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

// An action slot as the engine's CGActionBar keeps it. `slot` is 0-based;
// every function answers 0, false or null for a slot outside the 144 slots.
namespace Action::Slot {

bool Valid(uint32_t slot);

// The slot's action word: Offsets::ACTION_TAG_* in the top nibble, 0 empty.
uint32_t Word(uint32_t slot);
uint32_t Tag(uint32_t slot);

// The spell the slot casts: its spell, its macro's spell, its item's use
// spell or its pet action's spell, 0 for none. `pet` says it is a pet spell.
int Spell(uint32_t slot, bool *pet = nullptr);

// The slot's item: an item action's, or the one a macro's #showtooltip shows.
int Item(uint32_t slot);

bool HasAction(uint32_t slot);
// The icon path, null for an empty slot. Valid until the next call.
const char *Texture(uint32_t slot);
// A macro's name or an equipment set's name, null for any other action.
const char *Text(uint32_t slot);

bool HasRange(uint32_t slot);
bool IsAttack(uint32_t slot);
bool IsRangedAttack(uint32_t slot);
bool IsAutoRepeat(uint32_t slot);
bool IsCurrent(uint32_t slot);
bool IsEquipped(uint32_t slot);
bool IsConsumable(uint32_t slot);
bool IsStackable(uint32_t slot);

// The range answer for the slot's spell against `target` (0: the macro's
// unit, else the target). False when there is none to give.
bool InRange(uint32_t slot, uint64_t target, bool *inRange);

// The slot's cooldown as the engine reads it: its item's, else its spell's.
// `enabled` is false when the slot has neither.
void Cooldown(uint32_t slot, uint32_t *startMs, uint32_t *durationMs, bool *enabled);

// The usable and lacking-resources pair the engine caches for the slot.
bool CachedUsable(uint32_t slot);
bool CachedNoMana(uint32_t slot);
// The count of the slot's item the engine caches for the slot.
int CachedItemCount(uint32_t slot);

} // namespace Action::Slot
