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

// C_Item.GetItemQualityColor(quality), as 3.80.2 has it (WowClassicGM-China.exe
// 3.80.2.69496, FUN_140ce6a50): r, g, b and qualityString, the colour as
// "ffRRGGBB" with no "|c" in front. quality is an ItemQuality (0..8); anything
// else is the usage error.
//
// 3.80.2 reads each quality's colour from a GlobalColor tag
// (ITEM_POOR_COLOR .. ITEM_WOW_TOKEN_COLOR). Qualities 0..7 answer this
// client's own colours instead, the ones its item links and tooltips use (its
// heirloom, 7, is the artifact colour where 3.80.2 has the scaling-stat one);
// 8, which it has no colour for, answers ITEM_WOW_TOKEN_COLOR.

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "ui/ColorData.h"

#include <cstdint>
#include <cstdio>

namespace Item::QualityColor {

namespace {

using QualityColor_t = const uint32_t *(__cdecl *)(uint32_t quality);
using QualityColorString_t = const char *(__cdecl *)(uint32_t quality);

constexpr uint8_t kMaxQuality = 8;

int __cdecl Script_GetItemQualityColor(void *L) {
    uint8_t quality = 0;
    Game::Lua::Arg::Enum8(L, 1, "Usage: local r, g, b, qualityString = C_Item.GetItemQualityColor(quality)",
                          kMaxQuality, quality);
    uint32_t argb = 0xFFFFFFFF;
    char hex[16] = {};
    if (quality < Offsets::ITEM_QUALITY_ENGINE_COUNT) {
        argb = *reinterpret_cast<QualityColor_t>(Offsets::FUN_ITEM_QUALITY_COLOR)(quality);
        // "|cffRRGGBB" without its "|c".
        std::snprintf(hex, sizeof hex, "%s",
                      reinterpret_cast<QualityColorString_t>(Offsets::FUN_ITEM_QUALITY_COLOR_STRING)(quality) + 2);
    } else {
        if (const UI::ColorData::Entry *token = UI::ColorData::Find("ITEM_WOW_TOKEN_COLOR"))
            argb = static_cast<uint32_t>(token->argb);
        std::snprintf(hex, sizeof hex, "%08x", argb);
    }
    Game::Lua::PushNumber(L, ((argb >> 16) & 0xFF) / 255.0);
    Game::Lua::PushNumber(L, ((argb >> 8) & 0xFF) / 255.0);
    Game::Lua::PushNumber(L, (argb & 0xFF) / 255.0);
    Game::Lua::PushString(L, hex);
    return 4;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemQualityColor", &Script_GetItemQualityColor);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::QualityColor
