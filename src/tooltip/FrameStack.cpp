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

// `GameTooltip:SetFrameStack([showHidden [, showRegions [, highlightIndexChanged]]])`
// -> highlightFrame, as 3.80 has it (FUN_141B19440, behind the method body
// FUN_141B4AA30). It replaces 3.3.5's own SetFrameStack(showHidden), which
// lists the frames alone. ClassicAPI's src/tooltip/FrameStack.cpp is the 1.12
// port, from 4.3.4's list and the 3.80 strings; this one follows 3.80's code.
//
// The list:
//   - Every frame of the top's frame list whose rect is known, shown
//     (IsVisible) or showHidden, and under the cursor (rect edges included),
//     by its debug name (Frame::DebugName; "table: %p" for a "" one). A frame
//     whose name starts with "FrameStack" is left out, its regions with it.
//   - With showRegions, each such frame's textures and font strings under the
//     cursor, on the same terms, named after four spaces, at the frame's
//     strata and level. A frame that is not under the cursor itself but has
//     a region that is gets listed too, in the hidden color.
//   - Order: strata, then level, both from the top; then by owning frame
//     (by address, high first); a frame before its regions; then by name,
//     case ignored.
//   - A frame or region is "highlightable" when its rect is not the whole
//     screen's and, for a frame, its name is not UIParent or WorldFrame. A
//     region whose rect is the whole screen takes its frame's. The
//     highlight index counts highlightable entries in list order; it is kept
//     between calls, moves by highlightIndexChanged, and wraps from below 0
//     to the last and from past the last to 0 (to 0 with none).
//
// The lines: DEBUG_FRAMESTACK and the cursor "(%.2f, %.2f)" in UI units
// (HIGHLIGHT_FONT_COLOR, NORMAL_FONT_COLOR); a line per strata
// (FrameStrataToString, "WORLD" for strata 0, HIGHLIGHT_FONT_COLOR); then
// "%s<%d> %s", "-->" for the highlighted entry or four spaces, the level, the
// name. Colors are the GlobalColor rows FRAMESTACK_HIDDEN_COLOR (not
// visible), FRAMESTACK_FRAME_COLOR and FRAMESTACK_REGION_COLOR
// (UI::ColorData).
//
// With a highlighted entry, ANCHORS (HIGHLIGHT_FONT_COLOR) and a line per set
// point in slot order, numbered from 1, as GetPoint reads them:
// "   <%d> %s %s %s %.2f %.2f" (point, the relative region's debug name, ""
// for the screen, relative point, offsets in UI units), or, for a point with
// no relative, "   <%d> %s %.2f %f.2" - 3.80's own format, its typo kept.
// Then SOURCE and "   %s", the region's GetSourceLocation text. Both in
// FRAMESTACK_FRAME_COLOR.
//
// Then OnTooltipSetFrameStack(self, highlightFrame) runs, highlightFrame nil
// with none, and the tooltip shows. The return is highlightFrame, or nothing.
// With no frames at all (the top's list empty) the tooltip is only cleared.
//
// Left out: 3.80 drops from the list one entry owned by a frame its top
// keeps at +0x188, which has no 3.3.5 counterpart we could identify, and
// skips forbidden frames, which 3.3.5 lacks.

#include "Game.h"
#include "Offsets.h"
#include "frame/DebugName.h"
#include "frame/SourceLocation.h"
#include "storm/List.h"
#include "tooltip/Methods.h"
#include "ui/ColorData.h"
#include "ui/FrameObject.h"
#include "ui/Units.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace Tooltip::FrameStack {

namespace {

using Clear_t = void(__thiscall *)(void *tooltip);
using AddLine_t = void(__thiscall *)(void *tooltip, const char *left, const char *right, const uint32_t *leftColor,
                                     const uint32_t *rightColor, int wrap);
using GetRect_t = int(__thiscall *)(const void *layout, float *rect);
using NdcToDdc_t = void(__cdecl *)(float x, float y, float *ddcX, float *ddcY);
using ToString_t = const char *(__cdecl *)(int value);
using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);
using RunScript_t = void(__thiscall *)(void *object, const void *slot, int nargs, const char *taint);
using Show_t = void(__thiscall *)(void *frame);

