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

// `C_ColorUtil` — the color-space + text-color-code helpers. Every one is pure
// math / string formatting (no engine state), so this is a plain implementation
// rather than a hook.
//
// Conventions (as the modern ColorMixin in Color.lua expects them):
//   - HSV/HSL hue is in DEGREES, [0, 360); saturation / value / lightness are
//     [0, 1]. RGB->HSV gives hue = -1 for a gray (black is -1, 0, 0).
//   - GenerateTextColorCode(color) returns the BARE 8-hex string "ffRRGGBB"
//     (e.g. red -> "ffff0000"): alpha is always ff.
//   - WrapTextInColorCode(text, code) returns "|c" .. code .. text .. "|r".
//   - WrapTextInColor(text, color) = WrapTextInColorCode(text,
//     GenerateTextColorCode(color)) -> "|cffff0000Hi|r".
//
// As 3.80 reads them (0x140B0EF20 colorRGB, 0x140BC9570 RGB, 0x140BC91B0
// HSV): a color is a table with numeric r, g and b (any alpha is ignored);
// the unpacked forms are three numbers. Every component is clamped, hue to
// [0, 360] and the rest to [0, 1], so a hue of -1 reads as 0. A missing or
// non-numeric one raises the usage error.

#include "Game.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace Color::Util {

