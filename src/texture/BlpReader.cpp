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

#include "texture/BlpReader.h"

#include <cstring>

namespace Texture {

namespace {

using Construct_t = void *(__fastcall *)(void *rec);
using Source_t = int(__thiscall *)(void *rec, const void *file);
using Lock_t = int(__thiscall *)(void *rec, uint32_t format, uint32_t level, uint8_t **data, uint32_t *stride);
using Unlock_t = int(__thiscall *)(void *rec, uint32_t level);
using Close_t = void(__fastcall *)(void *rec);

} // namespace

BlpReader::BlpReader(const void *file, std::size_t size) {
    reinterpret_cast<Construct_t>(Offsets::FUN_BLP_CONSTRUCT)(rec_);
    // Source copies a whole header out of the file.
    if (file != nullptr && size >= Offsets::BLP_HEADER_SIZE)
        open_ = reinterpret_cast<Source_t>(Offsets::FUN_BLP_SOURCE)(rec_, file) != 0;
}

BlpReader::~BlpReader() {
    if (locked_)
        reinterpret_cast<Unlock_t>(Offsets::FUN_BLP_UNLOCK)(rec_, 0);
    reinterpret_cast<Close_t>(Offsets::FUN_BLP_CLOSE)(rec_);
}

uint32_t BlpReader::Width() const {
    uint32_t width;
    std::memcpy(&width, rec_ + Offsets::OFF_BLP_WIDTH, sizeof(width));
    return width;
}

uint32_t BlpReader::Height() const {
    uint32_t height;
    std::memcpy(&height, rec_ + Offsets::OFF_BLP_HEIGHT, sizeof(height));
    return height;
}

const uint8_t *BlpReader::DecodeArgb() {
    if (!open_ || locked_)
        return texels_;
    uint32_t stride = 0;
    locked_ = reinterpret_cast<Lock_t>(Offsets::FUN_BLP_LOCK)(rec_, Offsets::BLP_PIXEL_ARGB8888, 0, &texels_,
                                                              &stride) != 0;
    if (!locked_)
        texels_ = nullptr;
    return texels_;
}

} // namespace Texture
