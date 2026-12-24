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

namespace Xml::FrameBuild {

// Runs around each call of the XML frame builder (FUN_XML_FRAME_BUILD), which
// makes the node's frame type and loads the node, OnLoad included, inside:
// XML files' top-level frames, <Frames> children, and CreateFrame's request
// node. FrameBuild.cpp owns the builder's one detour and fans out. Place a
// static instance at file scope:
//
//   static const Xml::FrameBuild::AutoSubscribe _build{&OnBegin, &OnEnd};
//
// `fromScript` is true for the build Script_CreateFrame asks for. Every
// subscriber's Begin runs before the build; when one returns false the node is
// not built and the builder answers null. Every subscriber's End runs after,
// in the reverse order, whether the node was built or not, so a subscriber
// pairs its End with its own Begin. The order is static-init order, which
// must not matter.
struct AutoSubscribe {
    using Begin = bool (*)(const void *node, void *status, bool fromScript);
    using End = void (*)(const void *node, bool fromScript);
    AutoSubscribe(Begin begin, End end);
    Begin begin;
    End end;
    AutoSubscribe *next;
};

} // namespace Xml::FrameBuild
