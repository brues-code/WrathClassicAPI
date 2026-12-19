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

// The `ActionButtonUseKeyDown` cvar, registered as 3.80.2 registers it
// (FUN_14017fb20, "Activate the action button on a keydown"), except that the
// default is 0, not 3.80.2's 1, so the key bindings keep acting on release as
// 3.3.5's do until the cvar is set.
// 3.80.2's engine only registers it; FrameXML's action-button key handlers
// read it, and the embedded addon's FrameXML/ActionButtonUseKeyDown.lua
// gives 3.3.5's handlers that test.

#include "Game.h"
#include "cvar/CVar.h"

namespace Action::UseKeyDown {

namespace {

void Register() { CVar::Register("ActionButtonUseKeyDown", "Activate the action button on a keydown", "0"); }

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Action::UseKeyDown
