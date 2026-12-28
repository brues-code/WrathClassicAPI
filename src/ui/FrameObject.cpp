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

#include "ui/FrameObject.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace UI::FrameObject {

namespace {

// `FrameScript_Object::ScriptRegister` — `__thiscall(this, name)`,
// expressed for a raw pointer call as `__fastcall(this /*ecx*/,
// edx_unused, name)`. It uses the global in-game lua_State internally
// (VAR_LUA_STATE), so it takes no `L` argument. `name` is null for
// programmatic registration.
using ScriptRegister_t = void(__fastcall *)(void *this_, void *edx_unused,
                                            const char *name);

} // namespace

// Delegate wrapper construction to the engine's own
// `FrameScript_Object::ScriptRegister`. First call for a never-seen frame
// builds a `{[0] = lightuserdata(this)}` table with the framescript
// metatable, `luaL_ref`s it into the registry, and writes the refkey to
// `frame + OFF_COBJECT_LUA_REGISTRY_REF`. Subsequent calls find a
// populated refkey and just `lua_rawgeti`.
//
// Why delegate instead of building our own wrapper: single source of
// truth. Every code path that pushes this frame — ours, addons'
// `CreateFrame(..., parent)` extracting it, the engine's own pushers —
// funnels through `lua_rawgeti(REGISTRY, frame + 0x08)` and gets the same
// Lua table, so addon fields set on the wrapper aren't orphaned onto a
// divergent copy.
//
// `ScriptRegister` unconditionally bumps the refcount at
// `OFF_COBJECT_LUA_REFCOUNT`, pinning the frame against GC. That's benign
// for the pooled/permanent frames we push here (chat bubbles) — we call
// it at most once per frame pointer (gated by `refKey <= 0`), so the
// refcount tops out at one increment per pool slot.
//
// If the registry slot no longer holds this frame's wrapper (a table whose
// [0] is the frame), re-register to rebuild one. Engine frames that outlive
// a Lua state — nameplates and chat bubbles survive /reload on the engine's
// unused lists — can carry a ref from the old state, which the new state
// may have given to anything.
void Push(void *L, void *frame) {
    auto scriptRegister = reinterpret_cast<ScriptRegister_t>(
        static_cast<uintptr_t>(Offsets::FUN_FRAMESCRIPT_OBJECT_SCRIPT_REGISTER));

    auto *cobj = static_cast<uint8_t *>(frame);
    int refKey =
        *reinterpret_cast<const int *>(cobj + Offsets::OFF_COBJECT_LUA_REGISTRY_REF);
    if (refKey <= 0) { // 0, or the -2 "unregistered" sentinel
        scriptRegister(frame, nullptr, nullptr);
        refKey =
            *reinterpret_cast<const int *>(cobj + Offsets::OFF_COBJECT_LUA_REGISTRY_REF);
    }

    Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, refKey);
    if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE) {
        Game::Lua::RawGetI(L, -1, 0);
        const bool wrapsFrame = Game::Lua::ToUserdata(L, -1) == frame;
        Game::Lua::SetTop(L, -2);
        if (wrapsFrame)
            return;
    }
    Game::Lua::SetTop(L, -2);

    // Slot got freed somewhere — re-register to rebuild a fresh wrapper
    // and slot. Zero the refcount so `ScriptRegister` re-enters its build
    // branch.
    *reinterpret_cast<int *>(cobj + Offsets::OFF_COBJECT_LUA_REFCOUNT) = 0;
    scriptRegister(frame, nullptr, nullptr);
    refKey =
        *reinterpret_cast<const int *>(cobj + Offsets::OFF_COBJECT_LUA_REGISTRY_REF);
    Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, refKey);
}

namespace {

// The script object of the frame table at `idx` (its [0] userdata), or null.
void *ObjectAt(void *L, int idx) {
    if (Game::Lua::Type(L, idx) != Game::Lua::TYPE_TABLE)
        return nullptr;
    Game::Lua::RawGetI(L, idx, 0);
    void *object = Game::Lua::ToUserdata(L, -1);
    Game::Lua::SetTop(L, -2);
    return object;
}

} // namespace

bool IsA(void *object, int typeId) {
    using IsA_t = bool(__fastcall *)(void *object, void *, int type);
    const void *const *vtable = *static_cast<const void *const *const *>(object);
    return reinterpret_cast<IsA_t>(vtable[Offsets::VTBL_OFF_SCRIPTOBJECT_IS_A / 4])(object, nullptr,
                                                                                   typeId);
}

const char *DisplayName(void *object) {
    using GetName_t = const char *(__thiscall *)(void *object);
    const void *const *vtable = *static_cast<const void *const *const *>(object);
    const char *name =
        reinterpret_cast<GetName_t>(vtable[Offsets::VTBL_SCRIPTOBJECT_GET_NAME / 4])(object);
    return name != nullptr ? name : "<unnamed>";
}

void *ResolveSelf(void *L, int typeId) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE) {
        Game::Lua::Error(L, "Attempt to find 'this' in non-table object (used '.' instead of ':' ?)");
        return nullptr;
    }
    void *object = ObjectAt(L, 1);
    if (object == nullptr) {
        Game::Lua::Error(L, "Attempt to find 'this' in non-framescript object");
        return nullptr;
    }
    if (!IsA(object, typeId)) {
        Game::Lua::Error(L, "Wrong object type for member function");
        return nullptr;
    }
    return object;
}

void *Resolve(void *L, int idx, int typeId) {
    void *object = ObjectAt(L, idx);
    return object != nullptr && IsA(object, typeId) ? object : nullptr;
}

int TypeId(uintptr_t typeVar) {
    auto &id = *reinterpret_cast<int *>(typeVar);
    if (id == 0)
        id = ++*reinterpret_cast<int *>(static_cast<uintptr_t>(Offsets::VAR_SCRIPTOBJECT_TYPE_COUNTER));
    return id;
}

} // namespace UI::FrameObject
