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

#include "addons/Arg.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>
#include <cstdio>

namespace AddOns::Arg {

namespace {

// The AddOns list (Blizzard addons left out), as GetNumAddOns counts it.
using GetNumAddOns_t = uint32_t(__cdecl *)();
using GetAddOnByIndex_t = const char *(__cdecl *)(uint32_t index);

} // namespace

const char *Name(void *L, const char *usage) {
    const int type = Game::Lua::Type(L, 1);
    if (type == Game::Lua::TYPE_STRING)
        return Game::Lua::ToString(L, 1);
    if (type != Game::Lua::TYPE_NUMBER) {
        Game::Lua::ArgError(L, 1, usage);
        return nullptr;
    }
    const int index = static_cast<int>(Game::Lua::ToNumber(L, 1));
    const int count = static_cast<int>(reinterpret_cast<GetNumAddOns_t>(Offsets::FUN_GET_NUM_ADDONS)());
    const char *name = index >= 1 && index <= count
                           ? reinterpret_cast<GetAddOnByIndex_t>(Offsets::FUN_GET_ADDON_BY_INDEX)(
                                 static_cast<uint32_t>(index - 1))
                           : nullptr;
    if (name == nullptr) {
        char msg[512];
        std::snprintf(msg, sizeof(msg), "Invalid index %d. AddOn index must be in the range of 1 to %d - %s",
                      index, count, usage);
        Game::Lua::ArgError(L, 1, msg);
    }
    return name;
}

} // namespace AddOns::Arg
