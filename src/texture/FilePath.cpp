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

// `texture:GetTextureFilePath()`, as 3.80 has it (0x140A68690): the path the
// texture's file came from, else its file ID, else nil. This client has no
// file IDs, so it is the path or nil.
//
// The path is the one GetTexture gives (CSimpleTexture::GetTexture,
// FUN_SIMPLETEXTURE_GET_TEXTURE). That also names a solid fill
// "SolidTexture", where 3.80 has neither a path nor a file ID, so that name
// gives nil.

#include "Game.h"
#include "Offsets.h"
#include "frame/Methods.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <cstring>
#include <iterator>

namespace Texture::FilePath {

namespace {

constexpr const char *kSolidFileName = "SolidTexture";

using GetTexture_t = int(__thiscall *)(void *texture, char *buffer, uint32_t size);

int __cdecl Script_GetTextureFilePath(void *L) {
    void *texture = UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLETEXTURE_OBJECT_TYPE));
    if (texture == nullptr)
        return 0;
    char path[260];
    if (reinterpret_cast<GetTexture_t>(Offsets::FUN_SIMPLETEXTURE_GET_TEXTURE)(texture, path, sizeof path) != 0 &&
        std::strcmp(path, kSolidFileName) != 0)
        Game::Lua::PushString(L, path);
    else
        Game::Lua::PushNil(L);
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"GetTextureFilePath", &Script_GetTextureFilePath},
};

const Texture::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace Texture::FilePath
