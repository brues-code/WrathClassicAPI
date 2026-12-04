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

// The Interact Key: the INTERACTTARGET and INTERACTMOUSEOVER bindings run the
// modern bodies, so the "Interact With Target" key uses the soft-interact
// object (target/SoftInteract.cpp) and the mouseover key falls back to it.
//
// A binding's body is fixed when FrameXML's Bindings.xml loads it, and
// neither an addon's Bindings.xml (a second definition of a name is ignored)
// nor the file itself (signed) can change it. So CGUIBindings::LoadBinding
// gets the modern body in place of the node's own for these two names, for
// the length of the call.

#include "Game.h"
#include "Offsets.h"
#include "xml/Node.h"

#include <cstring>

namespace Input::InteractBindings {

namespace {

using LoadBinding_t = void(__thiscall *)(void *bindings, const char *file, void *node, void *status);

LoadBinding_t g_original = nullptr;

struct Body {
    const char *name;
    const char *body;
};

const Body kBodies[] = {
    {"INTERACTTARGET", "C_PlayerInteractionManager.InteractUnit(\"anyinteract\");"},
    {"INTERACTMOUSEOVER",
     "if ( not C_PlayerInteractionManager.InteractUnit(\"mouseover\", false, false) ) then "
     "C_PlayerInteractionManager.InteractUnit(\"anyinteract\"); end"},
};

const char *ModernBody(const void *node) {
    const char *name = Xml::Attr(node, "name");
    if (name == nullptr)
        return nullptr;
    for (const Body &b : kBodies)
        if (std::strcmp(name, b.name) == 0)
            return b.body;
    return nullptr;
}

void __fastcall LoadBinding_h(void *bindings, void * /*edx*/, const char *file, void *node, void *status) {
    const char *modern = node != nullptr ? ModernBody(node) : nullptr;
    if (modern == nullptr) {
        g_original(bindings, file, node, status);
        return;
    }
    auto &body = *reinterpret_cast<const char **>(static_cast<uint8_t *>(node) + Offsets::OFF_XML_NODE_BODY);
    const char *own = body;
    body = modern;
    g_original(bindings, file, node, status);
    body = own;
}

const Game::HookAutoRegister _hook{Offsets::FUN_BINDINGS_LOAD_BINDING, reinterpret_cast<void *>(&LoadBinding_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Input::InteractBindings
