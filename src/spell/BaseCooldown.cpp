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

// `cooldownMS, gcdMS = GetSpellBaseCooldown(spell)`, as 3.80.2 has it
// (0x141754880): the spell's cooldown and global cooldown in milliseconds,
// before talents, items and haste change them.
//
//   - cooldownMS is the larger of the recovery time and the category recovery
//     time; gcdMS is the start recovery time. Both are 0 for a spell with no
//     cooldown data.
//   - The spell is a spellID, a (slot, bookType) pair or a spell name or link
//     (Spell::Arg::ResolveSpellOrBookSlot). A spell that does not exist
//     returns nothing.

#include "Game.h"
#include "Offsets.h"
#include "spell/Arg.h"
#include "spell/Lookup.h"

#include <cstdint>

namespace Spell::BaseCooldown {

namespace {

int32_t Field(const uint8_t *record, int offset) { return *reinterpret_cast<const int32_t *>(record + offset); }

int __cdecl Script_GetSpellBaseCooldown(void *L) {
    const int spellID =
        Spell::Arg::ResolveSpellOrBookSlot(L, "GetSpellBaseCooldown", "Usage: GetSpellBaseCooldown(spellID)");
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (spellID <= 0 || !Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record))
        return 0;
    const int32_t recovery = Field(record, Offsets::OFF_SPELL_RECOVERY_TIME);
    const int32_t categoryRecovery = Field(record, Offsets::OFF_SPELL_CATEGORY_RECOVERY_TIME);
    Game::Lua::PushNumber(L, static_cast<double>(recovery > categoryRecovery ? recovery : categoryRecovery));
    Game::Lua::PushNumber(L, static_cast<double>(Field(record, Offsets::OFF_SPELL_START_RECOVERY_TIME)));
    return 2;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetSpellBaseCooldown", &Script_GetSpellBaseCooldown);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::BaseCooldown
