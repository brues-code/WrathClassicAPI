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

// `intrinsic="true"` frame types — see Intrinsics.cpp. Xml::FrameLoad applies
// a definition on the outermost load of a frame of that type.

namespace Xml::Intrinsics {

// The definition a node builds on: its tag's, else the first in its inherits
// chain, or null. A second, different definition in the chain is reported to
// `status` (which may be null) and ignored.
const void *ForChain(const void *node, void *status);

// Loads the definition `def` onto the frame whose layout is `layout`, through
// the layout's own LoadXML (the frame type's loader, as a template loads),
// with the taint of the file that defined it.
void Load(void *layout, const void *def, void *status);

} // namespace Xml::Intrinsics
