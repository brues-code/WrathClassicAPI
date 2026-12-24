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

// A colour element that names a global colour, `<Color color="NORMAL_FONT_COLOR"/>`,
// with `a` to override its alpha (`<Color color="BLACK_FONT_COLOR" a="0.5"/>`).
// Ported from ClassicAPI's xml/Color.cpp, with 3.80's rules.
//
// Every colour element the loaders read (texture, font string and shadow
// colours, backdrop colours, button font colours, model fog) goes through the
// engine's reader FUN_XML_LOAD_COLOR, which reads `r`, `g`, `b` (default 0)
// and `a` (default 1) into a CImVector (0xAARRGGBB). The hook lets it run;
// then, when the node has `color`, it replaces the result as 3.80's reader
// (0x1405D2E70) builds it: `r`, `g` and `b` are not read, the name is looked
// up case-sensitively in the global colour table (UI::ColorData, the table
// C_UIColor.GetColors returns), a name it lacks is opaque black, and an `a`
// the engine read replaces the alpha.

#include "Game.h"
#include "Offsets.h"
#include "ui/ColorData.h"
#include "xml/Node.h"

#include <cstdint>

namespace Xml::Color {

namespace {

using LoadColor_t = int(__cdecl *)(const void *node, uint32_t *argb, void *status);

LoadColor_t g_orig = nullptr;

constexpr uint32_t kOpaqueBlack = 0xFF000000u;

int __cdecl LoadColor_h(const void *node, uint32_t *argb, void *status) {
    const int result = g_orig(node, argb, status);
    const char *name = node != nullptr ? Attr(node, "color") : nullptr;
    if (name == nullptr)
        return result;
    const UI::ColorData::Entry *entry = UI::ColorData::Find(name);
    uint32_t color = entry != nullptr ? static_cast<uint32_t>(entry->argb) : kOpaqueBlack;
    if (const char *alpha = Attr(node, "a"); alpha != nullptr && *alpha != '\0')
        color = (color & 0x00FFFFFFu) | (*argb & 0xFF000000u);
    *argb = color;
    return result;
}

const Game::HookAutoRegister _hook{Offsets::FUN_XML_LOAD_COLOR, reinterpret_cast<void *>(&LoadColor_h),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

} // namespace Xml::Color
