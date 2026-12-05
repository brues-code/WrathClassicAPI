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

// `GetTickTime()` — elapsed seconds of the current render frame, the same
// value this frame's OnUpdate handlers receive. `FrameDeltaLerp` reads it.

#include "tick/FrameTick.h"

#include "Game.h"

namespace Tick::TickTime {

namespace {

int __cdecl Script_GetTickTime(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(Tick::FrameTick::ElapsedSeconds()));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("GetTickTime", &Script_GetTickTime);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Tick::TickTime
