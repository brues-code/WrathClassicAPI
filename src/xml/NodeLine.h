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

// Where each XML element came from: the file being loaded and the line of the
// element's opening tag. Only elements parsed from a file of a TOC or an
// <Include> have one.
namespace Xml::NodeLine {

struct Location {
    const char *file; // as the TOC or <Include> named it; valid for the process's life
    int line;         // 1-based
};

// The location of a parsed element (an XMLNode), or nullptr. Valid until the
// node is recycled.
const Location *Get(const void *node);

// How many file loads (FrameXML_ProcessFile) are in progress: an <Include>,
// or a LoadAddOn from a script, nests one inside another.
int FileDepth();

} // namespace Xml::NodeLine
