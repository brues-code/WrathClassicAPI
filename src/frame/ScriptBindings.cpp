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

// A frame script's three bindings, 3.80's LE_SCRIPT_BINDING_TYPE_*: the
// intrinsic precall (0), the extrinsic (1) and the intrinsic postcall (2), run
// in that order. An intrinsic frame type (Xml::Intrinsics) binds its own
// handlers as intrinsics, so a frame of that type keeps them whatever handler
// it is given. Ported from ClassicAPI's frame/ScriptBindings.cpp, whose rules
// were probed on retail and read from 3.80.2:
//   - GetScript(script) and SetScript(script, f) read and write the
//     extrinsic binding: SetScript(script, nil) leaves the intrinsics, and
//     GetScript answers nil while only an intrinsic is set;
//   - GetScript(script, bindingType) reads one binding: nil for an empty one
//     or a number that names none (3.80.2 0x1405BD950);
//   - HookScript(script, hook) hooks the extrinsic binding, so the hook runs
//     before the postcall, and answers true; HookScript(script, hook,
//     bindingType) hooks another binding only when it holds a handler, and
//     answers false otherwise (3.80.2 0x1405BDE40).
//
// 3.3.5 keeps one ScriptIx {ref, taint} per script and runs it through
// FrameScript_Execute with the slot's taint. A slot with intrinsic bindings
// holds a dispatcher instead: a C closure, made untainted, whose upvalues are
// the three handlers (nil for an empty one) and their taints. It runs each
// with the script's arguments under the engine's script error handler and
// with that handler's taint, as Execute runs a slot, so an error in one does
// not stop the others. Each binding keeps its own registry ref here, and the
// dispatcher is made again when one changes.
//
// The engine's SetScript, GetScript and HookScript (co-hooked here) work on
// the slot alone, so for a slot with bindings the extrinsic handler is put
// back in the slot around the engine's call, and what the call leaves there is
// the new extrinsic. That keeps 3.3.5's own taint rules for all three. The
// other writers — the XML <Scripts> loader and the `method`, `inherit` passes
// (Xml::FrameLoad) — release the slot's dispatcher and store a handler; once
// a node has loaded, Normalize takes that handler as the extrinsic and puts
// the dispatcher back. A slot written while it held its dispatcher is told
// from one that still holds it by the closure itself: luaL_ref hands a
// released number straight back.

#include "frame/ScriptBindings.h"

#include "Game.h"
#include "Offsets.h"
#include "frame/Lifetime.h"
#include "lua/Taint.h"
#include "ui/FrameObject.h"
#include "xml/Node.h"
#include "xml/ScriptSlot.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace Frame::ScriptBindings {

