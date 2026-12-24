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

// `texture:SetTexture(file [, wrapModeHorizontal [, wrapModeVertical [, filterMode]]])`
// as 3.80 reads it (0x1428CDD40), and the XML texture attributes `hWrapMode`
// and `vWrapMode` (3.80's loader 0x1405D5200).
//
// 3.3.5's own SetTexture (0x0048C6F0) takes one boolean, its third argument,
// for both axes. 3.80 reads the third and fourth separately: each is a mode
// name (case-insensitive) or a boolean (true repeats); a name it does not
// know, any other value, and a missing argument clamp. The fifth is the
// filter (NEAREST, LINEAR, TRILINEAR, the engine's own filter values). A
// boolean third argument with no fourth keeps 3.3.5's meaning, both axes,
// which 3.3.5 addons rely on; no 3.80 caller uses that form. Without a filter
// the engine's UI texture filter applies, as before. 3.3.5's numeric form
// SetTexture(r, g, b [, a]) stays, through the engine's colour read and solid
// fill. The result is 3.80's boolean.
//
// The device samples each axis repeated or clamped (the texture flags' wrap
// bits), so REPEAT repeats and every other mode (CLAMPTOBLACK,
// CLAMPTOBLACKADDITIVE, CLAMPTOWHITE, MIRROR) clamps.
//
// The engine's CSimpleTexture::SetTexture keeps its image when the file is
// the one it holds (TextureIsSame compares names only), and a repeating copy
// of a file is a texture of its own in the cache. So when a wrap argument is
// given, a file the texture already holds with other wrap bits is reloaded:
// cleared, then loaded with the new wrap, and its desaturation, which a new
// image would reset, put back. Without one the held file stays as it is, as
// 3.3.5 leaves it, so a texture tiled by `horizTile` keeps its repeat.
//
// In XML, `hWrapMode`/`vWrapMode` are applied after the engine has loaded the
// node, and win over `horizTile`/`vertTile`, as in 3.80, where both write the
// same mode. A node's own `file` loads with the engine's wrap again, so each
// node applies the modes its inherits chain sets.

#include "Game.h"
#include "Offsets.h"
#include "texture/Desaturation.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"
#include "xml/Node.h"
#include "xml/RegionLoad.h"

#include <cstdint>
#include <cstring>

namespace Texture::Wrap {

namespace {

template <typename T> T Read(const void *p, uintptr_t off) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(p) + off);
}

using SetTextureFile_t = int(__fastcall *)(void *texture, void *edx, const char *file, int wrapU, int wrapV,
                                           int filter, int mode);
using SetColor_t = int(__fastcall *)(void *texture, void *edx, const uint32_t *color);
using SetColorChannels_t = void(__fastcall *)(uint32_t *color, void *edx, float a, float r, float g, float b);
using IsSame_t = int(__cdecl *)(void *handle, const char *file);
using GetFilename_t = const char *(__cdecl *)(void *handle);

struct Wraps {
    bool u = false;
    bool v = false;
};

void *Handle(void *texture) { return Read<void *>(texture, Offsets::OFF_SIMPLETEXTURE_HTEXTURE); }

Wraps HandleWraps(void *handle) {
    const uint32_t flags = Read<uint32_t>(handle, Offsets::OFF_TEXTURE_GX_FLAGS);
    return {(flags & Offsets::GXTEX_FLAG_WRAP_U) != 0, (flags & Offsets::GXTEX_FLAG_WRAP_V) != 0};
}

int UiFilter() { return Read<int>(reinterpret_cast<void *>(Offsets::VAR_SIMPLETEXTURE_FILTER_MODE), 0); }

int SetFile(void *texture, const char *file, Wraps wraps, int filter) {
    return reinterpret_cast<SetTextureFile_t>(Offsets::FUN_SIMPLETEXTURE_SET_TEXTURE_FILE)(
        texture, nullptr, file, wraps.u ? 1 : 0, wraps.v ? 1 : 0, filter, 0);
}

// SetTexture(file) with the wrap given: the engine's call, after a reload when
// the texture holds the file with other wrap bits.
int Load(void *texture, const char *file, Wraps wraps, int filter) {
    void *handle = Handle(texture);
    if (handle != nullptr && *file != '\0' &&
        reinterpret_cast<IsSame_t>(Offsets::FUN_TEXTURE_IS_SAME)(handle, file) != 0) {
        const Wraps held = HandleWraps(handle);
        if (held.u == wraps.u && held.v == wraps.v)
            return 1;
        const double desaturation = Desaturation::Get(texture);
        SetFile(texture, nullptr, {}, filter);
        const int loaded = SetFile(texture, file, wraps, filter);
        Desaturation::Set(texture, desaturation);
        return loaded;
    }
    return SetFile(texture, file, wraps, filter);
}

