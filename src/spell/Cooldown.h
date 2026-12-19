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

// The SpellCooldownInfo table and the cooldown duration object 3.80.2 builds
// for C_Spell and C_ActionBar, in engine milliseconds on the GetTime() clock.
namespace Spell::Cooldown {

struct Info {
    uint32_t startMs = 0;
    uint32_t durationMs = 0;
    bool enabled = false;
    bool found = false;         // a cooldown runs or is on hold
    int activeCategory = 0;     // the category that set the cooldown; 0 for none
    uint32_t remainingMs = 0;   // until the cooldown ends; 0 when none runs

    // isOnGCD, which the table carries only with an activeCategory.
    bool OnGCD() const;
};

// The spell's cooldown, from the player's spell history or the pet's.
Info ForSpell(int spellID, bool pet);

// A cooldown no category set, such as an item's.
Info FromTimes(uint32_t startMs, uint32_t durationMs, bool enabled);

// Whether the spell is the pet's: in its spellbook or on its bar.
bool IsPetSpell(int spellID);

// Pushes a new SpellCooldownInfo table.
void PushInfo(void *L, const Info &info);

// Pushes a duration object of the cooldown: zero when it is not active, or
// when `ignoreGCD` and it is the global cooldown.
void PushDuration(void *L, const Info &info, bool ignoreGCD);

} // namespace Spell::Cooldown
