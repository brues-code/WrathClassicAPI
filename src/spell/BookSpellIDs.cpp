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

// Constants.SpellBookSpellIDs, as 3.80.2 has it (SpellIDDocumentation.lua):
// Dismiss Pet, which /petdismiss casts for a pet that can be abandoned.

#include "Game.h"

namespace Spell::BookSpellIDs {

namespace {

const Game::Lua::EnumIntegerEntry kSpellIDs[] = {{"SPELL_ID_DISMISS_PET", 2641}};

void Register() { Game::Lua::RegisterIntegerEnum("Constants", "SpellBookSpellIDs", kSpellIDs, 1); }

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Spell::BookSpellIDs
