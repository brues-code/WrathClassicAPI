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

// `frame:SetUsingParentLevel(usingParentLevel)` and
// `frame:IsUsingParentLevel()`, as 3.80 has them, and the XML frame attribute
// `useParentLevel`. Ported from ClassicAPI's frame/UseParentLevel.cpp.
//
// A frame that uses its parent's level draws at the parent's level instead of
// one above it. 4.3.4 keeps this as frame flag 0x100000, and the level setter
// replaces any level it is given with the parent's while the flag is on. So
// SetParent's parent level + 1, a parent's level change passed down to its
// children, and SetFrameLevel all land on the parent's level. Setting the
// flag moves the frame (and its children) to the parent's level; clearing it
// moves them to one above, as 3.80's setter does.
//
// 3.3.5's level setter (FUN_FRAME_SET_FRAME_LEVEL) is 4.3.4's without the
// flag test; the hook adds it in front. The setter's recursion into children
// calls its own entry, so it goes through the hook too.
//
// The XML attribute is read after the node loads, when the frame has its
// parent, and only when present and non-empty, so a node's value overrides its
// template's. 3.80's setter requires its argument (plain toboolean), as
// SetPropagateKeyboardInput's does; its getter returns a boolean.

#include "Game.h"
#include "Offsets.h"
#include "frame/Flags.h"
#include "frame/Methods.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"

#include <cstdint>

namespace Frame::UseParentLevel {

namespace {

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

using SetFrameLevel_t = void(__fastcall *)(void *frame, void *edx, int level, int shiftChildren);

SetFrameLevel_t g_origSetFrameLevel = nullptr;

bool Using(const void *frame) { return Flags::Has(frame, Offsets::FRAME_FLAG_USE_PARENT_LEVEL); }

void __fastcall SetFrameLevel_h(void *frame, void *edx, int level, int shiftChildren) {
    const void *parent = At<void *>(frame, Offsets::OFF_FRAME_PARENT);
    if (parent != nullptr && Using(frame))
        level = At<int>(parent, Offsets::OFF_FRAME_LEVEL);
    g_origSetFrameLevel(frame, edx, level, shiftChildren);
}

const Game::HookAutoRegister _hook{Offsets::FUN_FRAME_SET_FRAME_LEVEL, reinterpret_cast<void *>(&SetFrameLevel_h),
                                   reinterpret_cast<void **>(&g_origSetFrameLevel)};

// 3.80's setter (0x14058D230): on, the frame moves to its parent's level;
// off, to one above it, also when the flag was already off.
void Set(void *frame, bool on) {
    Flags::Set(frame, Offsets::FRAME_FLAG_USE_PARENT_LEVEL, on);
    const void *parent = At<void *>(frame, Offsets::OFF_FRAME_PARENT);
    if (parent != nullptr)
        SetFrameLevel_h(frame, nullptr, At<int>(parent, Offsets::OFF_FRAME_LEVEL) + (on ? 0 : 1), 1);
}

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
}

int __cdecl Script_SetUsingParentLevel(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    if (Game::Lua::Type(L, 2) <= Game::Lua::TYPE_NIL) {
        Game::Lua::Error(L, "Usage: self:SetUsingParentLevel(usingParentLevel)");
        return 0;
    }
    Set(frame, Game::Lua::ToBoolean(L, 2) != 0);
    return 0;
}

int __cdecl Script_IsUsingParentLevel(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, Using(frame));
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetUsingParentLevel", &Script_SetUsingParentLevel},
    {"IsUsingParentLevel", &Script_IsUsingParentLevel},
};

const Frame::Methods::AutoRegister _methods{kMethods, 2};

void OnFrameNode(void *frame, const void *node, void * /*status*/) {
    const char *value = Xml::Attr(node, "useParentLevel");
    if (value == nullptr || *value == '\0')
        return;
    Set(frame, reinterpret_cast<int(__cdecl *)(const char *)>(Offsets::FUN_STRING_TO_BOOL)(value) != 0);
}

const Xml::FrameLoad::AutoSubscribe _xml{&OnFrameNode};

} // namespace

} // namespace Frame::UseParentLevel
