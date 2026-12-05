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

// `UnitDistanceSquared("unit") -> (distanceSquared, checkedDistance)` — the
// squared horizontal distance from the player to `unit`, rounded to a whole
// number, as 3.80 computes it (X and Y only). Center-to-center (not
// reach-adjusted).
//
// Positions come from `Unit::Position::ReadUnit`, so a group member out of the
// client's range is measured from the group roster. When either position is
// unknown, or the unit is on another map, it returns `(0, false)`; consumers
// must branch on the second return, since a real `0` (self, or co-located
// units) is indistinguishable from the miss placeholder by value alone.

#include "Game.h"
#include "unit/Position.h"

#include <cmath>
#include <cstdint>

namespace Unit::DistanceSquared {

namespace {

int __cdecl Script_UnitDistanceSquared(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: UnitDistanceSquared(\"unit\")");
        return 0;
    }
    const char *token = Game::Lua::ToString(L, 1);

    float unitPos[3] = {};
    float playerPos[3] = {};
    int unitMap = 0;
    int playerMap = 0;
    if (!Unit::Position::ReadUnit(token, unitPos, unitMap) ||
        !Unit::Position::ReadUnit("player", playerPos, playerMap) || unitMap != playerMap) {
        Game::Lua::PushNumber(L, 0.0);
        Game::Lua::PushBool(L, false);
        return 2;
    }

    const double dx = static_cast<double>(unitPos[0]) - playerPos[0];
    const double dy = static_cast<double>(unitPos[1]) - playerPos[1];
    Game::Lua::PushNumber(L, std::floor(dx * dx + dy * dy + 0.5));
    Game::Lua::PushBool(L, true);
    return 2;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("UnitDistanceSquared", &Script_UnitDistanceSquared);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::DistanceSquared
