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

// `intrinsic="true"`: a top-level frame element that defines a new frame type
// instead of a frame, as 3.80 has it. Ported from ClassicAPI's
// xml/Intrinsics.cpp.
//
//   <Frame name="EventFrame" mixin="EventFrameMixin" intrinsic="true">
//
// `<EventFrame>` in XML and CreateFrame("EventFrame") then build a frame of the
// element's own type with the definition applied before anything else: its
// mixins first, then its content (attributes, layers, <KeyValues>, scripts),
// then its child frames before the frame's own, then the templates and the
// element's own. Its <Scripts> become the frame's intrinsic bindings
// (Frame::ScriptBindings), so the frame keeps them whatever handlers it is
// given. A frame whose template is an intrinsic type's element builds on that
// definition too. A definition may not inherit; the warnings are 3.80's.
//
// The builder (Xml::FrameBuild) hands a definition node here instead of
// building it. It is kept the way the engine keeps a virtual node
// (FrameXML_StoreHashNode 0x00813BE0): detached from its document, which the
// file loop allows (it reads each node's next sibling first), and given back
// to the engine's node free list (XMLNode::Recycle) when the Lua state goes.
// Its name is registered as a frame type with FrameXML_RegisterFactory, the
// table the builder looks every tag up in, and CreateFrame builds a request
// node through the same builder, so both paths reach one factory. That
// factory is handed only the parent; the node being built comes from the
// builder's subscriber, and the factory calls the base type's own.
//
// The engine's frame-type table lasts the process, so a name registers once;
// the definitions are dropped with the Lua state and loaded again. A name the
// engine already has as a type of its own (ScrollingMessageFrame, which 3.80
// defines as an intrinsic) keeps the engine's type, and its definition is
// dropped.
//
// The content loads in Xml::FrameLoad's hook, on the outermost load of the
// frame; the child frames load here, in the first CSimpleFrame::
// LoadXMLInheritance call of the frame (PostLoadXML's, which builds the
// templates' <Frames>, then the node's).

#include "xml/Intrinsics.h"

#include "Game.h"
#include "Offsets.h"
#include "lua/Taint.h"
#include "xml/FrameBuild.h"
#include "xml/Node.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace Xml::Intrinsics {

namespace {

template <typename T> T Read(const void *p, uintptr_t off) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(p) + off);
}

using Factory_t = void *(__cdecl *)(void *parent);
using RegisterFactory_t = int(__cdecl *)(const char *type, Factory_t factory, bool unique);
using HashLookup_t = const void *(__thiscall *)(const void *table, const char *name);
using NodeOp_t = void(__thiscall *)(void *node);
using LoadXML_t = void(__thiscall *)(void *layout, const void *node, void *status);
using Inheritance_t = void(__fastcall *)(void *frame, void *edx, const void *node, void *status);
using StringToBool_t = int(__cdecl *)(const char *);

struct Def {
    const char *name; // the node's own `name` attribute
    void *node;
    Factory_t base;
    const char *taint; // the defining file's
};

std::vector<Def> g_defs;
std::vector<const void *> g_building; // nodes the builder is building, innermost last
std::vector<void *> g_inheriting;     // frames in LoadXMLInheritance, outermost first

// Deeper than any real chain; stops a template that inherits itself.
constexpr int kMaxChainDepth = 32;

const Def *Find(const char *name) {
    if (name == nullptr)
        return nullptr;
    for (const Def &d : g_defs)
        if (_stricmp(d.name, name) == 0)
            return &d;
    return nullptr;
}

const Def *ByNode(const void *node) {
    for (const Def &d : g_defs)
        if (d.node == node)
            return &d;
    return nullptr;
}

// The builder's lookup of a tag in the frame-type table.
Factory_t FactoryFor(const char *type) {
    const void *entry = reinterpret_cast<HashLookup_t>(Offsets::FUN_STORM_HASH_LOOKUP)(
        reinterpret_cast<const void *>(Offsets::VAR_FRAMEXML_FACTORIES), type);
    return entry != nullptr ? Read<Factory_t>(entry, Offsets::OFF_FRAMEXML_FACTORY_FN) : nullptr;
}

// Every intrinsic type's factory: the base type's, for the node being built.
void *__cdecl Factory(void *parent) {
    if (g_building.empty())
        return nullptr;
    const Def *d = Find(Tag(g_building.back()));
    return d != nullptr && d->base != nullptr ? d->base(parent) : nullptr;
}

