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

namespace Xml::FrameLoad {

// Runs for each XML node a frame loads (its templates' nodes first, then its
// own), once the engine has loaded that node and before OnLoad. FrameLoad.cpp
// owns the CSimpleFrame::LoadXML hook and fans out to subscribers. Place a
// static instance at file scope:
//
//   static const Xml::FrameLoad::AutoSubscribe _xml{&OnFrameNode};
//
// A subscriber reads only the attributes it owns and leaves a frame alone when
// the node does not name them, so a template's value stays unless the element
// sets its own.
struct AutoSubscribe {
    using Callback = void (*)(void *frame, const void *node, void *status);
    explicit AutoSubscribe(Callback cb);
    Callback cb;
    AutoSubscribe *next;
};

} // namespace Xml::FrameLoad
