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

// `C_NamePlate.GetNamePlates()` and `C_NamePlate.GetNamePlateForUnit(unitToken
// [, includeForbidden])`, as 3.80.2 has them (GetNamePlateForUnit at
// 0x140d4b1f0): the plate frames that `nameplateN` tokens name, so a plate is
// returned from its NAME_PLATE_UNIT_ADDED to the end of its
// NAME_PLATE_UNIT_REMOVED.
//
//   - GetNamePlateForUnit resolves any unit token to its unit and returns that
//     unit's plate, or nil; a unit token that is not a string raises the usage
//     error at argument 1. There are no forbidden plates, so
//     includeForbidden changes nothing.
//   - The frames are the engine's own plate frames, pushed as the same Lua
//     object every other path gets for them.
//
// Other client mods (awesome_wotlk's family) put lookups by GUID in
// C_NamePlate that answer with nameplateN numbers of their own, which the
// tokens here do not share; they are taken out, so the table holds what
// 3.80.2's does.

#include "nameplate/Plates.h"

#include "Game.h"
#include "ui/FrameObject.h"
#include "unit/Resolve.h"

namespace NamePlate::Info {

namespace {

int __cdecl Script_GetNamePlates(void *L) {
    Game::Lua::NewTable(L);
    int n = 0;
    for (int index = 1; index <= TokenCount(); ++index) {
        if (void *plate = TokenPlate(index)) {
            UI::FrameObject::Push(L, plate);
            Game::Lua::RawSetI(L, -2, ++n);
        }
    }
    return 1;
}

int __cdecl Script_GetNamePlateForUnit(void *L) {
    if (!Game::Lua::IsString(L, 1))
        return Game::Lua::ArgError(
            L, 1, "Usage: local nameplate = C_NamePlate.GetNamePlateForUnit(unitToken [, includeForbidden])");
    void *plate = TokenPlate(TokenIndex(Unit::GuidForToken(Game::Lua::ToString(L, 1))));
    if (plate == nullptr)
        Game::Lua::PushNil(L);
    else
        UI::FrameObject::Push(L, plate);
    return 1;
}

constexpr const char *kForeign[] = {"GetNamePlateByGUID", "GetNamePlateTokenByGUID"};

void RemoveForeign() {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    Game::Lua::GetField(L, Game::Lua::GLOBALS_INDEX, "C_NamePlate");
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE) {
        for (const char *name : kForeign) {
            Game::Lua::PushNil(L);
            Game::Lua::SetField(L, -2, name);
        }
    }
    Game::Lua::SetTop(L, -2);
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_NamePlate", "GetNamePlates", &Script_GetNamePlates);
    Game::Lua::RegisterTableFunction("C_NamePlate", "GetNamePlateForUnit", &Script_GetNamePlateForUnit);
    RemoveForeign();
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace NamePlate::Info
