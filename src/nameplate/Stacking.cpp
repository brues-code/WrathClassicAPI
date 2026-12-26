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

// Nameplate stacking, as the 3.80.2 client lays plates out each frame
// (FUN_1419b5b60: collect FUN_1419b5fa0, stack FUN_1419b6320, glide
// FUN_14194e040, place FUN_14194e700):
//   - nameplateStackingTypes is a bitfield cvar of Enum.NamePlateStackType:
//     bit 1 stacks enemy plates (a unit the player can attack), bit 2
//     friendly ones. Default: none. Enum.NamePlateStackType is registered
//     with it;
//   - plates are placed one by one (FUN_1419b5df0): players first, then elite
//     and boss units, then the rest, each group by nameplateN number
//     (OrderGroup puts bosses before elites, see below). A placed plate keeps
//     its own spot unless it overlaps one placed before it;
//   - each stacking plate moves up onto every placed stacking plate whose box
//     its box overlaps: its centre goes to that plate's centre plus both box
//     half heights plus 0.001. A box is the rect of what the plate draws
//     (FUN_140588a20: shown font strings with text and textures with an
//     image, at any depth), times nameplateOverlapH (0.8) across and
//     nameplateOverlapV (1.1) up. A plate that draws nothing has no box and
//     keeps its own spot;
//   - plate:SetStackingBoundsFrame(frame) (0x140c606e0) makes the box from
//     what that frame draws instead. The plate keeps the frame until it is
//     given another, also when it goes on to show another unit. As in Forever
//     1.60.1, only a frame whose parent is the plate counts;
//   - in a stack 6 or more plates tall each plate sits 0.7 of that height
//     above the one below it (0.35 for 0.5), and a plate on one that moved
//     follows it;
//   - a plate glides to its place: each frame its offset covers
//     dt * 0.025 * 60 of the way (2.5% at 60 fps), and back to 0 when it no
//     longer stacks. Here it is there once it is within 1/2000 of the screen
//     height;
//   - while a plate's offset is not 0 (|offset| >= 2.3841858e-07), its bottom
//     stays at or below 92% of the screen height less half its box height;
//     the target's or a soft target's also at or above 10% plus half its box.
// Where this differs from 3.80.2:
//   - 3.80.2 puts the plates' points that far apart, and not their boxes'
//     centres. Plates that draw different things then overlap or leave a gap;
//   - 3.80.2 scales the boxes about the screen's corner, which leaves
//     nameplateOverlapH without effect and applies nameplateOverlapV twice to
//     the gap. Here they scale the box about its centre, as their help texts
//     say and as Forever 1.60.1 does;
//   - 3.80.2 and Forever put elites (classification 1 and 2) and bosses (the
//     creature record's boss flag) in one group. The adds of a raid boss are
//     elites too, so there they can push the boss's plate up. Here bosses come
//     first, and a "worldboss" unit is a boss too;
//   - 3.80.2 anchors a plate's BOTTOM at its point; 3.3.5 hangs its TOP from
//     it, so the clamps on the bottom edge go through the plate's height.
//
// 3.3.5 lays its plates out in CGUnit_C::UnitNameplatesReposition. With
// nameplateAllowOverlap 0 it seats each plate with SmartScreenRectPositionFrame,
// which moves the plate off the plates already seated and clamps it onto the
// screen; with 1 it anchors each plate at its point. With no stacking bit set
// and no plate still gliding back, the hook leaves the whole layout to it.
// Otherwise:
//   - stacking plates, and plates still gliding back, are placed here first.
//     With nameplateAllowOverlap 0 they take the seat's screen clamp and go
//     into its grid as a seated plate does;
//   - every other plate is placed as the engine places it, after them, so the
//     seat moves it off the stacked plates as off any seated plate.
// The layout only runs in a frame where a plate's point moved (the world
// frame's reposition flag). 3.80.2 lays out every frame, so a cast bar that
// appears on a still plate counts at once: while plates stack or glide, the
// frame tick sets the flag for the next frame.

#include "Game.h"
#include "Offsets.h"
#include "cvar/Bitfield.h"
#include "cvar/CVar.h"
#include "frame/BoundsRect.h"
#include "frame/Layout.h"
#include "frame/Lifetime.h"
#include "frame/Methods.h"
#include "nameplate/Focus.h"
#include "nameplate/Plates.h"
#include "nameplate/Stacking.h"
#include "object/Object.h"
#include "storm/List.h"
#include "tick/FrameTick.h"
#include "ui/FrameObject.h"
#include "unit/Player.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <unordered_map>
#include <vector>

