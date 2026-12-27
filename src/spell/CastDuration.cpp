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

// `UnitCastingDuration(unit)` and `UnitChannelDuration(unit)`: the cast or
// channel UnitCastingInfo / UnitChannelInfo report, as a new duration object
// each call, or nothing when they report none. The object is a snapshot:
// retail's keeps the times it was made with after the cast ends (ClassicAPI's
// retail probe), so pushback reaches only a later call. Pushback taken so far
// is in it, as in UnitCastingInfo's end time.

#include "Game.h"
#include "Offsets.h"
#include "duration/Object.h"
#include "spell/Cast.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Spell::CastDuration {

namespace {

namespace Lua = Game::Lua;

int PushDuration(void *L, const char *usage, const Cast::Slot &slot) {
    if (!Lua::IsString(L, 1)) {
        Lua::Error(L, usage);
        return 0;
    }
    const void *unit = Unit::ResolveToken(Lua::ToString(L, 1));
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (unit == nullptr || !Cast::Reported(unit, slot, record))
        return 0;
    Duration::Object::PushFromMs(L, Cast::Field(unit, slot.startMs), Cast::Field(unit, slot.endMs));
    return 1;
}

int __cdecl Script_UnitCastingDuration(void *L) {
    return PushDuration(L, "Usage: UnitCastingDuration(\"unit\")", Cast::kCast);
}

int __cdecl Script_UnitChannelDuration(void *L) {
    return PushDuration(L, "Usage: UnitChannelDuration(\"unit\")", Cast::kChannel);
}

void RegisterLuaFunctions() {
    Lua::RegisterGlobalFunction("UnitCastingDuration", &Script_UnitCastingDuration);
    Lua::RegisterGlobalFunction("UnitChannelDuration", &Script_UnitChannelDuration);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::CastDuration
