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

// `C_UIColor.GetColors()` — modern Blizzard exposes the contents of
// `GlobalColor.dbc` to Lua through this engine function so that
// `Blizzard_SharedXMLBase/Color.lua` can wrap each row with
// `CreateColor(r,g,b,a)` and assign the result to globals like
// `ACHIEVEMENT_COLOR`. WotLK 3.3.5a has `GlobalColor.dbc` but no
// `C_UIColor` namespace (that came in 8.0). We embed a Blizzard-
// provided snapshot (BC Classic 2.5.5 build 67323) and register the
// function ourselves.
//
// Each returned row is `{ baseTag = "FOO_COLOR", color = ColorMixin }`, as
// 3.80 builds it (0x140E122B0): `color` carries r, g, b, a (each byte / 255 in
// float, lua/MixinTable) and ColorMixin's methods, once ColorMixin exists (the
// addon's Color.lua defines it before it calls this).

#include "ColorData.h"
#include "Game.h"
#include "lua/MixinTable.h"

#include <cstdint>

namespace UI::Color {

namespace {

int __cdecl Script_GetColors(void *L) {
    Game::Lua::SetTop(L, 0);
    Game::Lua::NewTable(L); // outer array at stack index 1

    for (int i = 0; i < ColorData::kColorCount; ++i) {
        const auto &entry = ColorData::kColors[i];

        // Build the inner row table on top of the outer.
        Game::Lua::NewTable(L); // stack: [outer, inner]

        Game::Lua::SetFieldString(L, "baseTag", entry.baseTag);

        Game::Lua::MixinTable::PushColor(L, static_cast<uint32_t>(entry.argb)); // stack: [outer, inner, color]
        Game::Lua::SetField(L, -2, "color"); // inner.color = color; pops color.

        // outer[i+1] = inner. lua_rawseti would be ideal but we don't
        // bind it; push the integer key + use RawSet, which pops both.
        Game::Lua::PushNumber(L, static_cast<double>(i + 1)); // stack: [outer, inner, key]
        Game::Lua::Insert(L, -2);                              // stack: [outer, key, inner]
        Game::Lua::RawSet(L, -3);                              // outer[key] = inner; pops key+inner.
    }

    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_UIColor", "GetColors", &Script_GetColors);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace UI::Color