namespace NamePlate::Stacking {

namespace {

constexpr uint32_t kBitEnemy = 0;    // Enum.NamePlateStackType.Enemy - 1
constexpr uint32_t kBitFriendly = 1; // Enum.NamePlateStackType.Friendly - 1
constexpr uint32_t kClassElite = 1;
constexpr uint32_t kClassRareElite = 2;
constexpr uint32_t kClassWorldBoss = 3;
constexpr int kLongStack = 6;
constexpr float kGap = 0.5f;
constexpr float kLongStackGap = 0.35f;
constexpr float kOverlapSlack = 0.001f;
constexpr float kGlideRate = 0.025f; // FUN_1419b5b60's 0x3CCCCCCD, times 60 by the lerp
constexpr float kNonZero = 2.3841858e-07f;
// A glide this close to its place (about half a pixel) is there. 3.80.2 has no
// such end: it places every plate each frame. In layout units an offset is
// about 0.03, and the lerp takes some 460 frames to come within kNonZero,
// moving the plate by less than a pixel, and laying it out again, every frame.
constexpr float kSettle = 0.0005f;
constexpr float kTopInset = 0.08f;
constexpr float kFocusBottomInset = 0.1f;

CVar::Handle g_types = nullptr;
CVar::Handle g_overlapH = nullptr;
CVar::Handle g_overlapV = nullptr;

// A plate frame this hook places: the unit it shows, its offset up, and where
// it is anchored (nowhere yet: NaN, equal to no place).
struct Glide {
    uint64_t guid;
    float offset = 0.0f;
    float x = std::numeric_limits<float>::quiet_NaN();
    float top = std::numeric_limits<float>::quiet_NaN();
    float depth = std::numeric_limits<float>::quiet_NaN();
    bool seen = false;
};

std::unordered_map<const uint8_t *, Glide> g_glides;
bool g_gliding = false;

// Each plate's stacking bounds frame.
std::unordered_map<const void *, void *> g_bounds;

struct Plate {
    uint8_t *frame;
    const float *point; // the engine's place for the plate's TOP: x, y, depth
    float width, height;
    float cx, cy; // the box's centre at offset 0
    float hw, hh; // the box's half extents
    int group;    // OrderGroup: lower is placed first
    int order;    // the nameplateN number, within a group
    bool stacks;
    bool boxed; // draws something
    bool focus; // the target or a soft target
    Glide *glide;
    float target = 0.0f;
    int below = -1; // the plate this one sits on
    int depth = 0;
};

std::vector<Plate> g_plates;
std::vector<int> g_order;
std::vector<int> g_placed;

template <typename T>
T &At(const void *base, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(base) + offset);
}

void *LayoutOf(void *frame) { return static_cast<uint8_t *>(frame) + Offsets::OFF_FRAME_LAYOUT; }

bool StackBit(uint32_t bit) { return g_types != nullptr && CVar::Bitfield::Get(g_types, bit); }

bool AllowOverlap() {
    const CVar::Handle cvar = *reinterpret_cast<const CVar::Handle *>(
        static_cast<uintptr_t>(Offsets::VAR_CVAR_NAMEPLATE_ALLOW_OVERLAP));
    return cvar != nullptr && CVar::Int(cvar) != 0;
}

// The layout's width or height, read as the seat reads them.
float Extent(void *layout, uintptr_t slot) {
    using Extent_t = float(__thiscall *)(void *layout);
    const auto *vtable = *static_cast<const uintptr_t *const *>(layout);
    return reinterpret_cast<Extent_t>(vtable[slot / sizeof(uintptr_t)])(layout);
}

// An enemy plate is one whose unit the player can attack, or with no player.
bool IsEnemy(void *player, void *unit) {
    if (player == nullptr || unit == nullptr)
        return true;
    using CanAttack_t = bool(__thiscall *)(void *self, void *target);
    return reinterpret_cast<CanAttack_t>(Offsets::FUN_UNIT_CAN_ATTACK)(player, unit);
}

// Which plates are placed first: 0 a player, 1 a boss, 2 an elite, 3 any other
// unit, 4 none.
int OrderGroup(void *unit) {
    if (unit == nullptr)
        return 4;
    if (Object::TypeId(unit) == Offsets::OBJECT_TYPE_PLAYER)
        return 0;
    const auto *creature = At<const uint8_t *>(unit, Offsets::OFF_UNIT_CREATURE_CACHE);
    const bool boss = creature != nullptr &&
                      (At<uint32_t>(creature, Offsets::OFF_CREATURE_CACHE_TYPE_FLAGS) &
                       Offsets::CREATURE_TYPE_FLAG_BOSS) != 0;
    using Classification_t = uint32_t(__thiscall *)(void *unit);
    const uint32_t rank = reinterpret_cast<Classification_t>(Offsets::FUN_UNIT_GET_CREATURE_CLASSIFICATION)(unit);
    if (boss || rank == kClassWorldBoss)
        return 1;
    return rank == kClassElite || rank == kClassRareElite ? 2 : 3;
}

// The rect that the plate's box is made from, with the plate hung from
// `point`: what the plate draws, or what its stacking bounds frame draws where
// that frame counts. False when that is nothing.
bool BoxRect(uint8_t *plate, const float *point, Frame::Layout::Rect &box) {
    const auto it = g_bounds.find(plate);
    void *bounds = it != g_bounds.end() ? it->second : nullptr;
    const bool counts = bounds != nullptr && At<void *>(bounds, Offsets::OFF_FRAME_PARENT) == plate;
    Frame::Layout::Rect whole;
    if (!Frame::Layout::GetResolvedRect(plate, whole) ||
        !Frame::BoundsRect::OfContent(counts ? bounds : plate, box))
        return false;
    // From where the plate stands now to where the point puts it.
    const float dx = point[0] - (whole.left + whole.right) * 0.5f;
    const float dy = point[1] - whole.top;
    box = {box.bottom + dy, box.left + dx, box.top + dy, box.right + dx};
    return true;
}

// The shown plates, in the engine's list order, as UnitNameplatesReposition
// walks it.
void Collect(bool stackEnemy, bool stackFriendly, float overlapH, float overlapV) {
    g_plates.clear();
    for (auto &entry : g_glides)
        entry.second.seen = false;
    void *player = Unit::LocalPlayer();
    constexpr int kMaxPlates = 1024; // a broken link must not spin forever
    uintptr_t node = *reinterpret_cast<const uintptr_t *>(static_cast<uintptr_t>(Offsets::VAR_NAMEPLATE_LIST_HEAD));
    for (int guard = 0; Storm::IsNode(node) && guard < kMaxPlates; ++guard) {
        auto *frame = reinterpret_cast<uint8_t *>(node);
        node = At<uintptr_t>(frame, Offsets::OFF_NAMEPLATE_LINK_NEXT);
        const uint64_t guid = At<uint64_t>(frame, Offsets::OFF_NAMEPLATE_GUID);
        void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);

        Plate p{};
        p.frame = frame;
        p.point = &At<float>(frame, Offsets::OFF_NAMEPLATE_POSITION);
        void *layout = LayoutOf(frame);
        p.width = Extent(layout, Offsets::VTBL_LAYOUT_GET_WIDTH);
        p.height = Extent(layout, Offsets::VTBL_LAYOUT_GET_HEIGHT);
        p.group = OrderGroup(unit);
        const int token = TokenIndex(guid);
        p.order = token > 0 ? token : INT_MAX;
        p.stacks = (stackEnemy || stackFriendly) && (IsEnemy(player, unit) ? stackEnemy : stackFriendly);
        Frame::Layout::Rect box;
        p.boxed = p.stacks && BoxRect(frame, p.point, box);
        if (p.boxed) {
            p.cx = (box.left + box.right) * 0.5f;
            p.cy = (box.bottom + box.top) * 0.5f;
            p.hw = (box.right - box.left) * overlapH * 0.5f;
            p.hh = (box.top - box.bottom) * overlapV * 0.5f;
        } else {
            p.hh = p.height * overlapV * 0.5f; // for the screen edges
        }
        p.focus = Focus::Rank(guid) != 0;

        // A plate placed here keeps its glide while it stacks or is still
        // gliding back; one back at 0 that no longer stacks, or now showing
        // another unit, goes back to the engine.
        auto it = g_glides.find(frame);
        if (it != g_glides.end() && (it->second.guid != guid || (!p.stacks && it->second.offset == 0.0f))) {
            g_glides.erase(it);
            it = g_glides.end();
        }
        if (it == g_glides.end() && p.stacks)
            it = g_glides.emplace(frame, Glide{guid}).first;
        if (it != g_glides.end()) {
            it->second.seen = true;
            p.glide = &it->second;
        }
        g_plates.push_back(p);
    }
}

