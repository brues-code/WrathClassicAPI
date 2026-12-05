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

#include "cvar/CVar.h"
#include "object/Object.h"
#include "unit/Position.h"

#include <cstdint>

namespace Target::SoftTarget {

// A SoftTarget<Kind> cvar's 0 off / 1 gamepad / 2 KBM / 3 always. 3.3.5 has
// no gamepad, so only 2 and 3 turn the kind on.
inline bool Enabled(CVar::Handle enable) {
    const int v = enable != nullptr ? CVar::Int(enable) : 0;
    return v == 2 || v == 3;
}

// `guid`'s object (of `typeMask`) is within the range cvar of the player:
// 3D, centre to centre.
inline bool WithinRange(uint64_t guid, int typeMask, CVar::Handle range) {
    void *player = Object::ByGuid(Object::PlayerGuid(), Offsets::OBJ_FLAGS_UNIT);
    void *object = Object::ByGuid(guid, typeMask);
    float a[3], b[3];
    if (player == nullptr || object == nullptr || !Unit::Position::Read(player, a) ||
        !Unit::Position::Read(object, b))
        return false;
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    const float r = CVar::Float(range);
    return dx * dx + dy * dy + dz * dz <= r * r;
}

// The engine lights the target and the mouseover (0x00513CF0) while the
// interface shows or the unitHighlights cvar is on.
inline bool HighlightsAllowed() {
    if (Object::ReadGlobal<int>(Offsets::VAR_UI_VISIBLE) != 0)
        return true;
    const auto cvar = Object::ReadGlobal<CVar::Handle>(Offsets::VAR_CVAR_UNIT_HIGHLIGHTS);
    return cvar != nullptr && CVar::Int(cvar) != 0;
}

} // namespace Target::SoftTarget
