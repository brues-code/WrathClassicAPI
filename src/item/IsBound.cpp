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

// `C_Item.IsBound(itemLocation)` — returns `true` if the item is
// currently bound to the player in any way the modern API
// considers "bound": soulbound (regular BoP/BoE-after-equip) OR
// account-bound (heirloom). Modern `C_Item.IsBound` semantically
// is "the item can no longer leave the player's account," and
// heirlooms satisfy that even though they can still mail between
// the player's own characters. The test is Item::Instance::IsBound,
// which C_Container.GetContainerItemInfo's isBound shares.

#include "Game.h"
#include "item/Instance.h"
#include "item/Location.h"

namespace Item::IsBound {

namespace {

int __cdecl Script_IsBound(void *L) {
    const uint8_t *item = Item::Location::RequireItem(
        L, 1, "Usage: local isBound = C_Item.IsBound(itemLocation)");
    Game::Lua::PushBool(L, Item::Instance::IsBound(item));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "IsBound", &Script_IsBound);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::IsBound