template <typename T> T At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(object) + offset);
}

const void *LayoutOf(const void *region) { return static_cast<const uint8_t *>(region) + Offsets::OFF_REGION_LAYOUT; }

// CRect {minY, minX, maxY, maxX} in DDC.
struct Rect {
    float v[4] = {};
    bool operator==(const Rect &o) const { return std::memcmp(v, o.v, sizeof v) == 0; }
    bool Contains(float x, float y) const { return v[1] <= x && x <= v[3] && y <= v[2] && v[0] <= y; }
};

bool GetRect(const void *layout, Rect &rect) {
    return reinterpret_cast<GetRect_t>(Offsets::FUN_LAYOUT_GET_RECT)(layout, rect.v) != 0;
}

struct Entry {
    std::string name;
    int strata;
    int level;
    void *object;
    void *owner; // the frame, a region's own
    bool frame;
    bool visible;
    bool highlightable;
};

int g_highlightIndex = 0;

uint32_t Color(const char *tag) {
    const UI::ColorData::Entry *entry = UI::ColorData::Find(tag);
    return entry != nullptr ? static_cast<uint32_t>(entry->argb) : 0xFFFFFFFFu;
}

// The debug name, or the Lua object's "table: %p" when that is "".
std::string Label(void *L, void *object) {
    std::string name = Frame::DebugName::Get(L, object, false);
    if (!name.empty())
        return name;
    UI::FrameObject::Push(L, object);
    char text[64];
    std::snprintf(text, sizeof text, "%s: %p", Game::Lua::TypeName(L, Game::Lua::Type(L, -1)),
                  Game::Lua::ToPointer(L, -1));
    Game::Lua::SetTop(L, -2);
    return text;
}

bool Before(const Entry &a, const Entry &b) {
    if (a.strata != b.strata)
        return a.strata > b.strata;
    if (a.level != b.level)
        return a.level > b.level;
    if (a.owner != b.owner)
        return reinterpret_cast<uintptr_t>(a.owner) > reinterpret_cast<uintptr_t>(b.owner);
    if (a.frame != b.frame)
        return a.frame;
    return _stricmp(a.name.c_str(), b.name.c_str()) < 0;
}

struct RegionHit {
    void *region;
    Rect rect;
    bool visible;
};

// Appends the frame's entry and, with showRegions, its regions' entries.
void AddFrame(void *L, void *frame, float x, float y, const Rect &screen, bool showHidden, bool showRegions,
              std::vector<Entry> &list, int &count) {
    Rect rect;
    if (!GetRect(LayoutOf(frame), rect))
        return;
    const bool visible = At<uint32_t>(frame, Offsets::OFF_FRAME_IS_VISIBLE) != 0;
    if (!visible && !showHidden)
        return;

    std::vector<RegionHit> hits;
    if (showRegions) {
        const uintptr_t link = At<uint32_t>(frame, Offsets::OFF_FRAME_REGIONS_LINK);
        for (uintptr_t node = At<uintptr_t>(frame, Offsets::OFF_FRAME_REGIONS_HEAD); Storm::IsNode(node);
             node = At<uintptr_t>(reinterpret_cast<void *>(node), link + 4)) {
            void *region = reinterpret_cast<void *>(node);
            const bool regionVisible =
                (At<uint8_t>(region, Offsets::OFF_REGION_SHOWN_FLAGS) & Offsets::REGION_VISIBLE_BIT) != 0;
            RegionHit hit{region, {}, regionVisible};
            if ((regionVisible || showHidden) && GetRect(LayoutOf(region), hit.rect) && hit.rect.Contains(x, y))
                hits.push_back(hit);
        }
    }
    const bool inRect = rect.Contains(x, y);
    if (!inRect && hits.empty())
        return;

    Entry entry{Label(L, frame),
                At<int>(frame, Offsets::OFF_FRAME_STRATA),
                At<int>(frame, Offsets::OFF_FRAME_LEVEL),
                frame,
                frame,
                true,
                visible,
                false};
    if (std::strncmp(entry.name.c_str(), "FrameStack", 10) == 0)
        return;
    if (inRect && !(rect == screen) && entry.name != "UIParent" && entry.name != "WorldFrame") {
        entry.highlightable = true;
        ++count;
    }

    // Each region entry starts as a copy of the frame's.
    const Entry base = entry;
    for (const RegionHit &hit : hits) {
        Entry &region = list.emplace_back(base);
        region.name = "    " + Label(L, hit.region);
        region.object = hit.region;
        region.frame = false;
        region.visible = hit.visible;
        if (!(hit.rect == screen)) {
            region.highlightable = true;
            ++count;
        }
    }
    if (!inRect)
        entry.visible = false;
    list.push_back(std::move(entry));
}

