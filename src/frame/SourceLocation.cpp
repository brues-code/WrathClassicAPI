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

// `region:GetSourceLocation()`, `GetSourceLocation()` and
// `AddSourceLocationExclude(fileName)`, as 3.80 has them, and the
// `enableSourceLocationLookup` cvar. ClassicAPI's src/frame/SourceLocation.cpp
// is the 1.12 port.
//
// 3.80 keeps a file and a line on every region and formats them "%s:%d"
// (FUN_1405C7870), the file being "UnknownFile" for none (file id 0) or while
// enableSourceLocationLookup (default "1", "Allows addon file name lookup for
// debugging help") is 0. A region with no record answers "UnknownFile:0".
//
// An object an XML file defines takes its element's file and line
// (Xml::NodeLine), as 3.80's region XML load sets it from each node it loads
// (FUN_1405938A0): templates first, the object's own element last, so its own
// stays. That is each frame node (Xml::FrameLoad) and each texture and font
// string node (their LoadXML).
//
// A script-made object takes its creator's location as 3.80's capture
// (FUN_1405B7000) finds it: from level 1 of the Lua stack up, the first level
// whose chunk is a file ("@path"; 3.3.5 names a file's chunk so, FUN_LUA_LOAD_FILE)
// and whose path doesn't end with an excluded name; the file is the path
// without its '@'. A `/run` line has no file level of its own, so the object
// takes the file that ran it, if any. That is:
//   - for CreateFrame, every frame its build makes, the templates' child frames
//     included (the builder's call from Script_CreateFrame, FUN_XML_FRAME_BUILD),
//     unless an XML file has started loading since the call began (a LoadAddOn
//     from an OnLoad): that file's frames are its own;
//   - for CreateTexture and CreateFontString, the new region, unless it loaded
//     a template, whose element stays, as 3.80's script create leaves it.
// A texture or font string with no record of its own answers with its frame's.
//
// The global GetSourceLocation() answers level 2 of the Lua stack, the caller
// of the function that called it, from the chunk's raw name ("@path:line",
// "=[C]:-1" for a C level), and nothing past the stack's top (FUN_140C6A1E0).
// AddSourceLocationExclude appends a name (an empty one is ignored); 3.80
// matches it against the end of the whole path, case and all.

#include "frame/SourceLocation.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "fontstring/Methods.h"
#include "frame/Lifetime.h"
#include "frame/Methods.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/NodeLine.h"

#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#pragma intrinsic(_ReturnAddress)

