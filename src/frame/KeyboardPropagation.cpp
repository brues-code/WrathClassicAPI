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

// `frame:SetPropagateKeyboardInput(propagate)` and
// `frame:GetPropagateKeyboardInput()`, as 3.80 has them; the XML frame
// attribute `propagateKeyboardInput`. Ported from ClassicAPI's
// frame/KeyboardPropagation.cpp.
//
// The top hands a key down to the frames in its key lists, top stratum first,
// and stops at the first frame whose key-down slot answers nonzero; that frame
// then owns the key (its key up goes there). A frame with an OnKeyDown or
// OnKeyUp script always answers 1, so a frame that only watches keys swallows
// all of them, movement and bindings included. The same goes for OnChar.
//
// 4.3.4 lets the frame pass the key on: the slots end with
// `return !(flags & 0x200000) || IsProtected()`. The script still runs and the
// slot answers "not taken", so the walk goes on to the frames below and to the
// world frame's bindings; a protected frame always keeps the key. The slots
// that do it are the base frame's key down and char and the edit box's key
// down. 3.3.5's slots are the same shape, so each hook runs the engine's slot
// and clears its answer for a frame with the flag. The key up needs nothing:
// a frame that passes its key down on is not recorded as the key's owner.
//
// 3.80's setter requires its argument (plain toboolean); its getter returns a
// boolean.

#include "Game.h"
#include "Offsets.h"
#include "frame/Methods.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"

#include <cstdint>

namespace Frame::KeyboardPropagation {

namespace {

uint32_t &Flags(void *frame) {
    return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(frame) + Offsets::OFF_FRAME_FLAGS);
}

bool HasFlag(void *frame) { return (Flags(frame) & Offsets::FRAME_FLAG_PROPAGATE_KEYBOARD) != 0; }

void SetFlag(void *frame, bool on) {
    if (on)
        Flags(frame) |= Offsets::FRAME_FLAG_PROPAGATE_KEYBOARD;
    else
        Flags(frame) &= ~static_cast<uint32_t>(Offsets::FRAME_FLAG_PROPAGATE_KEYBOARD);
}

bool IsProtected(void *frame) {
    using IsProtected_t = uint32_t(__fastcall *)(void *layout, void *edx);
    return reinterpret_cast<IsProtected_t>(Offsets::FUN_LAYOUT_IS_PROTECTED)(
               static_cast<uint8_t *>(frame) + Offsets::OFF_FRAME_LAYOUT, nullptr) != 0;
}

// The slot's answer with the flag applied: a frame that propagates passes the
// key on unless it is protected.
int Answer(void *frame, int taken) {
    return taken != 0 && HasFlag(frame) && !IsProtected(frame) ? 0 : taken;
}

using KeySlot_t = int(__fastcall *)(void *frame, void *edx, const void *event);

KeySlot_t g_origFrameOnChar = nullptr;
KeySlot_t g_origFrameOnKeyDown = nullptr;
KeySlot_t g_origEditBoxOnKeyDown = nullptr;

int __fastcall FrameOnChar_h(void *frame, void *edx, const void *event) {
    return Answer(frame, g_origFrameOnChar(frame, edx, event));
}

int __fastcall FrameOnKeyDown_h(void *frame, void *edx, const void *event) {
    return Answer(frame, g_origFrameOnKeyDown(frame, edx, event));
}

int __fastcall EditBoxOnKeyDown_h(void *frame, void *edx, const void *event) {
    return Answer(frame, g_origEditBoxOnKeyDown(frame, edx, event));
}

const Game::HookAutoRegister _frameOnCharHook{Offsets::FUN_SIMPLEFRAME_ON_LAYER_CHAR,
                                              reinterpret_cast<void *>(&FrameOnChar_h),
                                              reinterpret_cast<void **>(&g_origFrameOnChar)};
const Game::HookAutoRegister _frameOnKeyDownHook{Offsets::FUN_SIMPLEFRAME_ON_LAYER_KEY_DOWN,
                                                 reinterpret_cast<void *>(&FrameOnKeyDown_h),
                                                 reinterpret_cast<void **>(&g_origFrameOnKeyDown)};
const Game::HookAutoRegister _editBoxOnKeyDownHook{Offsets::FUN_EDITBOX_ON_LAYER_KEY_DOWN,
                                                   reinterpret_cast<void *>(&EditBoxOnKeyDown_h),
                                                   reinterpret_cast<void **>(&g_origEditBoxOnKeyDown)};

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
}

int __cdecl Script_SetPropagateKeyboardInput(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    if (Game::Lua::Type(L, 2) <= Game::Lua::TYPE_NIL) {
        Game::Lua::Error(L, "Usage: self:SetPropagateKeyboardInput(propagate)");
        return 0;
    }
    SetFlag(frame, Game::Lua::ToBoolean(L, 2) != 0);
    return 0;
}

int __cdecl Script_GetPropagateKeyboardInput(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, HasFlag(frame));
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetPropagateKeyboardInput", &Script_SetPropagateKeyboardInput},
    {"GetPropagateKeyboardInput", &Script_GetPropagateKeyboardInput},
};

const Frame::Methods::AutoRegister _methods{kMethods, 2};

void OnFrameNode(void *frame, const void *node, void * /*status*/) {
    const char *value = Xml::Attr(node, "propagateKeyboardInput");
    if (value == nullptr || *value == '\0')
        return;
    using StringToBool_t = int(__cdecl *)(const char *);
    SetFlag(frame, reinterpret_cast<StringToBool_t>(Offsets::FUN_STRING_TO_BOOL)(value) != 0);
}

const Xml::FrameLoad::AutoSubscribe _xml{&OnFrameNode};

} // namespace

} // namespace Frame::KeyboardPropagation