float Centre(const Plate &p) { return p.cy + p.target; }

bool Overlaps(const Plate &a, const Plate &b) {
    return std::fabs(a.cx - b.cx) < a.hw + b.hw && std::fabs(Centre(a) - Centre(b)) < a.hh + b.hh;
}

// Each stacking plate, in order, moves up onto every placed plate its box
// overlaps; then a tall stack closes up.
void Stack() {
    g_order.clear();
    for (int i = 0; i < static_cast<int>(g_plates.size()); ++i)
        if (g_plates[i].boxed)
            g_order.push_back(i);
    std::stable_sort(g_order.begin(), g_order.end(), [](int a, int b) {
        const Plate &p = g_plates[a], &q = g_plates[b];
        return p.group != q.group ? p.group < q.group : p.order < q.order;
    });

    // Placed plates, lowest centre first.
    g_placed.clear();
    for (int i : g_order) {
        Plate &p = g_plates[i];
        for (int j : g_placed) {
            const Plate &q = g_plates[j];
            if (!Overlaps(p, q))
                continue;
            p.target = Centre(q) + p.hh + q.hh + kOverlapSlack - p.cy;
            p.below = j;
        }
        auto at = std::find_if(g_placed.begin(), g_placed.end(), [&p](int k) { return Centre(p) < Centre(g_plates[k]); });
        g_placed.insert(at, i);
    }

    // A plate's depth is the length of the longest stack it is part of
    // (FUN_1419b62d0), counted from each top plate down.
    for (size_t n = g_placed.size(); n-- > 1;) {
        const int top = g_placed[n];
        if (g_plates[top].depth != 0)
            continue;
        int length = 1;
        for (int k = g_plates[top].below; k >= 0; k = g_plates[k].below)
            ++length;
        for (int k = top; k >= 0; k = g_plates[k].below)
            g_plates[k].depth = std::max(g_plates[k].depth, length);
    }

    // Lowest first: a plate in a long stack sits closer on the one below it,
    // and a plate on one that moved here follows it (depth -1 marks a moved
    // plate).
    for (int i : g_placed) {
        Plate &p = g_plates[i];
        if (p.below < 0) {
            p.depth = 0;
            continue;
        }
        const Plate &q = g_plates[p.below];
        float gap = kGap;
        if (p.depth >= kLongStack) {
            gap = kLongStackGap;
        } else if (q.depth != -1) {
            p.depth = 0;
            continue;
        }
        p.target = std::max(0.0f, Centre(q) + (p.hh + q.hh) * 2.0f * gap - p.cy);
        p.depth = -1;
    }
}

