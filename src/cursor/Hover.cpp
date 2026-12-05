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

// The world cursor's verdict for an object, without the mouse over it.
//
// CGWorldFrame::OnLayerTrackObject (0x004F8190) picks the cursor for the
// object under the mouse: CanHighlight, then a per-type classifier. Those
// classifiers are the engine's whole "what can I do with this" rule — NPC
// services, loot, skinning, attack, game object use, and the Unable form
// beyond reach — so it is reused, not rebuilt:
//   - units, players and corpses: their classifiers (`__stdcall(object)`)
//     read only the object and the player and end in one of the three cursor
//     setters, so they run with those setters captured and nothing is shown;
//   - game objects: CanChangeCursor, the classifier's own source of the
//     mode, plus GetCursorFile for a named image.

#include "cursor/Hover.h"

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"

#include <cstdio>
#include <cstring>

namespace Cursor::Hover {

namespace {

using SetMode_t = void(__cdecl *)(uint32_t mode);
using ResetMode_t = void(__cdecl *)();
using SetFromName_t = int(__cdecl *)(const char *path);
using Classify_t = void(__stdcall *)(void *object);
using GetCursor_t = uint32_t(__thiscall *)(void *go);
using GetCursorFile_t = void(__thiscall *)(void *go, char *buf, uint32_t size);
using CanHighlight_t = bool(__thiscall *)(void *object);

SetMode_t g_setModeOriginal = nullptr;
ResetMode_t g_resetModeOriginal = nullptr;
SetFromName_t g_setFromNameOriginal = nullptr;

// Set while a classifier runs for Classify: the setters record and return.
Verdict *g_capture = nullptr;

void __cdecl SetMode_h(uint32_t mode) {
    if (g_capture != nullptr) {
        g_capture->mode = mode;
        return;
    }
    g_setModeOriginal(mode);
}

void __cdecl ResetMode_h() {
    if (g_capture != nullptr) {
        g_capture->mode = 0;
        return;
    }
    g_resetModeOriginal();
}

int __cdecl SetFromName_h(const char *path) {
    if (g_capture != nullptr) {
        g_capture->mode = Offsets::CURSOR_MODE_NAMED;
        strncpy_s(g_capture->path, path != nullptr ? path : "", _TRUNCATE);
        return 1;
    }
    return g_setFromNameOriginal(path);
}

const Game::HookAutoRegister _setModeHook{Offsets::FUN_CURSOR_SET_MODE,
                                          reinterpret_cast<void *>(&SetMode_h),
                                          reinterpret_cast<void **>(&g_setModeOriginal)};
const Game::HookAutoRegister _resetModeHook{Offsets::FUN_CURSOR_RESET_MODE,
                                            reinterpret_cast<void *>(&ResetMode_h),
                                            reinterpret_cast<void **>(&g_resetModeOriginal)};
const Game::HookAutoRegister _setFromNameHook{Offsets::FUN_CURSOR_SET_FROM_NAME,
                                              reinterpret_cast<void *>(&SetFromName_h),
                                              reinterpret_cast<void **>(&g_setFromNameOriginal)};

void Capture(uintptr_t classifier, void *object, Verdict &v) {
    g_capture = &v;
    reinterpret_cast<Classify_t>(classifier)(object);
    g_capture = nullptr;
}

bool IsUnableMode(uint32_t mode) {
    return mode > Offsets::CURSOR_UNABLE_OFFSET && mode < Offsets::CURSOR_MODE_NAMED;
}

} // namespace

Verdict Classify(void *object) {
    Verdict v;
    if (object == nullptr ||
        !Object::Virtual<CanHighlight_t>(object, Offsets::OFF_CGOBJECT_VTBL_CAN_HIGHLIGHT)(object))
        return v;
    switch (Object::TypeId(object)) {
    case Offsets::OBJECT_TYPE_UNIT:
    case Offsets::OBJECT_TYPE_PLAYER:
        Capture(Offsets::FUN_CURSOR_TRACK_UNIT, object, v);
        break;
    case Offsets::OBJECT_TYPE_CORPSE:
        Capture(Offsets::FUN_CURSOR_TRACK_CORPSE, object, v);
        break;
    case Offsets::OBJECT_TYPE_GAMEOBJECT:
        v.mode = reinterpret_cast<GetCursor_t>(Offsets::FUN_GAMEOBJECT_CAN_CHANGE_CURSOR)(object);
        if (v.mode == Offsets::CURSOR_MODE_NAMED)
            reinterpret_cast<GetCursorFile_t>(Offsets::FUN_GAMEOBJECT_GET_CURSOR_FILE)(
                object, v.path, sizeof v.path);
        break;
    default:
        break;
    }
    return v;
}

Reach InteractReach(void *object) {
    const Verdict v = Classify(object);
    uint32_t base = v.mode;
    if (IsUnableMode(base))
        base -= Offsets::CURSOR_UNABLE_OFFSET;
    switch (base) {
    case 0:
    case Offsets::CURSOR_MODE_POINT:
    case Offsets::CURSOR_MODE_CAST:
    case Offsets::CURSOR_MODE_ATTACK:
        return Reach::None;
    default:
        break;
    }
    if (IsUnableMode(v.mode))
        return Reach::Out;
    if (v.mode == Offsets::CURSOR_MODE_NAMED) {
        static constexpr char kUnable[] = "Interface\\Cursor\\Unable";
        return _strnicmp(v.path, kUnable, sizeof kUnable - 1) == 0 ? Reach::Out : Reach::Now;
    }
    return Reach::Now;
}

bool ImagePath(void *object, bool lowPriority, char *buf, std::size_t size) {
    const Verdict v = Classify(object);
    if (v.mode == Offsets::CURSOR_MODE_NAMED) {
        if (v.path[0] == '\0')
            return false;
        strncpy_s(buf, size, v.path, _TRUNCATE);
        return true;
    }
    uint32_t mode = v.mode;
    if (mode == 0 || mode == Offsets::CURSOR_MODE_POINT) {
        if (!lowPriority)
            return false;
        mode = Offsets::CURSOR_MODE_POINT;
    }
    if (mode >= Offsets::CURSOR_MODE_NAMED)
        return false;
    const uint32_t kind = IsUnableMode(mode) ? mode - Offsets::CURSOR_UNABLE_OFFSET : mode;
    if (kind >= Offsets::CURSOR_MODE_QUEST && kind <= Offsets::CURSOR_MODE_QUEST_TURN_IN)
        return false;
    const char *name = Object::ReadGlobal<const char *>(Offsets::VAR_CURSOR_NAMES + 4 * mode);
    if (name == nullptr)
        return false;
    _snprintf_s(buf, size, _TRUNCATE, "Interface\\Cursor\\%s.blp", name);
    return true;
}

} // namespace Cursor::Hover
