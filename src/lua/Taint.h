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

#pragma once

// The taint barrier the engine puts around code it runs for a caller, as
// securecall (0x00816F30) and vFireEvent (0x0081AC90) do, so the code's taint
// does not stay on the caller. lua_tainted (VAR_LUA_TAINTED) is the taint of
// the running code, null while it is secure.
//
// A Lua error between Enter and Leave that is not caught skips Leave. The
// script runner the error reaches (FrameScript_Execute 0x00819EA0) gives both
// globals back when its pcall returns.
namespace Game::Lua::Taint {

// ++lua_taintexpected, and returns lua_tainted for Leave. With `secure`, the
// code then runs untainted (lua_tainted = null, unless lua_taintedclosure is
// set), as an event's listeners do; without it, it starts with the caller's
// taint, as securecall's function does.
const char *Enter(bool secure);

// ++lua_taintexpected, and returns lua_tainted for Leave; the code then runs
// with `taint` (unless lua_taintedclosure is set), as FrameScript_Execute
// (0x00819EA0) runs a script with its slot's taint.
const char *EnterAs(const char *taint);

// Gives lua_tainted back (unless lua_taintedclosure is set), then
// --lua_taintexpected, not below 0.
void Leave(const char *saved);

// Inside a taint barrier: the running code takes `taint` when it is set (and
// lua_taintedclosure is not), as Script_GetScript (0x0049EB70) makes the
// handler it answers the caller's taint.
void Take(const char *taint);

// Sets the taint of the value at `idx`.
void SetValue(void *L, int idx, const char *taint);

} // namespace Game::Lua::Taint