// The seat's clamp: up to `lo`, then down to `hi`, which wins.
float ClampSeat(float value, float lo, float hi) {
    const float raised = value < lo ? lo : value;
    return raised >= hi ? hi : raised;
}

// Puts a seated plate's rect {top, left, bottom, right} into the plates'
// grid, moved back onto the screen first as SmartScreenRectClipRect
// (0x00615240, which takes the rect in ESI) moves it.
void Claim(float top, float left, float bottom, float right, float screenW, float screenH) {
    const float height = top - bottom;
    const float width = right - left;
    if (screenH <= top) {
        top = screenH;
        bottom = screenH - height;
    }
    if (bottom < 0.0f) {
        bottom = 0.0f;
        top = height;
    }
    if (left < 0.0f) {
        left = 0.0f;
        right = width;
    }
    if (screenW < right) {
        right = screenW;
        left = screenW - width;
    }
    void *grid = reinterpret_cast<void *>(static_cast<uintptr_t>(Offsets::VAR_SMART_SCREEN_RECT_GRIDS) +
                                          Offsets::SRECTGRID_NAMEPLATES * Offsets::SMART_SCREEN_RECT_GRID_STRIDE);
    float *rect = reinterpret_cast<float *(__thiscall *)(void *)>(Offsets::FUN_SMART_SCREEN_RECT_GRID_NEW)(grid);
    if (rect == nullptr)
        return;
    rect[0] = top;
    rect[1] = left;
    rect[2] = bottom;
    rect[3] = right;
}

