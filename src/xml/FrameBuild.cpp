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

// The one detour on the XML frame builder (FUN_XML_FRAME_BUILD), fanned out to
// the Xml::FrameBuild subscribers. A build Script_CreateFrame asks for returns
// to RET_CREATE_FRAME_BUILD, so the detour reads its own return address.

#include "xml/FrameBuild.h"

#include "Game.h"
#include "Offsets.h"

#include <intrin.h>

#pragma intrinsic(_ReturnAddress)

namespace Xml::FrameBuild {

namespace {

AutoSubscribe *g_subs = nullptr;

using Build_t = void *(__cdecl *)(const void *node, void *parent, void *status);
Build_t g_orig = nullptr;

void EndFrom(const AutoSubscribe *s, const void *node, bool fromScript) {
    if (s == nullptr)
        return;
    EndFrom(s->next, node, fromScript);
    s->end(node, fromScript);
}

void *__cdecl Build_h(const void *node, void *parent, void *status) {
    const bool fromScript = _ReturnAddress() == reinterpret_cast<void *>(Offsets::RET_CREATE_FRAME_BUILD);
    bool build = true;
    for (const AutoSubscribe *s = g_subs; s != nullptr; s = s->next)
        if (!s->begin(node, status, fromScript))
            build = false;
    void *frame = build ? g_orig(node, parent, status) : nullptr;
    EndFrom(g_subs, node, fromScript); // the reverse of the Begin order
    return frame;
}

const Game::HookAutoRegister _hook{Offsets::FUN_XML_FRAME_BUILD, reinterpret_cast<void *>(&Build_h),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

AutoSubscribe::AutoSubscribe(Begin begin, End end) : begin(begin), end(end), next(g_subs) { g_subs = this; }

} // namespace Xml::FrameBuild
