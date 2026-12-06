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

// FontString metrics as 3.80 has them: `GetUnboundedStringWidth`,
// `GetLineHeight`, `GetNumLines`, `IsTruncated`, `SetMaxLines` and
// `GetMaxLines`. Ported from ClassicAPI's fontstring/Metrics.cpp; each is the
// 3.80 method over 3.3.5's own CSimpleFontString internals (Offsets.h):
//
//   GetUnboundedStringWidth  the whole text measured on one line
//                            (TextBlockGetTextExtent, as GetStringWidth
//                            measures), 0 without text or font.
//   GetLineHeight            GetFontHeight(true), 0 without a font; the line
//                            spacing is not in it.
//   GetNumLines              the lines the whole text wraps to at the width it
//                            is drawn at (WrapText, at most 1024), whatever
//                            SetMaxLines allows; 0 without text or font. With
//                            no width yet, only line breaks count.
//   GetWrappedWidth          the widest of those lines, each measured as
//                            GetUnboundedStringWidth measures, less the
//                            trailing space or line break the wrap took.
//   IsTruncated              GetDisplayText at the size the text is drawn at
//                            is not the text itself.
//   SetTextToFit([text])     SetText as Script SetText runs it, then the
//                            explicit width cleared (the layout's SetWidth, 0),
//                            so the width is the text's own.
//   SetMaxLines / GetMaxLines  m_maxLines, which GetDisplayText already
//                            honours (the XML `maxLines`); a change is laid
//                            out as a text change is (ClearString).
//
// "The size the text is drawn at" is CSimpleFontString::UpdateString's: the
// explicit size (else the cached measure), or the resolved rect's size when
// they differ. 3.80's IsTruncated resolves a dirty layout first; so do these.
// Sizes go to Lua as GetStringWidth pushes them.

#include "Game.h"
#include "Offsets.h"
#include "fontstring/Methods.h"
#include "ui/FrameObject.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

namespace FontString::Metrics {

namespace {

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

template <typename T> T Global(uintptr_t address) { return *reinterpret_cast<const T *>(address); }

void *Layout(void *fs) { return static_cast<uint8_t *>(fs) + Offsets::OFF_REGION_LAYOUT; }
float Scale(const void *fs) { return At<float>(fs, Offsets::OFF_FRAME_LAYOUT_SCALE); }
const char *Text(const void *fs) {
    const char *text = At<const char *>(fs, Offsets::OFF_FONTSTRING_TEXT);
    return text != nullptr && *text != '\0' ? text : nullptr;
}
bool HasFont(const void *fs) { return At<void *>(fs, Offsets::OFF_FONTSTRING_FONT) != nullptr; }

float FontHeight(void *fs) {
    using GetFontHeight_t = float(__fastcall *)(void *fs, void *edx, bool recalculate);
    return reinterpret_cast<GetFontHeight_t>(Offsets::FUN_FONTSTRING_GET_FONT_HEIGHT)(fs, nullptr, true);
}

// Layout units to the UI units Lua sees, as Script GetStringWidth converts.
double ToUi(float units) {
    return Global<float>(Offsets::VAR_ASPECT_COMPENSATION) * 1024.0f * units /
           Global<float>(Offsets::VAR_DDC_WIDTH_SCALE);
}

// The width and height (scaled) the text is drawn at, after laying out a
// dirty layout.
void DrawSize(void *fs, float &width, float &height) {
    using IsDirty_t = uint32_t(__fastcall *)(void *layout);
    using Resolve_t = void(__fastcall *)(void *layout, void *edx, int now);
    using Explicit_t = float(__fastcall *)(void *layout);
    void *layout = Layout(fs);
    if (reinterpret_cast<IsDirty_t>(Offsets::FUN_LAYOUT_IS_DIRTY)(layout) != 0)
        reinterpret_cast<Resolve_t>(Offsets::FUN_LAYOUT_RESOLVE)(layout, nullptr, 1);
    const float scale = Scale(fs);
    const float w = reinterpret_cast<Explicit_t>(Offsets::FUN_LAYOUT_GET_EXPLICIT_WIDTH)(layout);
    const float h = reinterpret_cast<Explicit_t>(Offsets::FUN_LAYOUT_GET_EXPLICIT_HEIGHT)(layout);
    width = w != 0.0f ? w * scale : At<float>(fs, Offsets::OFF_FONTSTRING_CACHED_WIDTH);
    height = h != 0.0f ? h * scale : At<float>(fs, Offsets::OFF_FONTSTRING_CACHED_HEIGHT);
    if ((At<uint32_t>(fs, Offsets::OFF_FRAME_LAYOUT_FLAGS) & Offsets::LAYOUT_RECT_VALID) == 0)
        return;
    // CRect {minY, minX, maxY, maxX}
    const float *rect = &At<float>(fs, Offsets::OFF_FRAME_RECT);
    constexpr float kEpsilon = 0.00001f;
    if (std::fabs(width - (rect[3] - rect[1])) > kEpsilon)
        width = rect[3] - rect[1];
    if (std::fabs(height - (rect[2] - rect[0])) > kEpsilon)
        height = rect[2] - rect[0];
}

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE));
}

