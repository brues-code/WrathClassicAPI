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

// The modern key bindings, in FrameXML's Bindings.xml:
//   - INTERACTTARGET and INTERACTMOUSEOVER run the modern bodies, so the
//     "Interact With Target" key uses the soft-interact object
//     (target/SoftInteract.cpp) and the mouseover key falls back to it;
//   - TARGETNEARESTENEMY runs on key up as well, as the 3.80.2 client's
//     does: down tabs and, with TargetNearestUseNew on, starts the
//     hold-to-target (TargetPriorityHighlightStart(true)); up ends it. With
//     TargetNearestUseNew off it tabs as before;
//   - TARGETSCANENEMY ("Target Scan Enemy (Hold)") is added after
//     TARGETPREVIOUSENEMY: held, the enemy under the camera's line is the
//     target (target/Tab.cpp).
//
// A binding is fixed when FrameXML's Bindings.xml loads it, and neither an
// addon's Bindings.xml (a second definition of a name is ignored) nor the
// file itself (signed) can change it. So CGUIBindings::LoadBinding gets the
// modern body in place of the node's own for these names, for the length of
// the call. It reads every attribute through the node's attribute getter, so
// a co-hook on the getter answers runOnUp="true" for the node being loaded,
// and answers for TARGETSCANENEMY's node, which is only a body: the binding
// is loaded right after TARGETPREVIOUSENEMY from it, so it sits there in the
// key binding list.

#include "Game.h"
#include "Offsets.h"
#include "xml/Node.h"

#include <cstdint>
#include <cstring>

namespace Input::Bindings {

namespace {

using LoadBinding_t = void(__thiscall *)(void *bindings, const char *file, void *node, void *status);
using GetAttribute_t = const char *(__thiscall *)(const void *node, const char *name);

LoadBinding_t g_loadOriginal = nullptr;
GetAttribute_t g_attributeOriginal = nullptr;

struct Body {
    const char *name;
    const char *body;
    bool runOnUp;
};

const Body kBodies[] = {
    {"INTERACTTARGET", "C_PlayerInteractionManager.InteractUnit(\"anyinteract\");", false},
    {"INTERACTMOUSEOVER",
     "if ( not C_PlayerInteractionManager.InteractUnit(\"mouseover\", false, false) ) then "
     "C_PlayerInteractionManager.InteractUnit(\"anyinteract\"); end",
     false},
    {"TARGETNEARESTENEMY",
     "if ( keystate == \"down\" ) then TargetNearestEnemy(); "
     "if ( GetCVarBool(\"TargetNearestUseNew\") ) then TargetPriorityHighlightStart(true); end "
     "else TargetPriorityHighlightEnd(); end",
     true},
};

constexpr const char *kScanName = "TARGETSCANENEMY";
constexpr const char *kScanAfter = "TARGETPREVIOUSENEMY";
constexpr const char *kScanBody =
    "if ( keystate == \"down\" ) then TargetPriorityHighlightStart(false); else TargetPriorityHighlightEnd(); end";

// TARGETSCANENEMY's node: the body where the engine reads it; the getter
// answers its attributes.
alignas(4) uint8_t g_scanNode[0x40] = {};

const void *g_runOnUpNode = nullptr; // the node LoadBinding is reading, with runOnUp

const Body *ModernBody(const void *node) {
    const char *name = Xml::Attr(node, "name");
    if (name == nullptr)
        return nullptr;
    for (const Body &b : kBodies)
        if (std::strcmp(name, b.name) == 0)
            return &b;
    return nullptr;
}

const char *&BodyOf(void *node) {
    return *reinterpret_cast<const char **>(static_cast<uint8_t *>(node) + Offsets::OFF_XML_NODE_BODY);
}

const char *__fastcall GetAttribute_h(const void *node, void * /*edx*/, const char *name) {
    if (node == g_scanNode)
        return std::strcmp(name, "name") == 0 ? kScanName : std::strcmp(name, "runOnUp") == 0 ? "true" : nullptr;
    if (node != nullptr && node == g_runOnUpNode && std::strcmp(name, "runOnUp") == 0)
        return "true";
    return g_attributeOriginal(node, name);
}

const Game::HookAutoRegister _attributeHook{Offsets::FUN_XML_NODE_GET_ATTRIBUTE,
                                            reinterpret_cast<void *>(&GetAttribute_h),
                                            reinterpret_cast<void **>(&g_attributeOriginal)};

void __fastcall LoadBinding_h(void *bindings, void * /*edx*/, const char *file, void *node, void *status) {
    const Body *modern = node != nullptr ? ModernBody(node) : nullptr;
    if (modern == nullptr) {
        g_loadOriginal(bindings, file, node, status);
    } else {
        const char *own = BodyOf(node);
        BodyOf(node) = modern->body;
        g_runOnUpNode = modern->runOnUp ? node : nullptr;
        g_loadOriginal(bindings, file, node, status);
        g_runOnUpNode = nullptr;
        BodyOf(node) = own;
    }
    const char *name = node != nullptr ? Xml::Attr(node, "name") : nullptr;
    if (name != nullptr && std::strcmp(name, kScanAfter) == 0) {
        BodyOf(g_scanNode) = kScanBody;
        g_loadOriginal(bindings, file, g_scanNode, status);
    }
}

const Game::HookAutoRegister _loadHook{Offsets::FUN_BINDINGS_LOAD_BINDING, reinterpret_cast<void *>(&LoadBinding_h),
                                       reinterpret_cast<void **>(&g_loadOriginal)};

} // namespace

} // namespace Input::Bindings
