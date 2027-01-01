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

#pragma once

#include <cstddef>
#include <cstdint>

namespace Game {

namespace Lua {

// 3.3.5 keeps Lua's public `lua_CFunction` typedef — `int (L)` —
// but the engine's calling convention for these C functions is
// __cdecl (vanilla 1.12 used __fastcall). The lua_pushcclosure
// helper in this build pushes the function pointer as a raw cdecl
// callable; declaring our scripts as `int __cdecl(L)` matches.
using CFunction = int(__cdecl *)(void *L);

// Lua 5.1 pseudo-index for the globals table. Vanilla 1.12 was
// -10001 (Lua 5.0); the WotLK upgrade to 5.1 shifted it to -10002,
// visible in the registrar at FUN_FRAMESCRIPT_REGISTER_FUNCTION as
// the `push 0xFFFFD8EE` immediately before the `lua_settable` call.
constexpr int GLOBALS_INDEX = -10002;
// Lua 5.1 registry pseudo-index (state-local protected table).
constexpr int REGISTRY_INDEX = -10000;
// LUA_UPVALUEINDEX(i) — pseudo-index for accessing the i-th upvalue
// of a C closure. Lua 5.1 layout: `LUA_GLOBALSINDEX - i`.
constexpr int UpvalueIndex(int i) { return GLOBALS_INDEX - i; }

// `lua_call` / `lua_pcall` nresults sentinel meaning "all".
constexpr int MULTRET = -1;

// Type tag values returned by `Type()` (lua_type). Matches Lua 5.1
// layout (TFUNCTION moved up to make room for TLIGHTUSERDATA at 2).
constexpr int TYPE_NONE = -1;
constexpr int TYPE_NIL = 0;
constexpr int TYPE_BOOLEAN = 1;
constexpr int TYPE_LIGHTUSERDATA = 2;
constexpr int TYPE_NUMBER = 3;
constexpr int TYPE_STRING = 4;
constexpr int TYPE_TABLE = 5;
constexpr int TYPE_FUNCTION = 6;
constexpr int TYPE_USERDATA = 7;
constexpr int TYPE_THREAD = 8;

// All Lua C API entry points in 3.3.5 are __cdecl (args on the
// stack, caller cleans up). Same Lua 5.1 ABI as upstream — the
// types here mirror the signatures from lua.h.
using lua_isnumber_t = int(__cdecl *)(void *L, int idx);
using lua_isstring_t = int(__cdecl *)(void *L, int idx);
using lua_tonumber_t = double(__cdecl *)(void *L, int idx);
using lua_tointeger_t = int(__cdecl *)(void *L, int idx);
using lua_tolstring_t = const char *(__cdecl *)(void *L, int idx, unsigned int *len);
using lua_pushnumber_t = void(__cdecl *)(void *L, double n);
using lua_pushnil_t = void(__cdecl *)(void *L);
using lua_pushboolean_t = void(__cdecl *)(void *L, int b);
using lua_pushstring_t = void(__cdecl *)(void *L, const char *s);
using lua_pushlstring_t = void(__cdecl *)(void *L, const char *s, unsigned int len);
using lua_pushvalue_t = void(__cdecl *)(void *L, int idx);
using lua_pushcclosure_t = void(__cdecl *)(void *L, CFunction fn, int n);
using lua_createtable_t = void(__cdecl *)(void *L, int narr, int nrec);
using lua_getfield_t = void(__cdecl *)(void *L, int idx, const char *name);
using lua_setfield_t = void(__cdecl *)(void *L, int idx, const char *name);
using lua_rawget_t = void(__cdecl *)(void *L, int idx);
using lua_rawset_t = void(__cdecl *)(void *L, int idx);
using lua_settable_t = void(__cdecl *)(void *L, int idx);
using lua_insert_t = void(__cdecl *)(void *L, int idx);
using lua_remove_t = void(__cdecl *)(void *L, int idx);
using lua_gettop_t = int(__cdecl *)(void *L);
using lua_settop_t = void(__cdecl *)(void *L, int idx);
using lua_type_t = int(__cdecl *)(void *L, int idx);
using lua_typename_t = const char *(__cdecl *)(void *L, int type);
// Raises the engine's own "bad argument" error for a non-string; `len` may be null.
using luaL_checklstring_t = const char *(__cdecl *)(void *L, int narg, unsigned int *len);
// Raises the engine's own "bad argument #narg to 'f' (<t> expected, got <x>)"
// when the value at `narg` is not of type `t`.
using luaL_checktype_t = void(__cdecl *)(void *L, int narg, int t);
using lua_touserdata_t = void *(__cdecl *)(void *L, int idx);
using lua_toboolean_t = int(__cdecl *)(void *L, int idx);
// luaL_error is variadic — the typedef stops at the format string;
// callers supply additional args at the call site (cdecl pushes them).
using luaL_error_t = int(__cdecl *)(void *L, const char *fmt, ...);
using lua_error_t = int(__cdecl *)(void *L);
using luaL_argerror_t = int(__cdecl *)(void *L, int narg, const char *extramsg);
using lua_pcall_t = int(__cdecl *)(void *L, int nargs, int nresults, int errfunc);
using lua_rawseti_t = void(__cdecl *)(void *L, int idx, int n);
using lua_rawgeti_t = void(__cdecl *)(void *L, int idx, int n);
using lua_objlen_t = unsigned int(__cdecl *)(void *L, int idx);
using lua_next_t = int(__cdecl *)(void *L, int idx);
using lua_checkstack_t = int(__cdecl *)(void *L, int size);
using lua_gettable_t = void(__cdecl *)(void *L, int idx);
using lua_newuserdata_t = void *(__cdecl *)(void *L, unsigned int size);
using lua_getmetatable_t = int(__cdecl *)(void *L, int idx);
using lua_setmetatable_t = int(__cdecl *)(void *L, int idx);
using lua_topointer_t = const void *(__cdecl *)(void *L, int idx);
using lua_getupvalue_t = const char *(__cdecl *)(void *L, int funcindex, int n);
using lua_iscfunction_t = int(__cdecl *)(void *L, int idx);
using luaL_ref_t = int(__cdecl *)(void *L, int t);
using luaL_unref_t = void(__cdecl *)(void *L, int t, int ref);
using lua_replace_t = void(__cdecl *)(void *L, int idx);
using lua_rawequal_t = int(__cdecl *)(void *L, int idx1, int idx2);
using lua_call_t = void(__cdecl *)(void *L, int nargs, int nresults);
using luaL_checkany_t = void(__cdecl *)(void *L, int narg);
using luaL_optinteger_t = int(__cdecl *)(void *L, int narg, int def);

// Lua 5.1's activation record, unchanged in this client (lua_getstack
// writes i_ci at +0x60).
struct Debug {
    int event;
    const char *name;
    const char *namewhat;
    const char *what; // (S) "Lua", "C", "main" or "tail"
    const char *source;
    int currentline;
    int nups;
    int linedefined;
    int lastlinedefined;
    char short_src[60];
    int i_ci; // the level's call record, counted from the state's base record
};
static_assert(offsetof(Debug, i_ci) == 0x60, "lua_Debug layout");

using lua_getstack_t = int(__cdecl *)(void *L, int level, Debug *ar);
using lua_getinfo_t = int(__cdecl *)(void *L, const char *what, Debug *ar);

extern const lua_isnumber_t IsNumber;
extern const lua_isstring_t IsString;
extern const lua_tonumber_t ToNumber;
// lua_tointeger: the number rounded as the engine's lua_Integer cast does, 0
// for a value that is not a number.
extern const lua_tointeger_t ToInteger;
extern const lua_tolstring_t ToLString;
extern const lua_pushnumber_t PushNumber;
extern const lua_pushnil_t PushNil;
extern const lua_pushboolean_t PushBoolean;
// Convenience overload — takes a real `bool` so callers don't have to
// `static_cast<int>(...)` at every site. The engine's lua_pushboolean
// takes int (any non-zero = true), so this just funnels through.
inline void PushBool(void *L, bool b) { PushBoolean(L, b ? 1 : 0); }
extern const lua_pushstring_t PushString;
// Binary-safe string push — keeps embedded NULs, does not stop at the
// first one like PushString. Use for any output that can contain raw
// bytes (hex/base64/compressed/serialized blobs).
extern const lua_pushlstring_t PushLString;
extern const lua_pushvalue_t PushValue;
extern const lua_pushcclosure_t PushCClosure;
extern const lua_createtable_t CreateTable;
// Helper: lua_newtable(L) is lua_createtable(L, 0, 0) — pushes a fresh empty table.
inline void NewTable(void *L) { CreateTable(L, 0, 0); }
extern const lua_getfield_t GetField;
extern const lua_setfield_t SetField;
extern const lua_rawget_t RawGet;
extern const lua_rawset_t RawSet;
// Metamethod-aware table set (lua_settable): `t[k] = v` honoring __newindex,
// unlike RawSet. Mixin uses it to preserve `object[k] = v` copy semantics.
extern const lua_settable_t SetTable;
// Helper: lua_setglobal(L, name) is lua_setfield(L, LUA_GLOBALSINDEX, name).
inline void SetGlobal(void *L, const char *name) { SetField(L, GLOBALS_INDEX, name); }
inline void GetGlobal(void *L, const char *name) { GetField(L, GLOBALS_INDEX, name); }
// Convenience: `_G[name] = value` for a numeric global.
inline void SetGlobalNumber(void *L, const char *name, double value) {
    PushNumber(L, value);
    SetGlobal(L, name);
}
// Helpers: `table[name] = value` for the table currently on top of
// the stack. PushNumber/PushString puts the value at -1 (table shifts
// to -2); SetField on -2 sets table[name] = top and pops the value,
// leaving the table on top.
inline void SetFieldNumber(void *L, const char *name, double value) {
    PushNumber(L, value);
    SetField(L, -2, name);
}
inline void SetFieldString(void *L, const char *name, const char *value) {
    PushString(L, value);
    SetField(L, -2, name);
}
inline void SetFieldBool(void *L, const char *name, bool value) {
    PushBoolean(L, value ? 1 : 0);
    SetField(L, -2, name);
}
extern const lua_insert_t Insert;
extern const lua_remove_t Remove;
extern const lua_gettop_t GetTop;
extern const lua_settop_t SetTop;
extern const lua_type_t Type;
extern const lua_typename_t TypeName;
extern const luaL_checklstring_t CheckLString;
extern const luaL_checktype_t CheckType;
extern const lua_touserdata_t ToUserdata;
extern const lua_toboolean_t ToBoolean;
extern const luaL_error_t Error;
// lua_error: raises the value on top, with no position in front.
extern const lua_error_t RawError;
// luaL_argerror: raises "bad argument #narg to 'func' (extramsg)". The modern
// client raises a C_ function's "Usage: ..." string this way when an argument
// is missing or invalid.
extern const luaL_argerror_t ArgError;
extern const lua_pcall_t PCall;
extern const lua_rawseti_t RawSetI;
// lua_rawgeti(L, idx, n): pushes t[n] for the table at `idx`, without
// metamethods.
extern const lua_rawgeti_t RawGetI;
// lua_objlen(L, idx): a table's length (#t, no __len), a string's length.
extern const lua_objlen_t ObjLen;
// lua_next(L, idx): pops a key from the stack, pushes the next key+value
// pair from the table at `idx`, and returns non-zero — or pushes nothing
// and returns 0 at the end of the table. The standard table-iteration
// primitive (JSON/CBOR serialization walk arbitrary Lua tables with it).
extern const lua_next_t Next;

// lua_checkstack(L, size): ensures `size` more values fit on the stack,
// returning 0 if it can't grow that far. A C function starts with only
// LUA_MINSTACK (20) free slots, so call this before pushing a count the
// caller controls (e.g. the slot list `C_UnitAuras.GetAuraSlots` returns).
extern const lua_checkstack_t CheckStack;

// Metamethod-aware `t[k]` (lua_gettable): pops the key, pushes the value.
extern const lua_gettable_t GetTable;
// A new full userdata of `size` bytes, pushed.
extern const lua_newuserdata_t NewUserdata;
// Pushes the value's metatable and returns 1, or pushes nothing and returns 0.
extern const lua_getmetatable_t GetMetatable;
// Pops a table and makes it the metatable of the value at `idx`.
extern const lua_setmetatable_t SetMetatable;
// The value's address (tables, functions, userdata, threads), else null.
extern const lua_topointer_t ToPointer;
// Pushes upvalue `n` of the function at `funcindex` and returns its name;
// null, with nothing pushed, past the last.
extern const lua_getupvalue_t GetUpvalue;
// True for a C function.
extern const lua_iscfunction_t IsCFunction;
// luaL_ref(L, t): pops the top value into table `t` and returns its key.
extern const luaL_ref_t Ref;
extern const luaL_unref_t Unref;
// lua_replace(L, idx): pops the top value into `idx`.
extern const lua_replace_t Replace;
// lua_rawequal / lua_equal: 1 when the two values are equal, without or with
// `__eq`; 0 when either index is not valid. `__eq` may raise an error.
extern const lua_rawequal_t RawEqual;
int Equal(void *L, int idx1, int idx2);
// lua_call: an unprotected call; an error passes through to the caller.
extern const lua_call_t Call;
// luaL_checkany: raises "bad argument #narg to 'f' (value expected)" when
// there is no argument `narg` (a nil one is accepted).
extern const luaL_checkany_t CheckAny;
// luaL_optinteger: `def` for nil or none, else the number truncated; raises
// "number expected" for another value.
extern const luaL_optinteger_t OptInteger;
// lua_getstack: fills `ar` for call level `level` (0 is the running function)
// and returns 1, or 0 past the last level.
extern const lua_getstack_t GetStack;
// lua_getinfo: fills the fields `what` asks for; "f" also pushes the level's
// function (nil for a lost tail call).
extern const lua_getinfo_t GetInfo;

// lua_tostring is implemented in 5.1 as `lua_tolstring(L, idx, NULL)`.
// Wrap it so callers can write `Game::Lua::ToString(L, n)`.
inline const char *ToString(void *L, int idx) { return ToLString(L, idx, nullptr); }

// Byte length of the string at `idx` (binary-safe — the string's stored
// length, not a strlen to the first NUL). Implemented via lua_tolstring's
// out-length. Callers should already have validated the value is a string
// (lua_tolstring converts a number in place, which is a benign no-op here
// but not intended for other types).
inline unsigned int StrLen(void *L, int idx) {
    unsigned int len = 0;
    ToLString(L, idx, &len);
    return len;
}

// Pushes the engine's script error function, the one it passes to every script
// it runs, and returns its stack index, for lua_pcall's `errfunc`. It reports
// the error through the seterrorhandler function. Pushes nothing and returns 0
// before FrameScript has made it.
int PushErrorHandler(void *L);

// Returns the global `lua_State *` (read on demand from the engine's global).
// Callable outside a Lua callback, e.g. during LoadScriptFunctions setup.
void *State();

// Every function these two registrars bind is ALSO bound in
// `_G.WrathClassicAPI`, by value: `WrathClassicAPI.GetServerTime`,
// `WrathClassicAPI.C_Item.IsBound`. So the function stays reachable after
// something else replaces the global, and `WrathClassicAPI.X == X` until it
// does. Automatic; a module needs no extra call. See `MirrorRegistration` in
// Game.cpp for what it does not cover.

// Registers a single global Lua function (e.g. `GetSpellInfo`). The function
// must use the engine's Lua C-function ABI: `int __cdecl(void *L)`.
void RegisterGlobalFunction(const char *name, CFunction func);

// Registers `func` at `_G[tableName][methodName]`, creating the namespace
// table if it doesn't already exist. This is how modern WoW C_*-style APIs
// are bound — the engine has no built-in support for table-bound Lua
// functions, so we manipulate the globals table directly via the Lua C API.
void RegisterTableFunction(const char *tableName, const char *methodName,
                           CFunction func);

// Key/value pair for `RegisterIntegerEnum`. `key` becomes a field name
// (PascalCase, matching Blizzard's `Enum.*` naming) and `value` is the
// integer the enum field maps to.
struct EnumIntegerEntry {
    const char *key;
    int value;
};

// Registers `_G[parent][sub] = { key = value, ... }`, creating the
// `_G[parent]` table if it doesn't already exist. Used for Blizzard-style
// `Enum.Base64Variant = { Standard = 0, UrlSafe = 1 }` shapes. Call it from a
// module registration; `entries` must have static storage, because
// RestoreIntegerEnums reads them again later.
void RegisterIntegerEnum(const char *parent, const char *sub,
                         const EnumIntegerEntry *entries, int count);

// Registers again every enum of the current Lua state whose
// `_G[parent][sub]` is gone. A client's FrameXML can replace a whole parent
// table after our registrations run (FrostmourneRebuffed's SharedXML/Enum.lua
// runs `Enum = {}`). A value the client put at the same name stays.
void RestoreIntegerEnums();

} // namespace Lua

// Self-registration for API modules. Each module .cpp declares a file-scope
// `static const Game::ModuleAutoRegister _r{&RegisterLuaFunctions};`, which
// chains itself onto a global list at DLL-load time. `RunModuleRegistrations`
// is called once from the GameUI post-hook to fire them all, so DllMain.cpp
// doesn't need to know the modules exist.
//
// Order is unspecified (LIFO of static-init order across TUs). Modules must
// not depend on each other's registration side effects.
struct ModuleAutoRegister {
    using Fn = void (*)();
    explicit ModuleAutoRegister(Fn fn);
    Fn fn;
    ModuleAutoRegister *next;
};

void RunModuleRegistrations();

// Login-screen / glue registration. Callbacks fire on every glue entry, on the
// main thread, from the glue hook inside `CGlueMgr::Resume`: after Resume has
// replaced the Lua state and registered the engine's glue functions, before
// GlueXML.toc loads. The state is new on each visit, so Lua registrations are
// made again each time. A callback that registers something process-global
// (e.g. developer-console commands) must guard itself to run once. Declare a
// file-scope `static const Game::GlueModuleAutoRegister _g{&Register};`.
struct GlueModuleAutoRegister {
    using Fn = void (*)();
    explicit GlueModuleAutoRegister(Fn fn);
    Fn fn;
    GlueModuleAutoRegister *next;
};

void RunGlueModuleRegistrations();

// Per-glue-entry callbacks. These fire on every glue entry, from the same glue
// hook, after the `GlueModuleAutoRegister` chain and before GlueXML.toc loads:
// the first one at boot, each return to the login or character-select screen
// (logout, disconnect) and each glue UI reload.
// Use for state that must track the disk or the session at each glue visit.
// Declare a file-scope `static const Game::GlueEntryAutoRegister _e{&OnGlueEntry};`.
struct GlueEntryAutoRegister {
    using Fn = void (*)();
    explicit GlueEntryAutoRegister(Fn fn);
    Fn fn;
    GlueEntryAutoRegister *next;
};

void RunGlueEntryCallbacks();

// A loader-provided detour installer. The core records its feature hooks via
// HookAutoRegister and its lifecycle hooks via InstallCoreHooks, then installs
// both through this interface — so no core translation unit references a specific
// hook engine, and the same core sources build into either front-end. The
// front-ends supply the implementation:
//   * the LichLoader-injected DLL backs it with MinHook (create + queue-enable,
//     then one MH_ApplyQueued for the whole batch);
//   * a WXL extension backs it with WXL's chained hook registry, which also lets
//     our detours coexist with other extensions hooking the same engine seam.
// `Install` patches `target`, routes it to `detour`, and writes the callable
// trampoline to `*original`. Returns false on failure so the installer can
// fail-fast. Any batching/commit is the front-end's concern, performed after all
// Install calls have returned.
struct IHookHost {
    virtual bool Install(uintptr_t target, void *detour, void **original) = 0;

protected:
    ~IHookHost() = default;
};

// Installs the engine hooks that drive the module lifecycle, through `host`:
//   * in-game Lua-state ready    -> RunModuleRegistrations()  (bootstrap signal)
//   * in-game Lua-state teardown -> RunReloadCleanups()       (on /reload, /logout)
// and performs the data write that admits our DLL-resident C closures past the
// engine's "function pointer must live in Wow.exe's .text" gate. Both front-ends
// call this with their own IHookHost, so the bootstrap wiring — detours, offsets,
// and the gate write — lives in exactly one place; only the host differs.
// Returns false on the first Install failure.
bool InstallCoreHooks(IHookHost &host);

// Declarative hook registration. Each feature module declares a file-scope
// `static const Game::HookAutoRegister _hookreg{target, &hook_fn,
// reinterpret_cast<void**>(&original_fn)};`, which chains itself onto a global
// list at DLL-load time. `RunHookRegistrations(host)` walks the list and installs
// each hook through `host`, returning false on the first Install failure so the
// installer can fail-fast. The front-end applies/commits the batch afterwards.
//
// A target may carry only ONE detour — two modules registering the same address
// is rejected (see RunHookRegistrations). When two features need the same seam,
// one module owns the hook and calls them in an explicit order; see
// src/addons/TocExecutor.cpp.
struct HookAutoRegister {
    HookAutoRegister(uintptr_t target, void *hook, void **original);
    uintptr_t target;
    void *hook;
    void **original;
    HookAutoRegister *next;
};

bool RunHookRegistrations(IHookHost &host);

// Self-registration for per-/reload state cleanup. A module that keeps
// file-static state which goes STALE across a game /reload or /logout
// declares a file-scope
// `static const Game::ReloadAutoRegister _reload{&PrepareForReload};`
// right after its `void PrepareForReload()`. `RunReloadCleanups()` — called
// from the FrameScript-shutdown hook in DllMain BEFORE the engine destroys
// the in-game Lua state — fires them all, so DllMain doesn't hand-maintain
// the list and a new module can't forget to wire itself in.
//
// State is "reload-fragile" when it survives in C++ but its meaning does not:
//   - Lua registry refs / handler cells (the Lua state reset invalidates them);
//   - maps/sets keyed by a frame/object POINTER (the allocator recycles
//     addresses, so an old entry aliases an unrelated new object);
//   - cached event-slot indices (rebuilt when the event table is rebuilt).
// The callback runs while the OLD state is still valid, so it can release
// Lua refs. A pure-C++ cache keyed by spellID/itemID is NOT fragile and must
// not register.
//
// Same lifetime + ordering rules as ModuleAutoRegister: static-init chaining,
// undefined cross-TU order — fine, because each callback clears only its OWN
// state.
struct ReloadAutoRegister {
    using Fn = void (*)();
    explicit ReloadAutoRegister(Fn fn);
    Fn fn;
    ReloadAutoRegister *next;
};

void RunReloadCleanups();

} // namespace Game