namespace {

namespace Lua = Game::Lua;
namespace Taint = Game::Lua::Taint;
using Xml::ScriptSlot::ScriptIx;

enum Binding { INTRINSIC_PRECALL = 0, EXTRINSIC = 1, INTRINSIC_POSTCALL = 2, BINDING_COUNT = 3 };

constexpr bool IsBinding(int b) { return b >= 0 && b < BINDING_COUNT; }

struct Part {
    int ref = 0; // registry ref of the handler, 0 for none
    const char *taint = nullptr;
};

struct Entry {
    void *frame = nullptr;
    ScriptIx *slot = nullptr;
    Part parts[BINDING_COUNT];
    int dispatcher = 0;            // the ref the slot holds while it is ours
    const void *closure = nullptr; // the dispatcher closure itself
};

std::unordered_map<ScriptIx *, Entry> g_entries;
std::unordered_map<void *, std::vector<ScriptIx *>> g_byFrame;

Entry *Find(ScriptIx *slot) {
    const auto it = g_entries.find(slot);
    return it != g_entries.end() ? &it->second : nullptr;
}

void Release(void *L, int ref) {
    if (ref > 0)
        Lua::Unref(L, Lua::REGISTRY_INDEX, ref);
}

int __cdecl Dispatcher(void *L);

// Puts a dispatcher over the entry's bindings into its slot, whose own
// handler its writer has released or handed over.
void Install(void *L, Entry &e) {
    const char *saved = Taint::Enter(true);
    for (const Part &p : e.parts) {
        if (p.ref > 0)
            Lua::RawGetI(L, Lua::REGISTRY_INDEX, p.ref);
        else
            Lua::PushNil(L);
    }
    for (const Part &p : e.parts)
        Lua::PushNumber(L, static_cast<double>(reinterpret_cast<uintptr_t>(p.taint)));
    Lua::PushCClosure(L, &Dispatcher, 2 * BINDING_COUNT);
    Taint::SetValue(L, -1, nullptr);
    e.closure = Lua::ToPointer(L, -1);
    const int ref = Lua::Ref(L, Lua::REGISTRY_INDEX);
    Taint::Leave(saved);
    e.dispatcher = ref > 0 ? ref : 0;
    e.slot->luaRef = e.dispatcher;
    e.slot->taint = nullptr;
}

// Whether the slot still holds the entry's dispatcher.
bool Holds(void *L, const Entry &e) {
    if (e.dispatcher == 0 || e.slot->luaRef != e.dispatcher)
        return false;
    Lua::RawGetI(L, Lua::REGISTRY_INDEX, e.dispatcher);
    const bool ours = Lua::IsCFunction(L, -1) && Lua::ToPointer(L, -1) == e.closure;
    Lua::SetTop(L, -2);
    return ours;
}

// The handler the slot holds, which its writer stored after releasing the
// dispatcher (or which Unwrap put there), becomes the extrinsic binding.
void Adopt(void *L, Entry &e) {
    Release(L, e.parts[EXTRINSIC].ref);
    e.parts[EXTRINSIC] = {e.slot->luaRef, e.slot->taint};
    Install(L, e);
}

void Normalize(void *L, Entry &e) {
    if (!Holds(L, e))
        Adopt(L, e);
}

// Before an engine call on the slot: the extrinsic handler back in the slot,
// which then owns it, and the dispatcher released. Adopt undoes it.
void Unwrap(void *L, Entry &e) {
    Normalize(L, e);
    Release(L, e.dispatcher);
    e.slot->luaRef = e.parts[EXTRINSIC].ref;
    e.slot->taint = e.parts[EXTRINSIC].taint;
    e.parts[EXTRINSIC] = {};
    e.dispatcher = 0;
    e.closure = nullptr;
}

Entry &Create(void *frame, ScriptIx *slot) {
    Entry &e = g_entries[slot];
    e.frame = frame;
    e.slot = slot;
    g_byFrame[frame].push_back(slot);
    return e;
}

// The bindingType argument at `index`, as 3.80.2's GetScript / HookScript read
// it (lua_isnumber, then the integer as a byte): EXTRINSIC when it is not a
// number, otherwise the value given, which may name no binding.
int BindingArg(void *L, int index) {
    if (!Lua::IsNumber(L, index))
        return EXTRINSIC;
    const double d = Lua::ToNumber(L, index);
    if (!(d >= -2147483648.0 && d <= 2147483647.0))
        return -1; // lua_tointeger's range error; names no binding
    return static_cast<uint8_t>(static_cast<int>(d));
}

// The script slot the arguments (self, "script") name, or null when they
// name none; the engine's own call then raises its usage error.
ScriptIx *SlotArg(void *L) {
    void *frame = UI::FrameObject::Resolve(L, 1, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
    if (frame == nullptr || !Lua::IsString(L, 2))
        return nullptr;
    return Xml::ScriptSlot::Of(frame, Lua::ToString(L, 2));
}

// HookScript(script, hook, bindingType) for an intrinsic binding: the engine's
// chain (Script_HookScript 0x0049EDB0), FrameScript_HookWrapper over the
// binding's handler and the hook, the handler keeping its taint and the hook
// the caller's.
bool HookIntrinsic(void *L, ScriptIx *slot, int binding) {
    Entry *e = Find(slot);
    if (e == nullptr || !IsBinding(binding))
        return false;
    Normalize(L, *e);
    Part &p = e->parts[binding];
    if (p.ref <= 0)
        return false;
    const char *hookTaint = Taint::Enter(true);
    Lua::RawGetI(L, Lua::REGISTRY_INDEX, p.ref); // [.., old]
    Lua::PushValue(L, 3);                        // [.., old, hook]
    const char *inner = Taint::EnterAs(p.taint);
    Taint::SetValue(L, -2, p.taint);
    Taint::SetValue(L, -1, hookTaint);
    Lua::PushCClosure(L, reinterpret_cast<Lua::CFunction>(Offsets::FUN_FRAMESCRIPT_HOOK_WRAPPER), 2);
    Taint::SetValue(L, -1, p.taint);
    Taint::Leave(inner);
    Release(L, p.ref);
    const int ref = Lua::Ref(L, Lua::REGISTRY_INDEX);
    Taint::Leave(hookTaint);
    p.ref = ref > 0 ? ref : 0;
    Install(L, *e);
    return true;
}

// ---- SetScript / GetScript / HookScript -------------------------------------

using ScriptFn_t = int(__cdecl *)(void *L);

ScriptFn_t g_origSetScript = nullptr;
ScriptFn_t g_origGetScript = nullptr;
ScriptFn_t g_origHookScript = nullptr;

int __cdecl SetScript_h(void *L) {
    ScriptIx *slot = SlotArg(L);
    Entry *e = slot != nullptr ? Find(slot) : nullptr;
    const int type = Lua::Type(L, 3);
    if (e == nullptr || (type != Lua::TYPE_FUNCTION && type != Lua::TYPE_NIL))
        return g_origSetScript(L);
    Unwrap(L, *e);
    const int n = g_origSetScript(L);
    Adopt(L, *e);
    return n;
}

int __cdecl GetScript_h(void *L) {
    const int binding = BindingArg(L, 3);
    ScriptIx *slot = SlotArg(L);
    Entry *e = slot != nullptr ? Find(slot) : nullptr;
    if (binding == EXTRINSIC) {
        if (e == nullptr)
            return g_origGetScript(L);
        Unwrap(L, *e);
        const int n = g_origGetScript(L);
        Adopt(L, *e);
        return n;
    }
    const int n = g_origGetScript(L); // the engine's checks and errors
    if (n != 1)
        return n;
    Lua::SetTop(L, -2);
    const Part *p = e != nullptr && IsBinding(binding) ? &e->parts[binding] : nullptr;
    if (p == nullptr || p->ref <= 0) {
        Lua::PushNil(L);
        return 1;
    }
    Taint::Take(p->taint);
    Lua::RawGetI(L, Lua::REGISTRY_INDEX, p->ref);
    return 1;
}

int __cdecl HookScript_h(void *L) {
    const int binding = BindingArg(L, 4);
    ScriptIx *slot = SlotArg(L);
    if (slot == nullptr || Lua::Type(L, 3) != Lua::TYPE_FUNCTION)
        return g_origHookScript(L); // its usage errors
    if (binding != EXTRINSIC) {
        Lua::PushBool(L, HookIntrinsic(L, slot, binding));
        return 1;
    }
    Lua::SetTop(L, 3); // the engine's call takes the hook from the top
    Entry *e = Find(slot);
    if (e != nullptr)
        Unwrap(L, *e);
    g_origHookScript(L);
    if (e != nullptr)
        Adopt(L, *e);
    Lua::PushBool(L, true);
    return 1;
}

const Game::HookAutoRegister _setScriptHook{Offsets::FUN_SCRIPT_FRAME_SETSCRIPT, reinterpret_cast<void *>(&SetScript_h),
                                            reinterpret_cast<void **>(&g_origSetScript)};
const Game::HookAutoRegister _getScriptHook{Offsets::FUN_SCRIPT_FRAME_GETSCRIPT, reinterpret_cast<void *>(&GetScript_h),
                                            reinterpret_cast<void **>(&g_origGetScript)};
const Game::HookAutoRegister _hookScriptHook{Offsets::FUN_SCRIPT_FRAME_HOOKSCRIPT,
                                             reinterpret_cast<void *>(&HookScript_h),
                                             reinterpret_cast<void **>(&g_origHookScript)};

// ---- lifetime ---------------------------------------------------------------

// The slot itself, which holds the dispatcher, the frame's teardown releases.
void Forget(void *frame) {
    const auto it = g_byFrame.find(frame);
    if (it == g_byFrame.end())
        return;
    void *L = Lua::State();
    for (ScriptIx *slot : it->second) {
        Entry &e = g_entries[slot];
        if (L != nullptr)
            for (Part &p : e.parts)
                Release(L, p.ref);
        g_entries.erase(slot);
    }
    g_byFrame.erase(it);
}

const Frame::Lifetime::OnDestroyed _destroyed{&Forget};

// The refs die with the Lua state.
void PrepareForReload() {
    g_entries.clear();
    g_byFrame.clear();
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

void RegisterLuaFunctions() {
    void *L = Lua::State();
    Lua::SetGlobalNumber(L, "LE_SCRIPT_BINDING_TYPE_INTRINSIC_PRECALL", INTRINSIC_PRECALL);
    Lua::SetGlobalNumber(L, "LE_SCRIPT_BINDING_TYPE_EXTRINSIC", EXTRINSIC);
    Lua::SetGlobalNumber(L, "LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL", INTRINSIC_POSTCALL);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

// Runs each binding with the dispatcher's arguments (self first, as
// FrameScript_Execute passes them), under the engine's script error handler
// and with the binding's taint.
int __cdecl Dispatcher(void *L) {
    const int nargs = Lua::GetTop(L);
    Lua::CheckStack(L, nargs + 3);
    for (int b = 0; b < BINDING_COUNT; ++b) {
        if (Lua::Type(L, Lua::UpvalueIndex(b + 1)) != Lua::TYPE_FUNCTION)
            continue;
        const auto taint = reinterpret_cast<const char *>(
            static_cast<uintptr_t>(Lua::ToNumber(L, Lua::UpvalueIndex(BINDING_COUNT + b + 1))));
        const int errIdx = Lua::PushErrorHandler(L);
        Lua::PushValue(L, Lua::UpvalueIndex(b + 1));
        for (int i = 1; i <= nargs; ++i)
            Lua::PushValue(L, i);
        const char *saved = Taint::EnterAs(taint);
        Lua::PCall(L, nargs, 0, errIdx);
        Taint::Leave(saved);
        Lua::SetTop(L, nargs);
    }
    return 0;
}

} // namespace

void CaptureIntrinsic(void *frame, const void *def) {
    void *L = Lua::State();
    if (L == nullptr)
        return;
    for (const void *c = Xml::FirstChild(def); c != nullptr; c = Xml::NextSibling(c)) {
        if (!Xml::TagIs(c, "Scripts"))
            continue;
        for (const void *s = Xml::FirstChild(c); s != nullptr; s = Xml::NextSibling(s)) {
            ScriptIx *slot = Xml::ScriptSlot::Of(frame, Xml::Tag(s));
            if (slot == nullptr)
                continue;
            Entry *e = Find(slot);
            if (e != nullptr && Holds(L, *e))
                continue; // the element set nothing
            if (slot->luaRef <= 0) {
                if (e != nullptr)
                    Install(L, *e);
                continue;
            }
            const char *order = Xml::Attr(s, "intrinsicOrder");
            const int b = order != nullptr && _stricmp(order, "postcall") == 0 ? INTRINSIC_POSTCALL : INTRINSIC_PRECALL;
            const Part handler{slot->luaRef, slot->taint};
            if (e == nullptr)
                e = &Create(frame, slot);
            Release(L, e->parts[b].ref);
            e->parts[b] = handler;
            Install(L, *e);
        }
    }
}

void Normalize(void *frame) {
    const auto it = g_byFrame.find(frame);
    if (it == g_byFrame.end())
        return;
    void *L = Lua::State();
    if (L == nullptr)
        return;
    for (ScriptIx *slot : it->second)
        Normalize(L, g_entries[slot]);
}

int ExtrinsicRef(void *slot) {
    auto *ix = static_cast<ScriptIx *>(slot);
    const Entry *e = Find(ix);
    void *L = Lua::State();
    if (e == nullptr || L == nullptr || !Holds(L, *e))
        return ix->luaRef; // a handler not taken yet is the extrinsic one
    return e->parts[EXTRINSIC].ref;
}

} // namespace Frame::ScriptBindings
