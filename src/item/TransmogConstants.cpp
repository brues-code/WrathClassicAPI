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

// Constants.Transmog, as 3.80.2 has it (TransmogConstantsDocumentation.lua):
// the values ItemTransmogInfoMixin (Util/ItemUtil.lua) stores for "no
// appearance" and for how a main-hand appearance pairs with the off hand.

#include "Game.h"

namespace Item::TransmogConstants {

namespace {

const Game::Lua::EnumIntegerEntry kTransmog[] = {
    {"NoTransmogID", 0},
    {"MainHandTransmogIsIndividualWeapon", -1},
    {"MainHandTransmogIsPairedWeapon", 0},
};

void Register() {
    Game::Lua::RegisterIntegerEnum("Constants", "Transmog", kTransmog,
                                   static_cast<int>(sizeof(kTransmog) / sizeof(kTransmog[0])));
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Item::TransmogConstants
