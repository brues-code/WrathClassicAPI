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

// BLPs the later clients ship and 3.3.5 does not, served to every texture
// load: the files under src/embed/Textures, each at its game path
// (Texture::Builtin::Manifest) and each the later client's own BLP.
//
// A BLP cannot be handed to the engine as a file: it opens BLPs through
// SFile, not the read the embedded addon redirects, and the texture it makes
// reads its file again whenever the device locks it (UpdateBlpTextureAsync).
// So the image is texels in the DLL. TextureCreate (FUN_TEXTURE_LOAD_BY_PATH)
// reaches its BLP step only on a miss in its texture cache, and caches what
// the step returns under the name and the requested flags; when SFile has
// no such file, the step here returns a texture of the embedded texels
// instead, so the engine's own cache deduplicates and reference-counts it
// like any file's. A real file of the same name (a patch MPQ, a loose file)
// still wins. A file decodes the first time a load asks for it, through the
// engine's BLP reader on the DLL's copy (Texture::BlpReader), and its texels
// stay for the life of the DLL: the engine reads them whenever it uploads
// the texture.

#include "Game.h"
#include "Offsets.h"
#include "embed/Resource.h"
#include "embedded_resources.h"
#include "texture/BlpReader.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace Texture::Builtin {

namespace {

// The texels of an embedded image: `width` x `height` ARGB8888 `texels`, and
// the smaller levels the device asks for. With a mipmapping filter the device
// makes the whole chain and uploads from the texture-resolution skip down
// (FUN_TEXTURE_CREATE_WITH_CALLBACK in Offsets.h), so a smaller level is the
// box average of `texels`, made when the level is latched.
class Pixels {
  public:
    Pixels(uint32_t width, uint32_t height, const uint32_t *texels)
        : width_(width), height_(height), texels_(texels) {}
    Pixels(const Pixels &) = delete;
    Pixels &operator=(const Pixels &) = delete;

    uint32_t Width() const { return width_; }
    uint32_t Height() const { return height_; }

    // The texels at `width` x `height`: `texels` for the full size, else a
    // level kept in `slot` until that slot is latched again.
    const uint32_t *Level(uint32_t slot, uint32_t width, uint32_t height) {
        if ((width == width_ && height == height_) || width == 0 || height == 0)
            return texels_;
        std::vector<uint32_t> &out = levels_[slot < kSlots ? slot : kSlots - 1];
        out.resize(size_t{width} * height);
        // Each texel averages the block of full-size texels it covers, per
        // channel, alpha included.
        for (uint32_t y = 0; y < height; ++y) {
            const uint32_t y0 = y * height_ / height;
            const uint32_t y1 = (y + 1) * height_ / height > y0 ? (y + 1) * height_ / height : y0 + 1;
            for (uint32_t x = 0; x < width; ++x) {
                const uint32_t x0 = x * width_ / width;
                const uint32_t x1 = (x + 1) * width_ / width > x0 ? (x + 1) * width_ / width : x0 + 1;
                uint32_t sum[4] = {};
                for (uint32_t sy = y0; sy < y1; ++sy) {
                    for (uint32_t sx = x0; sx < x1; ++sx) {
                        const uint32_t c = texels_[size_t{sy} * width_ + sx];
                        for (int k = 0; k < 4; ++k)
                            sum[k] += (c >> (8 * k)) & 0xFF;
                    }
                }
                const uint32_t n = (y1 - y0) * (x1 - x0);
                uint32_t c = 0;
                for (int k = 0; k < 4; ++k)
                    c |= ((sum[k] + n / 2) / n) << (8 * k);
                out[size_t{y} * width + x] = c;
            }
        }
        return out.data();
    }