using SetPoint_t = void(__thiscall *)(void *layout, int point, void *relative, int relativePoint, float x, float y,
                                      int resize);
using SetFrameDepth_t = bool(__thiscall *)(void *frame, float depth, int force);

// Where the plate's TOP goes on the world frame, as UnitNameplatesReposition
// anchors it.
void Anchor(void *frame, void *worldFrame, float x, float top, float depth) {
    reinterpret_cast<SetPoint_t>(Offsets::FUN_LAYOUT_SET_POINT)(LayoutOf(frame), Offsets::FRAMEPOINT_TOP,
                                                                LayoutOf(worldFrame), Offsets::FRAMEPOINT_BOTTOMLEFT,
                                                                x, top, 1);
    reinterpret_cast<SetFrameDepth_t>(Offsets::FUN_FRAME_SET_FRAME_DEPTH)(
        frame, depth - At<float>(worldFrame, Offsets::OFF_FRAME_LAYOUT_DEPTH), 1);
}

struct Screen {
    float worldHeight; // the world frame's, for 3.80.2's edges
    float width, height;
    bool seat;
};

// Moves the plate a step along its glide and anchors it there; seated, also
// clamps it onto the screen and claims its rect, as the seat does past its
// search.
void Place(const Plate &p, Glide &glide, void *worldFrame, float step, const Screen &screen) {
    glide.offset = (1.0f - step) * glide.offset + step * p.target;
    if (std::fabs(p.target - glide.offset) < screen.worldHeight * kSettle)
        glide.offset = p.target;
    else
        g_gliding = true;

    float x = p.point[0];
    float top = p.point[1] + glide.offset;
    if (std::fabs(glide.offset) >= kNonZero) {
        const float highest = (screen.worldHeight - screen.worldHeight * kTopInset) - p.hh;
        float bottom = top - p.height;
        if (!p.focus) {
            if (highest <= bottom)
                bottom = highest;
        } else {
            const float lowest = screen.worldHeight * kFocusBottomInset + p.hh;
            if (bottom < lowest)
                bottom = lowest;
            else if (highest <= bottom)
                bottom = highest;
        }
        top = bottom + p.height;
    }
    if (screen.seat) {
        const float halfW = p.width * 0.5f;
        const float halfH = p.height * 0.5f;
        x = ClampSeat(x, halfW, screen.width - halfW);
        top = ClampSeat(top, halfH, screen.height - halfH);
        Claim(top, x - halfW, top - p.height, x + halfW, screen.width, screen.height);
    }

    // Anchoring lays out every frame and region on the plate again.
    if (x == glide.x && top == glide.top && p.point[2] == glide.depth)
        return;
    glide.x = x;
    glide.top = top;
    glide.depth = p.point[2];
    Anchor(p.frame, worldFrame, x, top, p.point[2]);
}

using Reposition_t = void(__cdecl *)(void *worldFrame);
Reposition_t g_original = nullptr;

