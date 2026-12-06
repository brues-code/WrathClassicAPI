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

// `UnitNameFromGUID(guid) -> (name, realm)` — the name of a unit/player by GUID,
// or nil if the client doesn't know it (see unit/Name.h for the sources).
//
// `realm` is nil for a same-realm player (always, on a single-realm 3.3.5 server)
// and for creatures. A GUID the client has no name for returns nil; for a
// player GUID it also asks the server (Unit::Name::Request), the way
// GetPlayerInfoByGUID does, so a later call returns the name.

#include "Game.h"
#include "Guid.h"
#include "unit/Name.h"

namespace Unit::NameFromGUID {

namespace {

int __cdecl Script_UnitNameFromGUID(void *L) {
    if (!Game::Lua::IsString(L, 1))
        return 0; // nil for a nil / non-string argument
    const char *guidStr = Game::Lua::ToString(L, 1);
    const Guid::Pair g = Guid::Parse(guidStr);
    if (!g.valid())
        return 0;
    Unit::Name::Request(g);

    const char *name = nullptr;
    const char *realm = nullptr;
    if (!Unit::Name::FromGuid(g, &name, &realm))
        return 0; // nil — the client has no name for this GUID

    Game::Lua::PushString(L, name);
    if (realm != nullptr && realm[0] != '\0')
        Game::Lua::PushString(L, realm);
    else
        Game::Lua::PushNil(L);
    return 2;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("UnitNameFromGUID", &Script_UnitNameFromGUID);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::NameFromGUID
