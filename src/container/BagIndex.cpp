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

// `Enum.BagIndex` — 3.80.2's BagIndexConstants, with its names for the
// containers this client has and this client's numbers for them. 3.80.2
// numbers its bank bags from 6, because its reagent bag takes 5; here they
// follow the equipped bags, as the stock bank frame numbers them. The reagent
// bag, reagent bank and account bank have no entry.

#include "Game.h"

namespace Container::BagIndex {

namespace {

const Game::Lua::EnumIntegerEntry kBagIndex[] = {
    {"Keyring", -2},    {"Bank", -1},       {"Backpack", 0},    {"Bag_1", 1},
    {"Bag_2", 2},       {"Bag_3", 3},       {"Bag_4", 4},       {"BankBag_1", 5},
    {"BankBag_2", 6},   {"BankBag_3", 7},   {"BankBag_4", 8},   {"BankBag_5", 9},
    {"BankBag_6", 10},  {"BankBag_7", 11},
};

void RegisterLuaFunctions() {
    Game::Lua::RegisterIntegerEnum("Enum", "BagIndex", kBagIndex,
                                   static_cast<int>(sizeof(kBagIndex) / sizeof(kBagIndex[0])));
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::BagIndex
