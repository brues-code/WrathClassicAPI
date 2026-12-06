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

// `texture:SetColorTexture(colorR, colorG, colorB [, a])` — fills the texture
// with a solid color, as 3.80 reads it (0x140A695E0):
//   - The color (0x140A6CC50): three values lua_isnumber accepts, each clamped
//     to [0, 1] and stored as a byte, (int)(v * 255 + 0.5). Any other value
//     raises the usage error at the first color argument.
//   - The alpha (0x140A6D050 / 0x140A6EFD0): none or nil leaves it opaque; a
//     number is clamped and stored the same way; anything else, a numeric
//     string included, raises the usage error at its slot.
// The fill itself is 3.3.5's own: SetTexture's numeric form (0x0048C6F0) packs
// the color and calls the texture's solid-color setter
// (FUN_SIMPLETEXTURE_SET_COLOR), which this calls with the color built here.
// Ported from ClassicAPI's src/texture/ColorTexture.cpp, which aliases
// 1.12's SetTexture; that alias also took a path and returned 1.

#include "Game.h"
#include "Offsets.h"
#include "frame/Methods.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"

#include <cstdint>

namespace Texture::ColorTexture {

namespace {

constexpr const char *kUsage = "Usage: self:SetColorTexture(color [, a])";

uint32_t Byte(double v) {
    const double clamped = v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
    return static_cast<uint32_t>(static_cast<int>(clamped * 255.0 + 0.5)) & 0xFF;
}

int __cdecl Script_SetColorTexture(void *L) {
    void *texture = UI::FrameObject::ResolveSelf(
        L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLETEXTURE_OBJECT_TYPE));
    if (texture == nullptr)
        return 0;
    if (!Game::Lua::IsNumber(L, 2) || !Game::Lua::IsNumber(L, 3) || !Game::Lua::IsNumber(L, 4))
        return Game::Lua::ArgError(L, 2, kUsage);
    uint32_t alpha = 0xFF;
    if (Game::Lua::Type(L, 5) > Game::Lua::TYPE_NIL) {
        if (Game::Lua::Type(L, 5) != Game::Lua::TYPE_NUMBER)
            return Game::Lua::ArgError(L, 5, kUsage);
        alpha = Byte(Game::Lua::ToNumber(L, 5));
    }
    // CImVector: b, g, r, a from the low byte up.
    const uint32_t color = alpha << 24 | Byte(Game::Lua::ToNumber(L, 2)) << 16 |
                           Byte(Game::Lua::ToNumber(L, 3)) << 8 | Byte(Game::Lua::ToNumber(L, 4));
    using SetColor_t = int(__fastcall *)(void *texture, void *, const uint32_t *color);
    reinterpret_cast<SetColor_t>(Offsets::FUN_SIMPLETEXTURE_SET_COLOR)(texture, nullptr, &color);
    return 0;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetColorTexture", &Script_SetColorTexture},
};

const Texture::Methods::AutoRegister _methods{kMethods, 1};

} // namespace

} // namespace Texture::ColorTexture