  private:
    static constexpr uint32_t kSlots = 16;
    uint32_t width_;
    uint32_t height_;
    const uint32_t *texels_;
    std::vector<uint32_t> levels_[kSlots];
};

// The texel source of a texture made here: a level's texels on each latch.
void __cdecl LatchPixels(uint32_t command, uint32_t width, uint32_t height, uint32_t /*face*/, uint32_t level,
                         void *pixels, uint32_t *stride, const void **texels) {
    if (command != Offsets::GXTEX_CMD_LATCH)
        return;
    *stride = width * 4;
    *texels = static_cast<Pixels *>(pixels)->Level(level, width, height);
}

// One embedded file, decoded at most once.
struct Embedded {
    bool tried = false;
    std::vector<uint32_t> texels;
    std::unique_ptr<Pixels> pixels;
};
Embedded g_embedded[Manifest::kFileCount];

void Decode(const Manifest::File &file, Embedded &out) {
    const Embed::Bytes bytes = Embed::File(Manifest::kResourceId, static_cast<size_t>(file.index));
    BlpReader blp(bytes.data, bytes.size);
    const auto *argb = reinterpret_cast<const uint32_t *>(blp.DecodeArgb());
    if (argb == nullptr)
        return;
    out.texels.assign(argb, argb + size_t{blp.Width()} * blp.Height());
    out.pixels = std::make_unique<Pixels>(blp.Width(), blp.Height(), out.texels.data());
}

// The embedded file at `path`, decoded on first use; null when there is none
// or it does not decode.
Embedded *Lookup(const char *path) {
    const Manifest::File *file = Embed::FindFile(Manifest::kFiles, path);
    if (file == nullptr)
        return nullptr;
    Embedded &embedded = g_embedded[file - Manifest::kFiles];
    if (!embedded.tried) {
        embedded.tried = true;
        Decode(*file, embedded);
    }
    return embedded.pixels != nullptr ? &embedded : nullptr;
}

// A texture of `pixels` named `name`, with the flags the load was given.
void *Create(const char *name, Pixels &pixels, uint32_t texFlags) {
    using Create_t = void *(__cdecl *)(uint32_t target, uint32_t width, uint32_t height, uint32_t depth,
                                       uint32_t format, uint32_t dataFormat, uint32_t texFlags, void *userArg,
                                       void *userFunc, const char *name, int defaultFilter);
    return reinterpret_cast<Create_t>(Offsets::FUN_TEXTURE_CREATE_WITH_CALLBACK)(
        Offsets::GXTEX_TARGET_2D, pixels.Width(), pixels.Height(), 0, Offsets::GXTEX_FORMAT_ARGB8888,
        Offsets::GXTEX_FORMAT_ARGB8888, texFlags, &pixels, reinterpret_cast<void *>(&LatchPixels), name, 0);
}

void *g_createBlpOriginal = nullptr;

void *CallCreateBlp(const char *name, char *extension, uint32_t flags, uint32_t texFlags) {
    void *fn = g_createBlpOriginal;
    void *result;
    __asm {
        push texFlags
        push flags
        mov eax, extension
        mov ecx, name
        call fn
        add esp, 8
        mov result, eax
    }
    return result;
}

void *__cdecl CreateBlp_h(const char *name, char *extension, uint32_t flags, uint32_t texFlags) {
    if (void *texture = CallCreateBlp(name, extension, flags, texFlags))
        return texture;
    Embedded *embedded = Lookup(name);
    if (embedded == nullptr)
        return nullptr;
    // The name the engine's own step gives its texture, and so the cache.
    if (extension != nullptr)
        *extension = '\0';
    return Create(name, *embedded->pixels, texFlags);
}

// The step's register arguments as a __cdecl call; the caller pops its own
// two stack arguments.
__declspec(naked) void CreateBlp_thunk() {
    __asm {
        push dword ptr [esp + 8] // texFlags
        push dword ptr [esp + 8] // flags
        push eax                 // extension
        push ecx                 // name
        call CreateBlp_h
        add esp, 16
        ret
    }
}

const Game::HookAutoRegister _hook{Offsets::FUN_TEXTURE_CREATE_BLP, reinterpret_cast<void *>(&CreateBlp_thunk),
                                   &g_createBlpOriginal};

} // namespace

} // namespace Texture::Builtin
