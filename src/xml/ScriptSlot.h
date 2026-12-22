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

#include "Offsets.h"

#include <cstdint>

namespace Xml::ScriptSlot {

// FrameScript_Object::ScriptIx (CSimpleFrame::LoadXML_Scripts 0x0048FEF0): a
// handler's registry ref, 0 for none, and its taint, which the XML loader
// sets to null.
struct ScriptIx {
    int32_t luaRef;
    const char *taint;
};

// FrameScript_Object::ScriptData: the wrapper a script's body compiles in.
struct ScriptData {
    const char *wrapper;
};

// The frame's slot for the script element named `script` (its
// GetScriptByName virtual), or null when the frame type has no such script.
inline ScriptIx *Of(void *frame, const char *script) {
    using GetScript_t = ScriptIx *(__thiscall *)(void *, const char *, ScriptData *);
    const auto *vtable = *static_cast<const uint8_t *const *>(frame);
    const auto get = *reinterpret_cast<const GetScript_t *>(vtable + Offsets::VTBL_FRAME_GET_SCRIPT_BY_NAME);
    ScriptData data{"return function(self) %s end"};
    return get(frame, script, &data);
}

} // namespace Xml::ScriptSlot