// The width of `numBytes` of `text` on one line, in layout units.
float Extent(void *fs, const char *text, uint32_t numBytes) {
    using GetTextExtent_t = void(__cdecl *)(void *font, const char *text, uint32_t numBytes, float fontHeight,
                                            float *extent, float shadowWidth, float scale, float unused,
                                            uint32_t flags);
    const float scale = Scale(fs);
    float extent = 0.0f;
    reinterpret_cast<GetTextExtent_t>(Offsets::FUN_TEXTBLOCK_GET_TEXT_EXTENT)(
        At<void *>(fs, Offsets::OFF_FONTSTRING_FONT), text, numBytes, FontHeight(fs) * scale, &extent,
        At<float>(fs, Offsets::OFF_FONTSTRING_SHADOW_OFFSET_X) * scale, scale, 0.0f,
        At<uint32_t>(fs, Offsets::OFF_FONTSTRING_STYLE_FLAGS));
    return extent / scale;
}

constexpr uint32_t kMaxLines = 1024;
uint32_t g_lineStarts[kMaxLines];

// The lines the whole text wraps to at the width it is drawn at; their starts
// in g_lineStarts. The text must be set and the font loaded.
uint32_t Wrap(void *fs, const char *text) {
    // Not laid out and never measured: nothing to wrap at but line breaks.
    constexpr float kNoWrap = 1.0e6f;
    float width = 0.0f;
    float height = 0.0f;
    DrawSize(fs, width, height);
    if (width <= 0.0f)
        width = kNoWrap;
    using WrapText_t = uint32_t(__fastcall *)(void *fs, void *edx, const char *text, float width, uint32_t *lineStarts,
                                              uint32_t maxLines);
    const uint32_t lines = reinterpret_cast<WrapText_t>(Offsets::FUN_FONTSTRING_WRAP_TEXT)(
        fs, nullptr, text, width / Scale(fs), g_lineStarts, kMaxLines);
    return lines < kMaxLines ? lines : kMaxLines;
}

int __cdecl Script_GetUnboundedStringWidth(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    const char *text = Text(fs);
    const float width =
        text != nullptr && HasFont(fs) ? Extent(fs, text, static_cast<uint32_t>(std::strlen(text))) : 0.0f;
    Game::Lua::PushNumber(L, ToUi(width));
    return 1;
}

int __cdecl Script_GetWrappedWidth(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    float widest = 0.0f;
    const char *text = Text(fs);
    if (text != nullptr && HasFont(fs)) {
        const uint32_t lines = Wrap(fs, text);
        const auto length = static_cast<uint32_t>(std::strlen(text));
        for (uint32_t i = 0; i < lines; ++i) {
            const uint32_t start = g_lineStarts[i];
            uint32_t end = i + 1 < lines ? g_lineStarts[i + 1] : length;
            if (start >= end || end > length)
                continue;
            // A line runs to the next one's start, through the space or line
            // break the wrap took; that is not drawn.
            while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\n' ||
                                   text[end - 1] == '\r'))
                --end;
            if (end > start)
                widest = std::fmax(widest, Extent(fs, text + start, end - start));
        }
    }
    Game::Lua::PushNumber(L, ToUi(widest));
    return 1;
}

