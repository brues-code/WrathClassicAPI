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

// `UnitPowerMissing(unit[, powerType[, unmodified]])` — the power deficit, i.e.
// `UnitPowerMax(unit, powerType) - UnitPower(unit, powerType)`. The power analog
// of UnitHealthMissing: a convenience for UI that would otherwise call both and
// subtract every frame.
//
// `powerType` (0 mana, 1 rage, 2 focus, 3 energy, 4 happiness, 5 runes, 6 runic
// power) is optional — omitted (or 7), the unit's active power type is used, same
// as UnitPower/UnitPowerMax. Reads current/max power natively (no calls into
// Lua-exposed functions) from whichever source the client has: the unit
// descriptor's POWER/MAXPOWER fields in range, or the party/raid roster cache for
// a group member out of range (via the shared Unit::ResolveMember fallthrough).
// The roster caches only the member's active power type, so requesting a
// different explicit type for an out-of-range member reads as 0.
//
// Rage and runic power are stored x10, so each side is divided by the power's
// display divisor (matching UnitPower) before subtracting, unless `unmodified`
// is true; the deficit is clamped at 0. Returns 0 for an absent/unknown unit — the same 0 UnitPowerMax - UnitPower
// would give.

#include "Game.h"
#include "unit/Vitals.h"

namespace Unit::PowerMissing {

namespace {

// UnitPower's own "active power type" value.
constexpr int kActivePowerType = 7;

int __cdecl Script_UnitPowerMissing(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: UnitPowerMissing(\"unit\"[, powerType[, unmodified]])");
        return 0;
    }
    const char *token = Game::Lua::ToString(L, 1);

    int reqType = kActivePowerType;
    if (Game::Lua::IsNumber(L, 2)) {
        reqType = static_cast<int>(Game::Lua::ToNumber(L, 2));
        if (reqType < 0 || reqType > 7) {
            Game::Lua::PushNumber(L, 0.0); // out-of-range type — same as the engine
            return 1;
        }
    }

    // Each side divided like UnitPower does (integer, per side), so the result is
    // exactly UnitPowerMax - UnitPower in display units.
    Unit::Vitals::Reading r;
    if (token == nullptr ||
        !Unit::Vitals::Power(token, reqType == kActivePowerType ? Unit::Vitals::kActivePowerType : reqType,
                             Game::Lua::ToBoolean(L, 3) != 0, false, r)) {
        Game::Lua::PushNumber(L, 0.0);
        return 1;
    }
    Game::Lua::PushNumber(L, static_cast<double>(r.max > r.current ? r.max - r.current : 0u));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("UnitPowerMissing", &Script_UnitPowerMissing);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::PowerMissing
