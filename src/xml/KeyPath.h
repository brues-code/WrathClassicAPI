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

namespace Xml::KeyPath {

// The object a key path such as "$parent.Child.Icon" names from `object`, as
// 3.80's FUN_140593270 walks it (anchors' relativeKey, MaskedTexture's
// childKey). The path is split at dots. A part that starts with `$parent`
// (any case) steps to the parent; any other part indexes the current object's
// table and steps to the script object found there. A part that finds no
// object ends the path at the current object. Null when a `$parent` step has
// no parent. Leaves the Lua stack as it found it.
void *Resolve(void *L, void *object, const char *path);

} // namespace Xml::KeyPath
