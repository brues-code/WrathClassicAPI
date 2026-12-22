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

// `object:IsForbidden()` on frames, textures and font strings, as 3.80 has it
// (0x140A8FFA0): whether insecure code may not touch the object. 3.80 reads it
// from the object's flags, which SetForbidden and the engine's own forbidden
// frames set. This client has no forbidden objects, so it is always false.

#include "Game.h"
#include "Offsets.h"
#include "fontstring/Methods.h"
#include "frame/Methods.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <iterator>

namespace Frame::Forbidden {

namespace {

template <uintptr_t TypeVar> int __cdecl Script_IsForbidden(void *L) {
    if (UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(TypeVar)) == nullptr)
        return 0;
    Game::Lua::PushBool(L, false);
    return 1;
}

const Frame::Methods::Entry kFrameMethods[] = {
    {"IsForbidden", &Script_IsForbidden<Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE>},
};
const Frame::Methods::Entry kTextureMethods[] = {
    {"IsForbidden", &Script_IsForbidden<Offsets::VAR_TEXTURE_OBJECT_TYPE>},
};
const Frame::Methods::Entry kFontStringMethods[] = {
    {"IsForbidden", &Script_IsForbidden<Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE>},
};

const Frame::Methods::AutoRegister _frameMethods{kFrameMethods, static_cast<int>(std::size(kFrameMethods))};
const Texture::Methods::AutoRegister _textureMethods{kTextureMethods, static_cast<int>(std::size(kTextureMethods))};
const FontString::Methods::AutoRegister _fontStringMethods{kFontStringMethods,
                                                           static_cast<int>(std::size(kFontStringMethods))};

} // namespace

} // namespace Frame::Forbidden
