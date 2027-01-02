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

#include "unit/Resolve.h"

#include <cstdint>
#include <cstring>

namespace Unit {

// The tokens naming a unit (GuidToTokens), copied out of the engine's shared
// list of 32-byte strings, which any engine call may refill. A module that
// fires an event once per token copies them before the first fire.
struct Tokens {
    static constexpr int kMax = 16;
    static constexpr int kSize = 32;
    char text[kMax][kSize];
    int count = 0;
};

inline Tokens CopyTokens(uint64_t guid) {
    Tokens out;
    const uint32_t raw[2] = {static_cast<uint32_t>(guid), static_cast<uint32_t>(guid >> 32)};
    int count = 0;
    const char *const *tokens = GuidToTokens(raw, &count);
    if (tokens == nullptr)
        return out;
    for (int i = 0; i < count && out.count < Tokens::kMax; ++i)
        strncpy_s(out.text[out.count++], tokens[i], _TRUNCATE);
    return out;
}

} // namespace Unit
