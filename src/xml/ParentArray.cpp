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

// `parentArray="Name"` on XML frames, textures and font strings, as 3.80 has
// it (ClassicAPI's src/xml/ParentKey.cpp is the 1.12 port): the object is
// appended to its parent's `Name` array, made on first use, in load order.
// Every access is raw, as 3.80's FUN_1405C91B0 does it, so the parent's
// metamethods never run, and a value at `Name` that is not a table is
// replaced by a new array. An object with no parent is left alone.
//
// Each node the object loads is read, its templates' first (Xml::FrameLoad,
// Xml::RegionLoad), so a template's parentArray puts every object made from
// it in the array, CreateFrame and CreateTexture with the template included.

#include "Game.h"
#include "Offsets.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"
#include "xml/RegionLoad.h"

#include <cstdint>

namespace Xml::ParentArray {

namespace {

void Append(void *object, const void *node, void *) {
    const char *key = Attr(node, "parentArray");
    if (key == nullptr || *key == '\0')
        return;
    void *parent = *reinterpret_cast<void *const *>(static_cast<const uint8_t *>(object) + Offsets::OFF_REGION_PARENT);
    void *L = Game::Lua::State();
    if (parent == nullptr || L == nullptr)
        return;

    const int top = Game::Lua::GetTop(L);
    UI::FrameObject::Push(L, parent); // [parent]
    Game::Lua::PushString(L, key);
    Game::Lua::RawGet(L, top + 1); // [parent, array]
    if (Game::Lua::Type(L, top + 2) != Game::Lua::TYPE_TABLE) {
        Game::Lua::SetTop(L, top + 1);
        Game::Lua::NewTable(L); // [parent, array]
        Game::Lua::PushString(L, key);
        Game::Lua::PushValue(L, top + 2);
        Game::Lua::RawSet(L, top + 1);
    }
    const int index = static_cast<int>(Game::Lua::ObjLen(L, top + 2)) + 1;
    UI::FrameObject::Push(L, object); // [parent, array, object]
    Game::Lua::RawSetI(L, top + 2, index);
    Game::Lua::SetTop(L, top);
}

const Xml::FrameLoad::AutoSubscribe _frameLoad{&Append};
const Xml::RegionLoad::AutoSubscribe _regionLoad{&Append};

} // namespace

} // namespace Xml::ParentArray
