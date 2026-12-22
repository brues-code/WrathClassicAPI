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

#include <string>

namespace Frame::SourceLocation {

// The text region:GetSourceLocation() answers for `object`: "file:line", or
// "UnknownFile:0" with no record. `region` is true for a texture or font
// string, which answers with its frame's record when it has none of its own.
std::string Text(void *object, bool region);

} // namespace Frame::SourceLocation
