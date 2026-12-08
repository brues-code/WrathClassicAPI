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

#include "cvar/CVar.h"

#include <cstdint>

// The bits of a cvar kept in the client's bit-array format, the one
// C_CVar.GetCVarBitfield reads.
namespace CVar::Bitfield {

// Bit `bit` (0-based: Lua index bit + 1) of `cvar`, through the client's own
// reader.
bool Get(CVar::Handle cvar, uint32_t bit);

} // namespace CVar::Bitfield