// 3.80's mode names: REPEAT repeats; the rest clamp, as the device has no
// border or mirror sampling.
bool IsMode(const char *name, bool &repeat) {
    static const char *const kModes[] = {"CLAMP", "REPEAT", "CLAMPTOBLACK", "CLAMPTOBLACKADDITIVE",
                                         "CLAMPTOWHITE", "MIRROR"};
    for (const char *mode : kModes) {
        if (_stricmp(mode, name) == 0) {
            repeat = mode == kModes[1];
            return true;
        }
    }
    return false;
}

bool WrapArg(void *L, int index) {
    if (Game::Lua::IsString(L, index)) {
        bool repeat = false;
        return IsMode(Game::Lua::ToString(L, index), repeat) && repeat;
    }
    return Game::Lua::Type(L, index) == Game::Lua::TYPE_BOOLEAN && Game::Lua::ToBoolean(L, index) != 0;
}

int FilterArg(void *L, int index) {
    if (Game::Lua::IsString(L, index)) {
        const char *name = Game::Lua::ToString(L, index);
        if (_stricmp(name, "NEAREST") == 0)
            return Offsets::GXTEX_FILTER_NEAREST;
        if (_stricmp(name, "LINEAR") == 0)
            return Offsets::GXTEX_FILTER_LINEAR;
        if (_stricmp(name, "TRILINEAR") == 0)
            return Offsets::GXTEX_FILTER_TRILINEAR;
    }
    return UiFilter();
}

// FrameScript_GetColor (0x00960420), whose arguments are in registers: r, g
// and b clamped to 0..1, the alpha 1 unless a number follows.
uint32_t ColorArg(void *L, int index) {
    auto channel = [&](int i) {
        const double v = Game::Lua::ToNumber(L, i);
        return static_cast<float>(v < 0.0 ? 0.0 : (v >= 1.0 ? 1.0 : v));
    };
    const float r = channel(index), g = channel(index + 1), b = channel(index + 2);
    const float a = Game::Lua::IsNumber(L, index + 3) ? channel(index + 3) : 1.0f;
    uint32_t color = 0;
    reinterpret_cast<SetColorChannels_t>(Offsets::FUN_CIMVECTOR_SET)(&color, nullptr, a, r, g, b);
    return color;
}

int __cdecl Script_SetTexture(void *L) {
    void *texture =
        UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLETEXTURE_OBJECT_TYPE));
    if (texture == nullptr)
        return 0;
    int ok = 1;
    if (Game::Lua::IsNumber(L, 2)) {
        const uint32_t color = ColorArg(L, 2);
        reinterpret_cast<SetColor_t>(Offsets::FUN_SIMPLETEXTURE_SET_COLOR)(texture, nullptr, &color);
    } else if (Game::Lua::IsString(L, 2)) {
        const char *file = Game::Lua::ToString(L, 2);
        Wraps wraps{WrapArg(L, 3), WrapArg(L, 4)};
        if (Game::Lua::Type(L, 3) == Game::Lua::TYPE_BOOLEAN && Game::Lua::Type(L, 4) == Game::Lua::TYPE_NONE)
            wraps.v = wraps.u;
        // Without a wrap argument the held file stays as it is, wrap and all,
        // as 3.3.5's call leaves it (a horizTile texture keeps its repeat).
        if (Game::Lua::Type(L, 3) > Game::Lua::TYPE_NIL || Game::Lua::Type(L, 4) > Game::Lua::TYPE_NIL)
            ok = Load(texture, file, wraps, FilterArg(L, 5));
        else
            ok = SetFile(texture, file, wraps, FilterArg(L, 5));
    } else {
        SetFile(texture, nullptr, {}, UiFilter());
    }
    Game::Lua::PushBool(L, ok != 0);
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetTexture", &Script_SetTexture},
};

const Texture::Methods::AutoRegister _methods{kMethods, 1};

// `hWrapMode` / `vWrapMode`: the node's or its chain's, when present and
// non-empty. A name 3.80 does not know clamps.
bool ModeAttr(const void *node, const char *name, bool &repeat) {
    const char *value = Xml::InheritedAttr(node, name);
    if (value == nullptr || *value == '\0')
        return false;
    repeat = false;
    IsMode(value, repeat);
    return true;
}

void OnTextureNode(void *texture, const void *node, void * /*status*/) {
    bool h = false, v = false;
    const bool hasH = ModeAttr(node, "hWrapMode", h);
    const bool hasV = ModeAttr(node, "vWrapMode", v);
    void *handle = Handle(texture);
    if ((!hasH && !hasV) || handle == nullptr)
        return;
    const char *file = reinterpret_cast<GetFilename_t>(Offsets::FUN_TEXTURE_GET_FILENAME)(handle);
    if (file == nullptr || *file == '\0')
        return; // a solid colour
    Wraps wraps = HandleWraps(handle);
    if (hasH)
        wraps.u = h;
    if (hasV)
        wraps.v = v;
    Load(texture, file, wraps, UiFilter());
}

const Xml::RegionLoad::AutoSubscribe _xml{&OnTextureNode, Xml::RegionLoad::Kind::Texture};

} // namespace

} // namespace Texture::Wrap
