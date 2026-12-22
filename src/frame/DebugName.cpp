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

// `region:GetDebugName([preferParentKey])`, the name the debug tools print for
// a frame, texture or font string, as 3.80 builds it (FUN_140592e00).
// ClassicAPI's src/frame/DebugName.cpp is the 1.12 port.
//   - A named region gives its global name, unless preferParentKey is set and
//     it has a parent.
//   - Otherwise it gives the parent's debug name, a dot, and the key the
//     parent's Lua table holds the region under ("CharacterFrame.TitleBg").
//     3.80 finds the key by a search of that table (FUN_140592bb0): lua_next
//     over it, a string key whose value is the region, the first one found
//     unless a later one starts with a capital letter and it does not.
//   - With no key, the region's address in lowercase hex ("%llx", the same
//     text as "%x" here): its Lua table's, or the object's own while it has no
//     Lua table. A named region with no key (reachable only with
//     preferParentKey) gives "Parent, Name" instead.
//   - A region with no parent gives the key-less address; a parent whose
//     debug name is "" gives "".
// preferParentKey holds at every level.

#include "frame/DebugName.h"

#include "Game.h"
#include "Offsets.h"
#include "fontstring/Methods.h"
#include "frame/Methods.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <cstdio>
#include <iterator>

namespace Frame::DebugName {

namespace {

using GetName_t = const char *(__thiscall *)(void *object);

template <typename T> T At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(object) + offset);
}

// The global name, or null for none.
const char *NameOf(void *object) {
    const auto *vtable = At<const uintptr_t *>(object, 0);
    const char *name =
        reinterpret_cast<GetName_t>(vtable[Offsets::VTBL_SCRIPTOBJECT_GET_NAME / sizeof(uintptr_t)])(object);
    return name != nullptr && name[0] != '\0' ? name : nullptr;
}

void *ParentOf(void *region) { return At<void *>(region, Offsets::OFF_REGION_PARENT); }

bool StartsUpper(const char *text) { return text[0] >= 'A' && text[0] <= 'Z'; }

// The key `parent`'s Lua table holds `region` under.
bool FindKey(void *L, void *region, void *parent, std::string &key) {
    const int top = Game::Lua::GetTop(L);
    UI::FrameObject::Push(L, region);
    UI::FrameObject::Push(L, parent);
    bool found = false;
    Game::Lua::PushNil(L);
    while (Game::Lua::Next(L, top + 2) != 0) {
        if (Game::Lua::Type(L, -2) == Game::Lua::TYPE_STRING && Game::Lua::RawEqual(L, -1, top + 1)) {
            const char *candidate = Game::Lua::ToString(L, -2);
            if (!found || (StartsUpper(candidate) && !StartsUpper(key.c_str()))) {
                key = candidate;
                found = true;
            }
        }
        Game::Lua::SetTop(L, -2); // the value; the key stays for the next step
    }
    Game::Lua::SetTop(L, top);
    return found;
}

std::string Address(void *L, void *region) {
    const void *address = region;
    if (At<int>(region, Offsets::OFF_SCRIPTOBJECT_LUA_REGISTERED) != 0) {
        UI::FrameObject::Push(L, region);
        address = Game::Lua::ToPointer(L, -1);
        Game::Lua::SetTop(L, -2);
    }
    char text[16];
    std::snprintf(text, sizeof text, "%x", static_cast<unsigned>(reinterpret_cast<uintptr_t>(address)));
    return text;
}

template <uintptr_t TypeVar> int __cdecl Script_GetDebugName(void *L) {
    void *self = UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(TypeVar));
    if (self == nullptr)
        return 0;
    Game::Lua::PushString(L, Get(L, self, Game::Lua::ToBoolean(L, 2) != 0).c_str());
    return 1;
}

const Frame::Methods::Entry kFrameMethods[] = {
    {"GetDebugName", &Script_GetDebugName<Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE>},
};
const Frame::Methods::Entry kTextureMethods[] = {
    {"GetDebugName", &Script_GetDebugName<Offsets::VAR_TEXTURE_OBJECT_TYPE>},
};
const Frame::Methods::Entry kFontStringMethods[] = {
    {"GetDebugName", &Script_GetDebugName<Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE>},
};

const Frame::Methods::AutoRegister _frameMethods{kFrameMethods, static_cast<int>(std::size(kFrameMethods))};
const Texture::Methods::AutoRegister _textureMethods{kTextureMethods,
                                                     static_cast<int>(std::size(kTextureMethods))};
const FontString::Methods::AutoRegister _fontStringMethods{kFontStringMethods,
                                                           static_cast<int>(std::size(kFontStringMethods))};

} // namespace

std::string Get(void *L, void *region, bool preferParentKey) {
    const char *name = NameOf(region);
    void *parent = ParentOf(region);
    if (name != nullptr && (!preferParentKey || parent == nullptr))
        return name;

    std::string key;
    const bool hasKey = parent != nullptr && FindKey(L, region, parent, key);
    if (!hasKey)
        key = Address(L, region);
    if (parent == nullptr)
        return key;

    const std::string parentName = Get(L, parent, preferParentKey);
    if (parentName.empty())
        return {};
    if (!hasKey && name != nullptr)
        return parentName + ", " + name;
    return parentName + "." + key;
}

} // namespace Frame::DebugName
