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

// Later-client frame attributes whose setter is the engine's own. An attribute
// backed by a module of ours is read in that module; these have nothing behind
// them but an engine setter, so they are read here, after the engine has
// loaded the node (Xml::FrameLoad), and only when present and non-empty, as
// 3.80's loader reads them. Ported from ClassicAPI's xml/NativeSetters.cpp.
//
// `scale`: Frame:SetScale's setter (FUN_FRAME_SET_FRAME_SCALE) without force.
// A scale that is not above 0 is skipped, as SetScale refuses it. A Model
// keeps `scale` as its model scale, which its own loader reads.
//
// `registerForDrag`: the button names, split on spaces and commas as the
// button loader splits `registerForClicks`, each through the engine's
// StringToMouseButton, and the mask stored where Frame:RegisterForDrag stores
// it.

#include "Game.h"
#include "Offsets.h"
#include "input/MouseButton.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"

#include <cstdint>

namespace Xml::NativeSetters {

namespace {

using SetFrameScale_t = bool(__fastcall *)(void *frame, void *edx, float scale, bool force);
using IsAName_t = bool(__fastcall *)(void *frame, void *edx, const char *type);

bool IsModel(void *frame) {
    const auto isA = *reinterpret_cast<IsAName_t *>(*static_cast<uint8_t **>(frame) + Offsets::VTBL_FRAME_IS_A_NAME);
    return isA(frame, nullptr, "Model");
}

void OnFrameNode(void *frame, const void *node, void * /*status*/) {
    float scale = 0.0f;
    if (FloatAttr(node, "scale", scale) && scale > 0.0f && !IsModel(frame))
        reinterpret_cast<SetFrameScale_t>(Offsets::FUN_FRAME_SET_FRAME_SCALE)(frame, nullptr, scale, false);

    if (const char *drag = Attr(node, "registerForDrag"); drag != nullptr && *drag != '\0') {
        uint32_t buttons = 0;
        ForEachName(drag, [&](const char *name) { buttons |= Input::MouseButton::FromName(name); });
        *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(frame) + Offsets::OFF_FRAME_DRAG_BUTTONS) = buttons;
    }
}

const FrameLoad::AutoSubscribe _xml{&OnFrameNode};

} // namespace

} // namespace Xml::NativeSetters