const char *StrataName(int strata) {
    if (strata == Offsets::FRAME_STRATA_WORLD)
        return "WORLD";
    return reinterpret_cast<ToString_t>(Offsets::FUN_FRAME_STRATA_TO_STRING)(strata);
}

const char *PointName(int point) { return reinterpret_cast<ToString_t>(Offsets::FUN_FRAME_POINT_TO_STRING)(point); }

// ANCHORS and SOURCE for the highlighted entry.
void AddDetails(void *L, void *tooltip, const Entry &entry, const void *top) {
    const auto addLine = reinterpret_cast<AddLine_t>(Offsets::FUN_TOOLTIP_ADD_LINE);
    const uint32_t header = Color("HIGHLIGHT_FONT_COLOR");
    const uint32_t color = Color("FRAMESTACK_FRAME_COLOR");
    char text[1024];

    addLine(tooltip, "ANCHORS", nullptr, &header, &header, 0);
    const auto *points = reinterpret_cast<const uint8_t *const *>(static_cast<const uint8_t *>(LayoutOf(entry.object)) +
                                                                  Offsets::OFF_LAYOUT_POINTS);
    int n = 1;
    for (int slot = 0; slot < Offsets::LAYOUT_POINT_COUNT; ++slot) {
        const uint8_t *point = points[slot];
        if (point == nullptr)
            continue;
        const uint32_t flags = At<uint32_t>(point, Offsets::OFF_LAYOUT_POINT_FLAGS);
        if ((flags & Offsets::LAYOUT_POINT_UNUSED) != 0)
            continue;
        const double x = UI::Units::ToUi(At<float>(point, 0));
        const double y = UI::Units::ToUi(At<float>(point, 4));
        if ((flags & Offsets::LAYOUT_POINT_NO_RELATIVE) == 0) {
            const auto *relative = At<const uint8_t *>(point, Offsets::OFF_LAYOUT_POINT_RELATIVE);
            std::string relativeName;
            if (relative != nullptr && relative != top)
                relativeName = Frame::DebugName::Get(
                    L, const_cast<uint8_t *>(relative - Offsets::OFF_REGION_LAYOUT), false);
            std::snprintf(text, sizeof text, "   <%d> %s %s %s %.2f %.2f", n, PointName(slot),
                          relativeName.c_str(), PointName(static_cast<int8_t>(flags & 0xFF)), x, y);
        } else {
            std::snprintf(text, sizeof text, "   <%d> %s %.2f %f.2", n, PointName(slot), x, y);
        }
        addLine(tooltip, text, nullptr, &color, &color, 0);
        ++n;
    }

    addLine(tooltip, "SOURCE", nullptr, &header, &header, 0);
    std::snprintf(text, sizeof text, "   %s", Frame::SourceLocation::Text(entry.object, !entry.frame).c_str());
    addLine(tooltip, text, nullptr, &color, &color, 0);
}

