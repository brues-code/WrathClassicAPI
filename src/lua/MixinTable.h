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

#include <cstdint>

// Return values that are mixin objects (a Vector2DMixin point, a ColorMixin,
// an ItemLocationMixin, a Vector3DMixin), built as 3.80.2's generated API code
// builds them (FindMixin 0x140A61520 and the per-mixin stubs): the mixin read
// raw, a new table sized for the mixin's keys plus the data fields
// (lua_createtable(sizearray, (1 << lsizenode) + nFields)), every key of the
// mixin copied in, then the data fields set. No metatable, no OnLoad / Init,
// and a mixin changed later does not change tables already built.
//
// 3.80.2 reads the mixin from the calling function's environment and raises
// "unable to find mixin or metatable" when it is missing. Here it is the
// global, and a missing one gives a plain table: the mixins come from the
// addon, which may be disabled, and the glue state has none of them.
namespace Game::Lua::MixinTable {

// Pushes a new table holding every key of the global mixin `name`, with room
// for the `nFields` data fields the caller then sets on it.
void Push(void *L, const char *name, int nFields);

// Pushes a ColorMixin of a colour packed b | g << 8 | r << 16 | a << 24, each
// channel as float(byte) * (1/255.0f), as 0x140AD1900 sets them.
void PushColor(void *L, uint32_t argb);

} // namespace Game::Lua::MixinTable
