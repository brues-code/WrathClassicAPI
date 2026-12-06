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

// `GetPlayerInfoByGUID(guid)` asks the server for a player the client has not
// named yet. The engine's reads the name cache with no callback (it asks only
// for an arena commentator), so an uncached player stayed unknown until some
// other engine path sent a name query. A pre-hook asks for the GUID
// (Unit::Name::Request), then the engine's own function answers: nothing on
// this call, the full tuple on a call after the answer has arrived.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "unit/Name.h"

namespace Unit::PlayerInfoByGUID {

namespace {

Game::Lua::CFunction g_original = nullptr;

int __cdecl Script_GetPlayerInfoByGUID_h(void *L) {
    if (Game::Lua::IsString(L, 1))
        Name::Request(Guid::Parse(Game::Lua::ToString(L, 1)));
    return g_original(L);
}

const Game::HookAutoRegister _hook{Offsets::FUN_SCRIPT_GET_PLAYER_INFO_BY_GUID,
                                   reinterpret_cast<void *>(&Script_GetPlayerInfoByGUID_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Unit::PlayerInfoByGUID