// The builder's step for a node it is handed: true when the node is an
// intrinsic definition, which is kept instead of built.
bool Define(const void *node, void *status) {
    const char *intrinsic = Attr(node, "intrinsic");
    if (intrinsic == nullptr || reinterpret_cast<StringToBool_t>(Offsets::FUN_STRING_TO_BOOL)(intrinsic) == 0)
        return false;
    const void *parent = Read<const void *>(node, Offsets::OFF_XML_NODE_PARENT);
    if (parent == nullptr || !TagIs(parent, "Ui"))
        return false;
    const char *name = Attr(node, "name");
    if (name == nullptr || *name == '\0') {
        Warn(status, "Unnamed intrinsic node", nullptr);
        return true;
    }
    if (const char *inherits = Attr(node, "inherits"); inherits != nullptr && *inherits != '\0') {
        Warn(status, "Intrinsic node %s cannot inherit from other nodes", name);
        return true;
    }
    if (Template(name) != nullptr) {
        Warn(status, "Intrinsic object named %s already exists as an virtual", name);
        return true;
    }
    if (Find(name) != nullptr)
        return true;
    reinterpret_cast<RegisterFactory_t>(Offsets::FUN_FRAMEXML_REGISTER_FACTORY)(name, &Factory, false);
    if (FactoryFor(name) != &Factory)
        return true; // a frame type of the engine's own
    const Factory_t base = FactoryFor(Tag(node));
    void *kept = const_cast<void *>(node);
    reinterpret_cast<NodeOp_t>(Offsets::FUN_XMLNODE_DETACH)(kept);
    g_defs.push_back({Attr(kept, "name"), kept, base != &Factory ? base : nullptr,
                      Read<const char *>(reinterpret_cast<void *>(Offsets::VAR_LUA_TAINTED), 0)});
    return true;
}

bool BuildBegin(const void *node, void *status, bool /*fromScript*/) {
    if (Define(node, status))
        return false;
    g_building.push_back(node);
    return true;
}

void BuildEnd(const void *node, bool /*fromScript*/) {
    if (!g_building.empty() && g_building.back() == node)
        g_building.pop_back();
}

const FrameBuild::AutoSubscribe _build{&BuildBegin, &BuildEnd};

void Walk(const void *node, void *status, int depth, const Def **found) {
    if (depth > kMaxChainDepth)
        return;
    if (const Def *d = Find(Tag(node))) {
        if (*found == nullptr)
            *found = d;
        else if (d != *found)
            Warn(status, "Multiply inherited intrinsic node: %s", d->name);
    }
    ForEachName(Attr(node, "inherits"), [&](const char *name) {
        if (const void *t = Template(name))
            Walk(t, status, depth + 1, found);
    });
}

const Def *DefFor(const void *node, void *status) {
    if (g_defs.empty() || node == nullptr || ByNode(node) != nullptr)
        return nullptr;
    const Def *found = nullptr;
    Walk(node, status, 0, &found);
    return found;
}

// CSimpleFrame::LoadXMLInheritance: the definition's child frames before the
// frame's own, on the frame's first call.
Inheritance_t g_origInheritance = nullptr;

void __fastcall LoadXMLInheritance_h(void *frame, void *edx, const void *node, void *status) {
    const bool outer = std::find(g_inheriting.begin(), g_inheriting.end(), frame) == g_inheriting.end();
    g_inheriting.push_back(frame);
    if (outer) {
        if (const Def *d = DefFor(node, nullptr)) {
            const char *saved = Game::Lua::Taint::EnterAs(d->taint);
            g_origInheritance(frame, edx, d->node, status);
            Game::Lua::Taint::Leave(saved);
        }
    }
    g_origInheritance(frame, edx, node, status);
    g_inheriting.pop_back();
}

const Game::HookAutoRegister _inheritanceHook{Offsets::FUN_SIMPLEFRAME_LOAD_XML_INHERITANCE,
                                              reinterpret_cast<void *>(&LoadXMLInheritance_h),
                                              reinterpret_cast<void **>(&g_origInheritance)};

// The definitions hold nodes of the documents the Lua state loaded.
void PrepareForReload() {
    for (const Def &d : g_defs)
        reinterpret_cast<NodeOp_t>(Offsets::FUN_XMLNODE_RECYCLE)(d.node);
    g_defs.clear();
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

} // namespace

const void *ForChain(const void *node, void *status) {
    const Def *d = DefFor(node, status);
    return d != nullptr ? d->node : nullptr;
}

void Load(void *layout, const void *def, void *status) {
    const Def *d = ByNode(def);
    const char *saved = Game::Lua::Taint::EnterAs(d != nullptr ? d->taint : nullptr);
    const auto load = Read<LoadXML_t>(Read<const void *>(layout, 0), Offsets::VTBL_LAYOUT_LOAD_XML);
    load(layout, def, status);
    Game::Lua::Taint::Leave(saved);
}

} // namespace Xml::Intrinsics