int __cdecl Script_SetFrameStack(void *L) {
    void *tooltip =
        UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_TOOLTIP_OBJECT_TYPE));
    if (tooltip == nullptr)
        return 0;
    const bool showHidden = Game::Lua::ToBoolean(L, 2) != 0;
    const bool showRegions = Game::Lua::ToBoolean(L, 3) != 0;
    const int highlightDelta = Game::Lua::OptInteger(L, 4, 0);

    reinterpret_cast<Clear_t>(Offsets::FUN_TOOLTIP_CLEAR)(tooltip);

    const auto *top = *reinterpret_cast<const uint8_t *const *>(Offsets::VAR_SIMPLE_TOP);
    if (top == nullptr)
        return 0;
    uintptr_t node = At<uintptr_t>(top, Offsets::OFF_SIMPLE_TOP_FRAMES_HEAD);
    if (!Storm::IsNode(node))
        return 0;

    float x = 0.0f;
    float y = 0.0f;
    reinterpret_cast<NdcToDdc_t>(Offsets::FUN_NDC_TO_DDC)(
        At<float>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_POSITION),
        At<float>(top, Offsets::OFF_SIMPLE_TOP_MOUSE_POSITION + 4), &x, &y);
    Rect screen;
    GetRect(top, screen);

    std::vector<Entry> list;
    int count = 0;
    for (; Storm::IsNode(node); node = At<uintptr_t>(reinterpret_cast<void *>(node), Offsets::OFF_FRAME_FRAMES_NEXT))
        AddFrame(L, reinterpret_cast<void *>(node), x, y, screen, showHidden, showRegions, list, count);

    if (count < 1) {
        g_highlightIndex = 0;
    } else {
        g_highlightIndex += highlightDelta;
        if (g_highlightIndex < 0)
            g_highlightIndex = count - 1;
        else if (g_highlightIndex >= count)
            g_highlightIndex = 0;
    }

    std::sort(list.begin(), list.end(), Before);

    const auto addLine = reinterpret_cast<AddLine_t>(Offsets::FUN_TOOLTIP_ADD_LINE);
    const uint32_t highlightColor = Color("HIGHLIGHT_FONT_COLOR");
    const uint32_t normalColor = Color("NORMAL_FONT_COLOR");
    const uint32_t frameColor = Color("FRAMESTACK_FRAME_COLOR");
    const uint32_t regionColor = Color("FRAMESTACK_REGION_COLOR");
    const uint32_t hiddenColor = Color("FRAMESTACK_HIDDEN_COLOR");

    char text[1100];
    std::snprintf(text, sizeof text, "(%.2f, %.2f)", static_cast<double>(UI::Units::ToUi(x)),
                  static_cast<double>(UI::Units::ToUi(y)));
    const char *title = reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT)("DEBUG_FRAMESTACK", -1, 0);
    addLine(tooltip, title, text, &highlightColor, &normalColor, 0);

    int lastStrata = -1;
    int index = 0;
    const Entry *highlight = nullptr;
    for (const Entry &entry : list) {
        if (entry.strata != lastStrata) {
            addLine(tooltip, StrataName(entry.strata), nullptr, &highlightColor, &highlightColor, 0);
            lastStrata = entry.strata;
        }
        bool marked = false;
        if (entry.highlightable) {
            if (index == g_highlightIndex) {
                highlight = &entry;
                marked = true;
            }
            ++index;
        }
        std::snprintf(text, sizeof text, "%s<%d> %s", marked ? "-->" : "    ", entry.level, entry.name.c_str());
        const uint32_t *color = !entry.visible ? &hiddenColor : entry.frame ? &frameColor : &regionColor;
        addLine(tooltip, text, nullptr, color, color, 0);
    }

    if (highlight != nullptr)
        AddDetails(L, tooltip, *highlight, top);

    const void *slot = static_cast<const uint8_t *>(tooltip) + Offsets::OFF_TOOLTIP_ON_SET_FRAME_STACK;
    if (At<uint32_t>(slot, 0) != 0) {
        if (highlight != nullptr)
            UI::FrameObject::Push(L, highlight->object);
        else
            Game::Lua::PushNil(L);
        reinterpret_cast<RunScript_t>(Offsets::FUN_FRAMESCRIPT_OBJECT_RUN_SCRIPT)(tooltip, slot, 1, nullptr);
    }
    reinterpret_cast<Show_t>(Offsets::FUN_SIMPLEFRAME_SHOW)(tooltip);

    if (highlight == nullptr)
        return 0;
    UI::FrameObject::Push(L, highlight->object);
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetFrameStack", &Script_SetFrameStack},
};

const Tooltip::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace Tooltip::FrameStack