// SetText's own steps, then the width becomes the text's.
int __cdecl Script_SetTextToFit(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    const int type = Game::Lua::Type(L, 2);
    if (type > Game::Lua::TYPE_NIL && Game::Lua::IsString(L, 2) == 0) {
        Game::Lua::Error(L, "Usage: self:SetTextToFit([text])");
        return 0;
    }
    if (!HasFont(fs)) {
        Game::Lua::Error(L, "Font not set");
        return 0;
    }
    const char *text = type > Game::Lua::TYPE_NIL ? Game::Lua::ToLString(L, 2, nullptr) : "";
    using SetText_t = void(__fastcall *)(void *fs, void *edx, const char *text, int process);
    reinterpret_cast<SetText_t>(Offsets::FUN_FONTSTRING_SET_TEXT)(fs, nullptr, text, 1);
    using SetWidth_t = void(__fastcall *)(void *layout, void *edx, float width);
    void *layout = Layout(fs);
    At<SetWidth_t>(At<const void *>(layout, 0), Offsets::VTBL_LAYOUT_SET_WIDTH)(layout, nullptr, 0.0f);
    return 0;
}

int __cdecl Script_GetLineHeight(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    Game::Lua::PushNumber(L, HasFont(fs) ? ToUi(FontHeight(fs)) : 0.0);
    return 1;
}

int __cdecl Script_GetNumLines(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    const char *text = Text(fs);
    const uint32_t lines = text != nullptr && HasFont(fs) ? Wrap(fs, text) : 0;
    Game::Lua::PushNumber(L, static_cast<double>(lines));
    return 1;
}

int __cdecl Script_IsTruncated(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    bool truncated = false;
    const char *text = Text(fs);
    if (text != nullptr && HasFont(fs)) {
        float width = 0.0f;
        float height = 0.0f;
        DrawSize(fs, width, height);
        using GetDisplayText_t = const char *(__fastcall *)(void *fs, void *edx, float width, float height);
        const char *shown =
            reinterpret_cast<GetDisplayText_t>(Offsets::FUN_FONTSTRING_GET_DISPLAY_TEXT)(fs, nullptr, width, height);
        truncated = shown != nullptr && shown != text;
    }
    Game::Lua::PushBool(L, truncated);
    return 1;
}

// The argument is required; 0 removes the cap.
int __cdecl Script_SetMaxLines(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    if (Game::Lua::IsNumber(L, 2) == 0) {
        Game::Lua::Error(L, "Usage: self:SetMaxLines(maxLines)");
        return 0;
    }
    const auto lines = static_cast<uint32_t>(static_cast<int32_t>(Game::Lua::ToNumber(L, 2))) &
                       Offsets::FONTSTRING_MAX_LINES_MASK;
    uint32_t &field = At<uint32_t>(fs, Offsets::OFF_FONTSTRING_MAX_LINES);
    if ((field & Offsets::FONTSTRING_MAX_LINES_MASK) == lines)
        return 0;
    field = (field & ~static_cast<uint32_t>(Offsets::FONTSTRING_MAX_LINES_MASK)) | lines;
    using ClearString_t = void(__fastcall *)(void *fs);
    reinterpret_cast<ClearString_t>(Offsets::FUN_FONTSTRING_CLEAR_STRING)(fs);
    return 0;
}

int __cdecl Script_GetMaxLines(void *L) {
    void *fs = Self(L);
    if (fs == nullptr)
        return 0;
    Game::Lua::PushNumber(
        L, static_cast<double>(At<uint32_t>(fs, Offsets::OFF_FONTSTRING_MAX_LINES) & Offsets::FONTSTRING_MAX_LINES_MASK));
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"GetUnboundedStringWidth", &Script_GetUnboundedStringWidth},
    {"GetLineHeight", &Script_GetLineHeight},
    {"GetNumLines", &Script_GetNumLines},
    {"GetWrappedWidth", &Script_GetWrappedWidth},
    {"IsTruncated", &Script_IsTruncated},
    {"SetTextToFit", &Script_SetTextToFit},
    {"SetMaxLines", &Script_SetMaxLines},
    {"GetMaxLines", &Script_GetMaxLines},
};

const FontString::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace FontString::Metrics
