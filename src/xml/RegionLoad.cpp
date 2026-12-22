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

// One hook each on CSimpleTexture::LoadXML and CSimpleFontString::LoadXML
// (see Offsets.h), fanned out to the Xml::RegionLoad subscribers once the
// engine has loaded the node. Each loader loads its `inherits` template
// through the same virtual inside its own call, so the template's node
// reaches the subscribers first.

#include "xml/RegionLoad.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

namespace Xml::RegionLoad {

namespace {

AutoSubscribe *g_subs = nullptr;

using Load_t = void(__fastcall *)(void *layout, void *edx, const void *node, void *status);
Load_t g_textureLoad = nullptr;
Load_t g_fontStringLoad = nullptr;

template <Load_t *Original> void __fastcall Load_h(void *layout, void *edx, const void *node, void *status) {
    (*Original)(layout, edx, node, status);
    if (layout == nullptr || node == nullptr)
        return;
    void *region = static_cast<uint8_t *>(layout) - Offsets::OFF_REGION_LAYOUT;
    for (const AutoSubscribe *s = g_subs; s != nullptr; s = s->next)
        s->cb(region, node, status);
}

const Game::HookAutoRegister _textureLoad{Offsets::FUN_SIMPLETEXTURE_LOAD_XML,
                                          reinterpret_cast<void *>(&Load_h<&g_textureLoad>),
                                          reinterpret_cast<void **>(&g_textureLoad)};
const Game::HookAutoRegister _fontStringLoad{Offsets::FUN_SIMPLEFONTSTRING_LOAD_XML,
                                             reinterpret_cast<void *>(&Load_h<&g_fontStringLoad>),
                                             reinterpret_cast<void **>(&g_fontStringLoad)};

} // namespace

AutoSubscribe::AutoSubscribe(Callback cb) : cb(cb), next(g_subs) { g_subs = this; }

} // namespace Xml::RegionLoad
