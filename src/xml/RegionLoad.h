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

namespace Xml::RegionLoad {

// Runs for each XML node a texture or font string loads (its template's node
// first, then its own), once the engine has loaded that node. RegionLoad.cpp
// owns the CSimpleTexture::LoadXML and CSimpleFontString::LoadXML hooks and
// fans out to subscribers, as Xml::FrameLoad does for frames. Place a static
// instance at file scope:
//
//   static const Xml::RegionLoad::AutoSubscribe _xml{&OnRegionNode};
//
// or, for one kind of region only,
//
//   static const Xml::RegionLoad::AutoSubscribe _xml{&OnTextureNode, Xml::RegionLoad::Kind::Texture};
enum class Kind { Any, Texture, FontString };

struct AutoSubscribe {
    using Callback = void (*)(void *region, const void *node, void *status);
    explicit AutoSubscribe(Callback cb, Kind kind = Kind::Any);
    Callback cb;
    Kind kind;
    AutoSubscribe *next;
};

} // namespace Xml::RegionLoad
