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

#include <cstddef>
#include <cstdint>

namespace Texture {

// The engine's BLP reader (CBLPFile, the FUN_BLP_CONSTRUCT block in
// Offsets.h) on a BLP file in memory: parse in the constructor, decode on
// demand, free in the destructor.
class BlpReader {
  public:
    // Parses `size` bytes of a BLP file that stay valid and unchanged for the
    // reader's life.
    BlpReader(const void *file, std::size_t size);
    ~BlpReader();
    BlpReader(const BlpReader &) = delete;
    BlpReader &operator=(const BlpReader &) = delete;

    uint32_t Width() const;
    uint32_t Height() const;

    // Level 0 as ARGB8888 (B, G, R, A in memory), Width() x Height() texels
    // row by row, valid until destruction; null when the file did not parse
    // or does not decode.
    const uint8_t *DecodeArgb();

  private:
    alignas(4) uint8_t rec_[Offsets::BLP_RECORD_SIZE];
    bool open_ = false;
    bool locked_ = false;
    uint8_t *texels_ = nullptr;
};

} // namespace Texture