namespace Frame::SourceLocation {

namespace {

constexpr const char *kUnknownFile = "UnknownFile";

struct Location {
    const char *file; // the interned path, or nullptr for UnknownFile
    int line;
};

std::unordered_map<void *, Location> g_locations;
// Each path once, for the process's life, as 3.80's file table keeps them.
std::unordered_set<std::string> g_files;
std::vector<std::string> g_excludes;
CVar::Handle g_lookup = nullptr;

bool LookupEnabled() { return g_lookup == nullptr || CVar::Int(g_lookup) != 0; }

const char *Intern(const char *path) { return g_files.emplace(path).first->c_str(); }

bool Excluded(const char *source) {
    const size_t length = std::strlen(source);
    for (const std::string &name : g_excludes)
        if (name.size() <= length && std::memcmp(source + length - name.size(), name.data(), name.size()) == 0)
            return true;
    return false;
}

// 3.80's capture, on the main state as 3.80 reads it.
bool Capture(Location &out) {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return false;
    Game::Lua::Debug ar{};
    for (int level = 1; Game::Lua::GetStack(L, level, &ar); ++level) {
        if (!Game::Lua::GetInfo(L, "Sl", &ar) || ar.source == nullptr || ar.source[0] != '@' ||
            Excluded(ar.source))
            continue;
        out.file = LookupEnabled() ? Intern(ar.source + 1) : nullptr;
        out.line = std::max(ar.currentline, 0);
        return true;
    }
    return false;
}

// --- Script-made frames ---------------------------------------------------

// The CreateFrame builds in progress, innermost last: an OnLoad inside a build
// may call CreateFrame again.
struct Scope {
    bool captured;
    Location location;
    int fileDepth; // Xml::NodeLine::FileDepth when the build began
};
std::vector<Scope> g_scopes;

using Build_t = void *(__cdecl *)(const void *node, void *parent, void *status);
Build_t g_build = nullptr;

void *__cdecl Build_h(const void *node, void *parent, void *status) {
    if (_ReturnAddress() != reinterpret_cast<void *>(Offsets::RET_CREATE_FRAME_BUILD))
        return g_build(node, parent, status);
    Scope scope{};
    scope.captured = Capture(scope.location);
    scope.fileDepth = Xml::NodeLine::FileDepth();
    g_scopes.push_back(scope);
    void *frame = g_build(node, parent, status);
    g_scopes.pop_back();
    return frame;
}

// --- XML-defined objects --------------------------------------------------

// The element's location, as the object's record.
void RecordNode(void *object, const void *node) {
    if (const Xml::NodeLine::Location *line = Xml::NodeLine::Get(node))
        g_locations[object] = {LookupEnabled() ? line->file : nullptr, line->line};
}

void OnFrameNode(void *frame, const void *node, void *) {
    if (!g_scopes.empty() && g_scopes.back().fileDepth == Xml::NodeLine::FileDepth()) {
        if (g_scopes.back().captured)
            g_locations[frame] = g_scopes.back().location;
        return;
    }
    RecordNode(frame, node);
}

using RegionLoad_t = void(__fastcall *)(void *layout, void *edx, const void *node, void *status);
RegionLoad_t g_textureLoad = nullptr;
RegionLoad_t g_fontStringLoad = nullptr;

template <RegionLoad_t *Original>
void __fastcall RegionLoad_h(void *layout, void *edx, const void *node, void *status) {
    (*Original)(layout, edx, node, status);
    if (layout != nullptr && node != nullptr)
        RecordNode(static_cast<uint8_t *>(layout) - Offsets::OFF_REGION_LAYOUT, node);
}

// --- Script-made textures and font strings --------------------------------

Game::Lua::CFunction g_createTexture = nullptr;
Game::Lua::CFunction g_createFontString = nullptr;

template <Game::Lua::CFunction *Original, uintptr_t TypeVar> int __cdecl CreateRegion_h(void *L) {
    Location location{};
    const bool captured = Capture(location);
    const int pushed = (*Original)(L);
    if (captured && pushed > 0) {
        if (void *region = UI::FrameObject::Resolve(L, -1, UI::FrameObject::TypeId(TypeVar)))
            g_locations.emplace(region, location);
    }
    return pushed;
}

// --- Lifetime -------------------------------------------------------------

void Forget(void *object) { g_locations.erase(object); }

using RegionDtor_t = void(__fastcall *)(void *region);
RegionDtor_t g_regionDtor = nullptr;

void __fastcall RegionDtor_h(void *region) {
    Forget(region);
    g_regionDtor(region);
}

// --- Lua ------------------------------------------------------------------

const Location *Find(void *object, bool region) {
    auto it = g_locations.find(object);
    if (it == g_locations.end() && region) {
        if (void *frame = *reinterpret_cast<void *const *>(static_cast<const uint8_t *>(object) +
                                                         Offsets::OFF_REGION_PARENT))
            it = g_locations.find(frame);
    }
    return it != g_locations.end() ? &it->second : nullptr;
}

template <uintptr_t TypeVar, bool Region> int __cdecl Script_RegionGetSourceLocation(void *L) {
    void *self = UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(TypeVar));
    if (self == nullptr)
        return 0;
    Game::Lua::PushString(L, Text(self, Region).c_str());
    return 1;
}

int __cdecl Script_GetSourceLocation(void *L) {
    void *M = Game::Lua::State();
    Game::Lua::Debug ar{};
    if (M == nullptr || !Game::Lua::GetStack(M, 2, &ar))
        return 0;
    Game::Lua::GetInfo(M, "Sl", &ar);
    char text[512];
    std::snprintf(text, sizeof text, "%s:%d", ar.source != nullptr ? ar.source : "", ar.currentline);
    Game::Lua::PushString(L, text);
    return 1;
}

int __cdecl Script_AddSourceLocationExclude(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::ArgError(L, 1, "Usage: AddSourceLocationExclude(fileName)");
        return 0;
    }
    const char *name = Game::Lua::ToString(L, 1);
    if (name[0] != '\0')
        g_excludes.emplace_back(name);
    return 0;
}

