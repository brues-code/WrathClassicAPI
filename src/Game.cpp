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

#include "Game.h"
#include "Offsets.h"

#include <vector>

namespace Game {

namespace Lua {
// Each entry binds a typed function pointer in `Game::Lua::` to the
// corresponding raw VA in `Offsets`. The X-macro keeps the column-aligned
// list visually scannable and removes the cast boilerplate.
#define WRATHCLASSICAPI_LUA_BINDINGS(F)               \
    F(IsNumber,    lua_isnumber,    LUA_IS_NUMBER)    \
    F(IsString,    lua_isstring,    LUA_IS_STRING)    \
    F(ToNumber,    lua_tonumber,    LUA_TO_NUMBER)    \
    F(ToInteger,   lua_tointeger,   LUA_TO_INTEGER)   \
    F(ToLString,   lua_tolstring,   LUA_TO_LSTRING)   \
    F(PushNumber,  lua_pushnumber,  LUA_PUSH_NUMBER)  \
    F(PushNil,     lua_pushnil,     LUA_PUSH_NIL)     \
    F(PushBoolean, lua_pushboolean, LUA_PUSH_BOOLEAN) \
    F(PushString,  lua_pushstring,  LUA_PUSH_STRING)  \
    F(PushLString, lua_pushlstring, LUA_PUSH_LSTRING) \
    F(PushValue,   lua_pushvalue,   LUA_PUSH_VALUE)   \
    F(PushCClosure,lua_pushcclosure,LUA_PUSH_CCLOSURE)\
    F(CreateTable, lua_createtable, LUA_CREATE_TABLE) \
    F(GetField,    lua_getfield,    LUA_GET_FIELD)    \
    F(SetField,    lua_setfield,    LUA_SET_FIELD)    \
    F(RawGet,      lua_rawget,      LUA_RAW_GET)      \
    F(RawSet,      lua_rawset,      LUA_RAW_SET)      \
    F(SetTable,    lua_settable,    LUA_SET_TABLE)    \
    F(Insert,      lua_insert,      LUA_INSERT)       \
    F(Remove,      lua_remove,      LUA_REMOVE)       \
    F(GetTop,      lua_gettop,      LUA_GET_TOP)      \
    F(SetTop,      lua_settop,      LUA_SET_TOP)      \
    F(Type,        lua_type,        LUA_TYPE)         \
    F(TypeName,    lua_typename,    LUA_TYPE_NAME)    \
    F(CheckLString,luaL_checklstring,LUAL_CHECK_LSTRING)\
    F(CheckType,   luaL_checktype,  LUAL_CHECK_TYPE)  \
    F(ToUserdata,  lua_touserdata,  LUA_TO_USERDATA)  \
    F(ToBoolean,   lua_toboolean,   LUA_TO_BOOLEAN)   \
    F(Error,       luaL_error,      LUAL_ERROR)       \
    F(RawError,    lua_error,       LUA_ERROR)        \
    F(ArgError,    luaL_argerror,   LUAL_ARG_ERROR)   \
    F(PCall,       lua_pcall,       LUA_PCALL)        \
    F(RawSetI,     lua_rawseti,     LUA_RAW_SETI)     \
    F(RawGetI,     lua_rawgeti,     LUA_RAW_GETI)     \
    F(ObjLen,      lua_objlen,      LUA_OBJLEN)       \
    F(Next,        lua_next,        LUA_NEXT)         \
    F(CheckStack,  lua_checkstack,  LUA_CHECK_STACK)  \
    F(GetTable,    lua_gettable,    LUA_GET_TABLE)    \
    F(NewUserdata, lua_newuserdata, LUA_NEW_USERDATA) \
    F(GetMetatable,lua_getmetatable,LUA_GET_METATABLE)\
    F(SetMetatable,lua_setmetatable,LUA_SET_METATABLE)\
    F(ToPointer,   lua_topointer,   LUA_TO_POINTER)   \
    F(GetUpvalue,  lua_getupvalue,  LUA_GET_UPVALUE)  \
    F(IsCFunction, lua_iscfunction, LUA_IS_C_FUNCTION)\
    F(Ref,         luaL_ref,        LUAL_REF)         \
    F(Unref,       luaL_unref,      LUAL_UNREF)       \
    F(Replace,     lua_replace,     LUA_REPLACE)      \
    F(RawEqual,    lua_rawequal,    LUA_RAW_EQUAL)    \
    F(Call,        lua_call,        LUA_CALL)         \
    F(CheckAny,    luaL_checkany,   LUAL_CHECK_ANY)   \
    F(OptInteger,  luaL_optinteger, LUAL_OPT_INTEGER) \
    F(GetStack,    lua_getstack,    LUA_GET_STACK)    \
    F(GetInfo,     lua_getinfo,     LUA_GET_INFO)

#define WRATHCLASSICAPI_BIND_LUA(Name, Typedef, Offset) \
    const Typedef##_t Name = reinterpret_cast<Typedef##_t>(Offsets::Offset);
WRATHCLASSICAPI_LUA_BINDINGS(WRATHCLASSICAPI_BIND_LUA)
#undef WRATHCLASSICAPI_BIND_LUA
#undef WRATHCLASSICAPI_LUA_BINDINGS

namespace {
// FrameScript_RegisterFunction in 3.3.5 is cdecl(name, func) — the
// vanilla 1.12 build used fastcall, which is the load-bearing ABI
// difference. Reading: lua_pushcclosure(L, func, 0);
// lua_pushstring(L, name); lua_insert(L, -2);
// lua_settable(L, LUA_GLOBALSINDEX).
using FrameScript_RegisterFunction_t = void(__cdecl *)(const char *name, CFunction func);
} // namespace

void *State() {
    return *reinterpret_cast<void **>(static_cast<uintptr_t>(Offsets::VAR_LUA_STATE));
}

namespace {
// index2adr: the TValue at a stack or pseudo index (see FUN_LUA_INDEX2ADR).
const void *IndexToValue(void *L, int idx) {
    const uint32_t fn = Offsets::FUN_LUA_INDEX2ADR;
    const void *value;
    __asm {
        mov ecx, L
        mov eax, idx
        call fn
        mov value, eax
    }
    return value;
}
} // namespace

// lapi.c's lua_equal: 0 for no value at either index, else equalobj — the
// types match and luaV_equalval says equal.
int Equal(void *L, int idx1, int idx2) {
    const int type = Type(L, idx1);
    if (type == TYPE_NONE || Type(L, idx2) != type)
        return 0;
    using EqualVal_t = int(__cdecl *)(void *L, const void *t1, const void *t2);
    return reinterpret_cast<EqualVal_t>(Offsets::FUN_LUAV_EQUALVAL)(L, IndexToValue(L, idx1),
                                                                  IndexToValue(L, idx2));
}

int PushErrorHandler(void *L) {
    const int ref = *reinterpret_cast<const int *>(
        static_cast<uintptr_t>(Offsets::VAR_FRAMESCRIPT_ERROR_FUNCTION_REF));
    if (ref <= 0)
        return 0;
    RawGetI(L, REGISTRY_INDEX, ref);
    return GetTop(L);
}

namespace {

// Leaves `_G[name]` on top of the stack, first binding a new table there if
// it holds no table. Always `lua_createtable`: an early version used the
// value at an old `LUA_NEW_TABLE` offset, which was a `lua_State`
// (lua_newthread), and crashed in `luaH_resize` on the first field write.
void PushGlobalTable(void *L, const char *name) {
    GetField(L, GLOBALS_INDEX, name);  // [value]
    if (Type(L, -1) == TYPE_TABLE)
        return;
    SetTop(L, -2);                     // pop the non-table.        []
    CreateTable(L, 0, 1);              //                           [tbl]
    PushValue(L, -1);                  //                           [tbl, tbl]
    SetField(L, GLOBALS_INDEX, name);  // _G[name] = tbl; pops.     [tbl]
}

// Same, one level down, with `parent` on top of the stack: leaves
// `[parent, parent[name]]`. Raw access, so a table with a metatable can't
// divert the read or the write.
void PushSubTable(void *L, const char *name) {
    PushString(L, name);               //                           [parent, name]
    RawGet(L, -2);                     //                           [parent, value]
    if (Type(L, -1) == TYPE_TABLE)
        return;
    SetTop(L, -2);                     // pop the non-table.        [parent]
    CreateTable(L, 0, 1);              //                           [parent, sub]
    PushString(L, name);               //                           [parent, sub, name]
    PushValue(L, -2);                  //                           [parent, sub, name, sub]
    RawSet(L, -4);                     // parent[name] = sub.       [parent, sub]
}

// Every function the registrars below bind is also bound in `_G.WrathClassicAPI`
// (`WrathClassicAPI.GetServerTime`, `WrathClassicAPI.C_Item.IsBound`). A
// global belongs to whoever writes it last, and FrameXML and every addon load
// after these registrations, so any of our names can be replaced with no
// error. Nothing else writes this table, so our function stays reachable, and
// `WrathClassicAPI.X == X` tells whether the global is still ours.
//
// It runs here, at registration, so the copy is our function: a Lua copy made
// by the embedded addon would run after FrameXML and could copy a replacement.
// It reads the bound value back instead of making a second closure, so the
// equality holds. Not covered: frame methods, which are not globals, and
// enums, which are values, so a copy could not show a replacement.
constexpr const char *kMirrorTable = "WrathClassicAPI";

void MirrorRegistration(const char *tableName, const char *name) {
    void *L = State();
    if (L == nullptr)
        return;
    const int top = GetTop(L);

    // Read back what the registration bound.
    if (tableName != nullptr) {
        PushGlobalTable(L, tableName);    // [src]
        PushString(L, name);              // [src, name]
        RawGet(L, -2);                    // [src, value]
    } else {
        GetField(L, GLOBALS_INDEX, name); // [value]
    }
    if (Type(L, -1) != TYPE_FUNCTION) {
        SetTop(L, top);                   // nothing was bound; nothing to mirror
        return;
    }
    const int value = GetTop(L);          // absolute, so the pushes below can't skew it

    PushGlobalTable(L, kMirrorTable);     // [..., mirror]
    if (tableName != nullptr)
        PushSubTable(L, tableName);       // [..., mirror, sub]
    PushString(L, name);
    PushValue(L, value);
    RawSet(L, -3);                        // target[name] = value
    SetTop(L, top);
}

} // namespace

void RegisterGlobalFunction(const char *name, CFunction func) {
    auto fn = reinterpret_cast<FrameScript_RegisterFunction_t>(
        Offsets::FUN_FRAMESCRIPT_REGISTER_FUNCTION);
    fn(name, func);
    MirrorRegistration(nullptr, name);
}

// Registers `func` at `_G[tableName][methodName]`. If the namespace
// doesn't already exist, creates an empty table for it.
void RegisterTableFunction(const char *tableName, const char *methodName, CFunction func) {
    void *L = State();
    if (L == nullptr)
        return;
    PushGlobalTable(L, tableName);           // [tbl]
    PushCClosure(L, func, 0);                // [tbl, closure]
    SetField(L, -2, methodName);             // tbl[methodName] = closure; pops closure. [tbl]
    SetTop(L, -2);                           // pop tbl. []
    MirrorRegistration(tableName, methodName);
}

namespace {

struct IntegerEnum {
    const char *parent;
    const char *sub;
    const EnumIntegerEntry *entries;
    int count;
};

// The enums registered into the current Lua state, for RestoreIntegerEnums.
// Each new state starts the list again (RunModuleRegistrations,
// RunGlueModuleRegistrations).
std::vector<IntegerEnum> g_integerEnums;

// Assigns `_G[e.parent][e.sub]`, creating `_G[e.parent]` if it doesn't exist.
// With `onlyIfMissing`, leaves a value already at `_G[e.parent][e.sub]` as it
// is.
void SetIntegerEnum(void *L, const IntegerEnum &e, bool onlyIfMissing) {
    PushGlobalTable(L, e.parent);             // [parentTbl]

    if (onlyIfMissing) {
        GetField(L, -1, e.sub);               // [parentTbl, existing]
        const bool present = Type(L, -1) != TYPE_NIL;
        SetTop(L, -2);                        // [parentTbl]
        if (present) {
            SetTop(L, -2);                    // []
            return;
        }
    }

    // Build the sub-table and populate it, then assign parentTbl[sub].
    CreateTable(L, 0, e.count);               // [parentTbl, subTbl]
    for (int i = 0; i < e.count; ++i) {
        PushNumber(L, static_cast<double>(e.entries[i].value)); // [.., subTbl, val]
        SetField(L, -2, e.entries[i].key);    // subTbl[key] = val; pops. [.., subTbl]
    }
    SetField(L, -2, e.sub);                   // parentTbl[sub] = subTbl; pops. [parentTbl]
    SetTop(L, -2);                            // pop parentTbl. []
}

} // namespace

void RegisterIntegerEnum(const char *parent, const char *sub,
                         const EnumIntegerEntry *entries, int count) {
    void *L = State();
    if (L == nullptr)
        return;
    const IntegerEnum e{parent, sub, entries, count};
    g_integerEnums.push_back(e);
    SetIntegerEnum(L, e, /*onlyIfMissing=*/false);
}

void RestoreIntegerEnums() {
    void *L = State();
    if (L == nullptr)
        return;
    for (const IntegerEnum &e : g_integerEnums)
        SetIntegerEnum(L, e, /*onlyIfMissing=*/true);
}

} // namespace Lua

namespace {
ModuleAutoRegister *g_moduleHead = nullptr;
GlueModuleAutoRegister *g_glueHead = nullptr;
GlueEntryAutoRegister *g_glueEntryHead = nullptr;
HookAutoRegister *g_hookHead = nullptr;
ReloadAutoRegister *g_reloadHead = nullptr;
} // namespace

ModuleAutoRegister::ModuleAutoRegister(Fn f) : fn(f), next(g_moduleHead) {
    g_moduleHead = this;
}

void RunModuleRegistrations() {
    Lua::g_integerEnums.clear();
    for (auto *node = g_moduleHead; node != nullptr; node = node->next)
        node->fn();
}

GlueModuleAutoRegister::GlueModuleAutoRegister(Fn f) : fn(f), next(g_glueHead) {
    g_glueHead = this;
}

void RunGlueModuleRegistrations() {
    // Runs on every glue entry: CGlueMgr::Resume replaces the Lua state each
    // time, so every glue visit needs the functions registered again.
    // Main-thread only.
    Lua::g_integerEnums.clear();
    for (auto *node = g_glueHead; node != nullptr; node = node->next)
        node->fn();
}

GlueEntryAutoRegister::GlueEntryAutoRegister(Fn f) : fn(f), next(g_glueEntryHead) {
    g_glueEntryHead = this;
}

void RunGlueEntryCallbacks() {
    for (auto *node = g_glueEntryHead; node != nullptr; node = node->next)
        node->fn();
}

HookAutoRegister::HookAutoRegister(uintptr_t target, void *hook, void **original)
    : target(target), hook(hook), original(original), next(g_hookHead) {
    g_hookHead = this;
}

bool RunHookRegistrations(IHookHost &host) {
    for (auto *node = g_hookHead; node != nullptr; node = node->next) {
        // One detour per target. MinHook rejects a second hook on an address
        // outright, while a chaining host would accept it and run both with no
        // defined order between them — so two modules hooking the same function
        // is a bug that would otherwise surface on only one front-end. Reject it
        // here so every front-end fails the same way: give the target a single
        // owning module and have it call the features in an explicit order (see
        // src/addons/TocExecutor.cpp).
        for (auto *prior = g_hookHead; prior != node; prior = prior->next)
            if (prior->target == node->target)
                return false;
        if (!host.Install(node->target, node->hook, node->original))
            return false;
    }
    return true;
}

ReloadAutoRegister::ReloadAutoRegister(Fn f) : fn(f), next(g_reloadHead) {
    g_reloadHead = this;
}

void RunReloadCleanups() {
    for (auto *node = g_reloadHead; node != nullptr; node = node->next)
        node->fn();
}

} // namespace Game