namespace {

double Clamp01(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

int ToByte(double v) {
    const double c = Clamp01(v);
    return static_cast<int>(c * 255.0 + 0.5); // round to nearest
}

double Max3(double a, double b, double c) {
    double m = a > b ? a : b;
    return m > c ? m : c;
}
double Min3(double a, double b, double c) {
    double m = a < b ? a : b;
    return m < c ? m : c;
}
double MinLuma(double l) { return l < 1.0 - l ? l : 1.0 - l; }

// --- Pure conversions --------------------------------------------------

void RgbToHsv(double r, double g, double b, double &h, double &s, double &v) {
    const double mx = Max3(r, g, b), mn = Min3(r, g, b), d = mx - mn;
    v = mx;
    s = (mx <= 0.0) ? 0.0 : d / mx;
    if (d <= 0.0) { // achromatic
        h = -1.0;
        return;
    }
    if (mx == r)
        h = 60.0 * std::fmod((g - b) / d, 6.0);
    else if (mx == g)
        h = 60.0 * ((b - r) / d + 2.0);
    else
        h = 60.0 * ((r - g) / d + 4.0);
    if (h < 0.0)
        h += 360.0;
}

void HsvToRgb(double h, double s, double v, double &r, double &g, double &b) {
    if (s <= 0.0) { // achromatic
        r = g = b = v;
        return;
    }
    h = std::fmod(h, 360.0); // 360 is 0
    const double hh = h / 60.0;
    const int i = static_cast<int>(std::floor(hh));
    const double f = hh - i;
    const double p = v * (1.0 - s);
    const double q = v * (1.0 - s * f);
    const double t = v * (1.0 - s * (1.0 - f));
    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
}

void HsvToHsl(double h, double sv, double v, double &ho, double &sl, double &l) {
    ho = h; // hue passes through unchanged
    l = v * (1.0 - sv / 2.0);
    sl = (l <= 0.0 || l >= 1.0) ? 0.0 : (v - l) / MinLuma(l);
}

void HslToHsv(double h, double sl, double l, double &ho, double &sv, double &v) {
    ho = h;
    v = l + sl * MinLuma(l);
    sv = (v <= 0.0) ? 0.0 : 2.0 * (1.0 - l / v);
}

void HslToRgb(double h, double s, double l, double &r, double &g, double &b) {
    if (s <= 0.0) { // achromatic
        r = g = b = l;
        return;
    }
    h = std::fmod(h, 360.0); // 360 is 0
    const double c = (1.0 - std::fabs(2.0 * l - 1.0)) * s;
    const double hh = h / 60.0;
    const double x = c * (1.0 - std::fabs(std::fmod(hh, 2.0) - 1.0));
    const double m = l - c / 2.0;
    double r1, g1, b1;
    switch (static_cast<int>(std::floor(hh)) % 6) {
    case 0: r1 = c; g1 = x; b1 = 0.0; break;
    case 1: r1 = x; g1 = c; b1 = 0.0; break;
    case 2: r1 = 0.0; g1 = c; b1 = x; break;
    case 3: r1 = 0.0; g1 = x; b1 = c; break;
    case 4: r1 = x; g1 = 0.0; b1 = c; break;
    default: r1 = c; g1 = 0.0; b1 = x; break;
    }
    r = r1 + m;
    g = g1 + m;
    b = b1 + m;
}

// --- Lua glue ----------------------------------------------------------

double Clamp(double v, double hi) { return v < 0.0 ? 0.0 : (v > hi ? hi : v); }

// Three unpacked components at args 1..3, the first clamped to [0, `firstMax`]
// and the others to [0, 1]; raises `usage` unless all three are numbers.
void Args3(void *L, const char *usage, double firstMax, double &x, double &y, double &z) {
    for (int i = 1; i <= 3; ++i) {
        if (!Game::Lua::IsNumber(L, i))
            Game::Lua::ArgError(L, i, usage);
    }
    x = Clamp(Game::Lua::ToNumber(L, 1), firstMax);
    y = Clamp(Game::Lua::ToNumber(L, 2), 1.0);
    z = Clamp(Game::Lua::ToNumber(L, 3), 1.0);
}

int Push3(void *L, double x, double y, double z) {
    Game::Lua::PushNumber(L, x);
    Game::Lua::PushNumber(L, y);
    Game::Lua::PushNumber(L, z);
    return 3;
}

// "ffRRGGBB" for the color table at `idx`; raises `usage` unless it is a
// table with numeric r, g and b.
std::string HexFromColor(void *L, int idx, const char *usage) {
    if (Game::Lua::Type(L, idx) != Game::Lua::TYPE_TABLE)
        Game::Lua::ArgError(L, idx, usage);
    int rgb[3];
    const char *keys[3] = {"r", "g", "b"};
    for (int i = 0; i < 3; ++i) {
        Game::Lua::GetField(L, idx, keys[i]);
        if (!Game::Lua::IsNumber(L, -1))
            Game::Lua::ArgError(L, idx, usage);
        rgb[i] = ToByte(Game::Lua::ToNumber(L, -1));
        Game::Lua::SetTop(L, -2);
    }
    char buf[9];
    std::snprintf(buf, sizeof(buf), "ff%02x%02x%02x", rgb[0], rgb[1], rgb[2]);
    return std::string(buf, 8);
}

int __cdecl Script_ConvertRGBToHSV(void *L) {
    double r, g, b, h, s, v;
    Args3(L, "Usage: local h, s, v = C_ColorUtil.ConvertRGBToHSV(rgb)", 1.0, r, g, b);
    RgbToHsv(r, g, b, h, s, v);
    return Push3(L, h, s, v);
}

int __cdecl Script_ConvertHSVToRGB(void *L) {
    double h, s, v, r, g, b;
    Args3(L, "Usage: local r, g, b = C_ColorUtil.ConvertHSVToRGB(hsv)", 360.0, h, s, v);
    HsvToRgb(h, s, v, r, g, b);
    return Push3(L, r, g, b);
}

int __cdecl Script_ConvertHSVToHSL(void *L) {
    double h, s, v, ho, sl, l;
    Args3(L, "Usage: local h, s, l = C_ColorUtil.ConvertHSVToHSL(hsv)", 360.0, h, s, v);
    HsvToHsl(h, s, v, ho, sl, l);
    return Push3(L, ho, sl, l);
}

int __cdecl Script_ConvertHSLToHSV(void *L) {
    double h, s, l, ho, sv, v;
    Args3(L, "Usage: local h, s, v = C_ColorUtil.ConvertHSLToHSV(hsl)", 360.0, h, s, l);
    HslToHsv(h, s, l, ho, sv, v);
    return Push3(L, ho, sv, v);
}

// A WrathClassicAPI addition, read like the others.
int __cdecl Script_ConvertHSLToRGB(void *L) {
    double h, s, l, r, g, b;
    Args3(L, "Usage: local r, g, b = C_ColorUtil.ConvertHSLToRGB(hsl)", 360.0, h, s, l);
    HslToRgb(h, s, l, r, g, b);
    return Push3(L, r, g, b);
}

int __cdecl Script_GenerateTextColorCode(void *L) {
    const std::string hex =
        HexFromColor(L, 1, "Usage: local textColorCode = C_ColorUtil.GenerateTextColorCode(color)");
    Game::Lua::PushString(L, hex.c_str());
    return 1;
}

int __cdecl Script_WrapTextInColor(void *L) {
    const char *usage = "Usage: local coloredText = C_ColorUtil.WrapTextInColor(text, color)";
    if (!Game::Lua::IsString(L, 1))
        return Game::Lua::ArgError(L, 1, usage);
    const std::string out = "|c" + HexFromColor(L, 2, usage) + Game::Lua::ToString(L, 1) + "|r";
    Game::Lua::PushString(L, out.c_str());
    return 1;
}

int __cdecl Script_WrapTextInColorCode(void *L) {
    const char *usage =
        "Usage: local coloredText = C_ColorUtil.WrapTextInColorCode(text, textColorCode)";
    for (int i = 1; i <= 2; ++i) {
        if (!Game::Lua::IsString(L, i))
            return Game::Lua::ArgError(L, i, usage);
    }
    const std::string out = std::string("|c") + Game::Lua::ToString(L, 2) +
                            Game::Lua::ToString(L, 1) + "|r";
    Game::Lua::PushString(L, out.c_str());
    return 1;
}

void RegisterFns() {
    Game::Lua::RegisterTableFunction("C_ColorUtil", "ConvertRGBToHSV",
                                     &Script_ConvertRGBToHSV);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "ConvertHSVToRGB",
                                     &Script_ConvertHSVToRGB);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "ConvertHSVToHSL",
                                     &Script_ConvertHSVToHSL);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "ConvertHSLToHSV",
                                     &Script_ConvertHSLToHSV);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "ConvertHSLToRGB",
                                     &Script_ConvertHSLToRGB);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "GenerateTextColorCode",
                                     &Script_GenerateTextColorCode);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "WrapTextInColor",
                                     &Script_WrapTextInColor);
    Game::Lua::RegisterTableFunction("C_ColorUtil", "WrapTextInColorCode",
                                     &Script_WrapTextInColorCode);
}

// Pure helpers — useful on both the in-game and glue states.
const Game::ModuleAutoRegister _autoreg{&RegisterFns};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterFns};

} // namespace

} // namespace Color::Util
