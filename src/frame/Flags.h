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

// CSimpleFrame::m_frameFlags (OFF_FRAME_FLAGS): the engine's FRAME_FLAG_* bits
// and the ones this repo adds above them (see Offsets.h).

#include "Offsets.h"

#include <cstdint>

namespace Frame::Flags {

inline uint32_t &Of(const void *frame) {
    return *reinterpret_cast<uint32_t *>(reinterpret_cast<uintptr_t>(frame) + Offsets::OFF_FRAME_FLAGS);
}

// True when any bit of `flag` is set.
inline bool Has(const void *frame, uint32_t flag) { return (Of(frame) & flag) != 0; }

inline void Set(void *frame, uint32_t flag, bool on) {
    if (on)
        Of(frame) |= flag;
    else
        Of(frame) &= ~flag;
}

} // namespace Frame::Flags