// The names come again from the code that loads into the new interface.
void PrepareForReload() { g_excludes.clear(); }

void RegisterLuaFunctions() {
    g_lookup = CVar::Register("enableSourceLocationLookup",
                              "Allows addon file name lookup for debugging help", "1");
    Game::Lua::RegisterGlobalFunction("GetSourceLocation", &Script_GetSourceLocation);
    Game::Lua::RegisterGlobalFunction("AddSourceLocationExclude", &Script_AddSourceLocationExclude);
}

const Frame::Methods::Entry kFrameMethods[] = {
    {"GetSourceLocation", &Script_RegionGetSourceLocation<Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE, false>},
};
const Frame::Methods::Entry kTextureMethods[] = {
    {"GetSourceLocation", &Script_RegionGetSourceLocation<Offsets::VAR_TEXTURE_OBJECT_TYPE, true>},
};
const Frame::Methods::Entry kFontStringMethods[] = {
    {"GetSourceLocation", &Script_RegionGetSourceLocation<Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE, true>},
};

const Frame::Methods::AutoRegister _frameMethods{kFrameMethods, static_cast<int>(std::size(kFrameMethods))};
const Texture::Methods::AutoRegister _textureMethods{kTextureMethods,
                                                     static_cast<int>(std::size(kTextureMethods))};
const FontString::Methods::AutoRegister _fontStringMethods{kFontStringMethods,
                                                           static_cast<int>(std::size(kFontStringMethods))};

const Game::HookAutoRegister _build{Offsets::FUN_XML_FRAME_BUILD, reinterpret_cast<void *>(&Build_h),
                                    reinterpret_cast<void **>(&g_build)};
const Game::HookAutoRegister _createTexture{
    Offsets::FUN_SCRIPT_CREATE_TEXTURE,
    reinterpret_cast<void *>(&CreateRegion_h<&g_createTexture, Offsets::VAR_TEXTURE_OBJECT_TYPE>),
    reinterpret_cast<void **>(&g_createTexture)};
const Game::HookAutoRegister _createFontString{
    Offsets::FUN_SCRIPT_CREATE_FONTSTRING,
    reinterpret_cast<void *>(&CreateRegion_h<&g_createFontString, Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE>),
    reinterpret_cast<void **>(&g_createFontString)};
const Game::HookAutoRegister _textureLoad{Offsets::FUN_SIMPLETEXTURE_LOAD_XML,
                                          reinterpret_cast<void *>(&RegionLoad_h<&g_textureLoad>),
                                          reinterpret_cast<void **>(&g_textureLoad)};
const Game::HookAutoRegister _fontStringLoad{Offsets::FUN_SIMPLEFONTSTRING_LOAD_XML,
                                             reinterpret_cast<void *>(&RegionLoad_h<&g_fontStringLoad>),
                                             reinterpret_cast<void **>(&g_fontStringLoad)};
const Game::HookAutoRegister _regionDtor{Offsets::FUN_SIMPLEREGION_DESTRUCTOR,
                                         reinterpret_cast<void *>(&RegionDtor_h),
                                         reinterpret_cast<void **>(&g_regionDtor)};
const Xml::FrameLoad::AutoSubscribe _frameLoad{&OnFrameNode};
const Frame::Lifetime::OnDestroyed _destroyed{&Forget};
const Game::ReloadAutoRegister _reload{&PrepareForReload};
const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _glueAutoreg{&RegisterLuaFunctions};

} // namespace

std::string Text(void *object, bool region) {
    const Location *location = Find(object, region);
    const char *file = location != nullptr && location->file != nullptr && LookupEnabled()
                           ? location->file
                           : kUnknownFile;
    char text[512];
    std::snprintf(text, sizeof text, "%s:%d", file, location != nullptr ? location->line : 0);
    return text;
}

} // namespace Frame::SourceLocation
