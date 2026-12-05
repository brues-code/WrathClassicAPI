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

namespace AddOns::Arg {

// The addon argument at stack 1, read as every 3.80.2 C_AddOns function reads
// it (FUN_140b281f0). A number is an index into the AddOns list: outside 1 to
// the count it raises `bad argument #1 to '<fn>' (Invalid index %d. AddOn
// index must be in the range of 1 to %d - <usage>)`. A string is a name, taken
// as given; an unknown name is no error. Anything else, nil included, raises
// `bad argument #1 to '<fn>' (<usage>)`. Returns the registered name for an
// index, the argument string for a name (valid while it is on the stack).
const char *Name(void *L, const char *usage);

} // namespace AddOns::Arg