void __cdecl Reposition_h(void *worldFrame) {
    const bool stackEnemy = StackBit(kBitEnemy);
    const bool stackFriendly = StackBit(kBitFriendly);
    if (worldFrame == nullptr || (!stackEnemy && !stackFriendly && g_glides.empty())) {
        g_glides.clear();
        g_gliding = false;
        g_original(worldFrame);
        return;
    }

    Collect(stackEnemy, stackFriendly, g_overlapH != nullptr ? CVar::Float(g_overlapH) : 1.0f,
            g_overlapV != nullptr ? CVar::Float(g_overlapV) : 1.0f);
    Stack();

    const auto &worldRect = At<Frame::Layout::Rect>(worldFrame, Offsets::OFF_FRAME_RECT);
    Screen screen;
    screen.worldHeight = worldRect.top - worldRect.bottom;
    screen.width = *reinterpret_cast<const float *>(static_cast<uintptr_t>(Offsets::VAR_DDC_WIDTH_SCALE));
    screen.height = *reinterpret_cast<const float *>(static_cast<uintptr_t>(Offsets::VAR_DDC_HEIGHT_SCALE));
    screen.seat = !AllowOverlap();
    const float step = std::clamp(Tick::FrameTick::ElapsedSeconds() * kGlideRate * 60.0f, 0.0f, 1.0f);
    g_gliding = false;
    for (const Plate &p : g_plates)
        if (p.glide != nullptr)
            Place(p, *p.glide, worldFrame, step, screen);

    using Seat_t = void(__cdecl *)(int grid, void *frame, void *parent, const float *position, int center);
    for (const Plate &p : g_plates) {
        if (p.glide != nullptr)
            continue;
        if (screen.seat)
            reinterpret_cast<Seat_t>(Offsets::FUN_SMART_SCREEN_RECT_POSITION_FRAME)(
                Offsets::SRECTGRID_NAMEPLATES, p.frame, worldFrame, p.point, 0);
        else
            Anchor(p.frame, worldFrame, p.point[0], p.point[1], p.point[2]);
    }
    reinterpret_cast<void(__cdecl *)()>(Offsets::FUN_LAYOUT_RESIZE_PENDING)();

    // A plate no longer shown is forgotten.
    for (auto it = g_glides.begin(); it != g_glides.end();) {
        if (it->second.seen)
            ++it;
        else
            it = g_glides.erase(it);
    }
}

const Game::HookAutoRegister _hook{Offsets::FUN_UNIT_NAMEPLATES_REPOSITION, reinterpret_cast<void *>(&Reposition_h),
                                   reinterpret_cast<void **>(&g_original)};

// Lays the plates out again in the next frame.
void RequestLayout() {
    void *worldFrame = *reinterpret_cast<void **>(static_cast<uintptr_t>(Offsets::VAR_WORLD_FRAME));
    if (worldFrame != nullptr)
        reinterpret_cast<void(__thiscall *)(void *)>(Offsets::FUN_WORLDFRAME_SET_NAMEPLATE_UPDATE)(worldFrame);
}

void OnFrame() {
    if (g_gliding || IsOn())
        RequestLayout();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

bool __cdecl OnChange(CVar::Handle, const char *, const char *, void *) {
    RequestLayout();
    return true;
}

int __cdecl Script_SetStackingBoundsFrame(void *L) {
    const int frameType = UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE);
    void *plate = UI::FrameObject::ResolveSelf(L, frameType);
    if (plate == nullptr)
        return 0;
    void *frame = UI::FrameObject::Resolve(L, 2, frameType);
    if (At<uintptr_t>(plate, 0) != Offsets::VTBL_NAMEPLATE || frame == nullptr) {
        Game::Lua::Error(L, "Usage: self:SetStackingBoundsFrame(frame)");
        return 0;
    }
    g_bounds[plate] = frame;
    RequestLayout();
    return 0;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetStackingBoundsFrame", &Script_SetStackingBoundsFrame},
};
const Frame::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

void OnFrameDestroyed(void *frame) {
    g_glides.erase(static_cast<const uint8_t *>(frame));
    if (g_bounds.empty())
        return;
    g_bounds.erase(frame);
    for (auto it = g_bounds.begin(); it != g_bounds.end();) {
        if (it->second == frame)
            it = g_bounds.erase(it);
        else
            ++it;
    }
}

const Frame::Lifetime::OnDestroyed _destroyed{&OnFrameDestroyed};

const Game::Lua::EnumIntegerEntry kStackTypeEntries[] = {{"None", 0}, {"Enemy", 1}, {"Friendly", 2}};

void Register() {
    Game::Lua::RegisterIntegerEnum("Enum", "NamePlateStackType", kStackTypeEntries,
                                   static_cast<int>(sizeof(kStackTypeEntries) / sizeof(kStackTypeEntries[0])));
    g_types = CVar::Register("nameplateStackingTypes",
                             "Determines which types of nameplates stack to prevent overlapping each other.", "\x02",
                             &OnChange);
    g_overlapH = CVar::Register("nameplateOverlapH", "Percentage amount for horizontal overlap of nameplates", "0.8",
                                &OnChange);
    g_overlapV = CVar::Register("nameplateOverlapV", "Percentage amount for vertical overlap of nameplates", "1.1",
                                &OnChange);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

bool IsOn() { return StackBit(kBitEnemy) || StackBit(kBitFriendly); }

} // namespace NamePlate::Stacking
