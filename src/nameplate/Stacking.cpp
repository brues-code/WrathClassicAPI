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

// Nameplate stacking, as 3.80.2 lays plates out (FUN_1419b5b60, with
// FUN_1419b5fa0 and FUN_1419b6320):
//   - nameplateStackingTypes is a bitfield cvar of Enum.NamePlateStackType:
//     bit 1 stacks enemy plates (a unit the player can attack), bit 2
//     friendly ones. Default: none. Enum.NamePlateStackType is registered
//     with it;
//   - a stacking plate whose box overlaps another's moves up until it sits
//     on that one. A plate's box is its size times nameplateOverlapH (0.8)
//     across and nameplateOverlapV (1.1) up, about its centre. Plates are
//     placed by their nameplateN number, lowest first, and a later one
//     moves while an earlier one stays;
//   - in a stack 6 or more plates tall the plates close up to 0.7 of that
//     gap;
//   - a plate glides to its place: each frame it covers dt * 1.5 of the way
//     (2.5% a frame at 60 fps), from where it was, and back down when it no
//     longer stacks. A moved plate's centre stays below 92% of the screen
//     height.
// 3.80.2 scales the boxes about the screen's corner, so there the two
// overlap cvars only scale the gap; here they scale the box, as their help
// text says.
//
// 3.3.5 lays its plates out in CGUnit_C::UnitNameplatesReposition, which
// the world frame calls while a plate's point has moved. The hook lays them
// out itself while a stacking bit is set or a plate is still gliding back,
// and otherwise leaves it to the engine (nameplateAllowOverlap included). A
// plate is still gliding when no point moved, so each frame that one is,
// the frame tick asks the world frame to lay out again.

#include "Game.h"
#include "Offsets.h"
#include "cvar/Bitfield.h"
#include "cvar/CVar.h"
#include "nameplate/Plates.h"
#include "object/Object.h"
#include "storm/List.h"
#include "tick/FrameTick.h"
#include "unit/Player.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace NamePlate::Stacking {

namespace {

constexpr uint32_t kBitEnemy = 0;    // Enum.NamePlateStackType.Enemy - 1
constexpr uint32_t kBitFriendly = 1; // Enum.NamePlateStackType.Friendly - 1
constexpr int kLongStack = 6;
constexpr float kGap = 0.5f;
constexpr float kLongStackGap = 0.35f;
constexpr float kGlidePerSecond = 0.025f * 60.0f;
constexpr float kTopLimit = 0.92f;

CVar::Handle g_types = nullptr;
CVar::Handle g_overlapH = nullptr;
CVar::Handle g_overlapV = nullptr;

// Where a plate frame is in its glide: the unit it shows and its offset up.
struct Glide {
    uint64_t guid;
    float offset;
    bool seen;
};

std::unordered_map<const uint8_t *, Glide> g_glides;
bool g_gliding = false;

struct Plate {
    uint8_t *frame;
    float x, y, z;    // the plate's TOP point and depth, as the engine placed it
    float height;     // layout units
    float cy, hw, hh; // the stacking box: centre y and half extents
    int order;        // the nameplateN number: lower is placed first
    bool stacks;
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

bool StackBit(uint32_t bit) { return g_types != nullptr && CVar::Bitfield::Get(g_types, bit); }

// An enemy plate is one whose unit the player can attack, or with no player.
bool IsEnemy(void *player, uint64_t guid) {
    void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);
    if (player == nullptr || unit == nullptr)
        return true;
    using CanAttack_t = bool(__thiscall *)(void *self, void *target);
    return reinterpret_cast<CanAttack_t>(Offsets::FUN_UNIT_CAN_ATTACK)(player, unit);
}

// The plate's width and height in layout units: its laid-out rect, else the
// size CGNamePlateFrame::Initialize gave it.
void PlateSize(const uint8_t *frame, float *width, float *height) {
    if ((At<uint32_t>(frame, Offsets::OFF_FRAME_LAYOUT_FLAGS) & Offsets::LAYOUT_RECT_VALID) != 0) {
        const auto *rect = &At<float>(frame, Offsets::OFF_FRAME_RECT); // {minY, minX, maxY, maxX}
        if (rect[3] > rect[1] && rect[2] > rect[0]) {
            *width = rect[3] - rect[1];
            *height = rect[2] - rect[0];
            return;
        }
    }
    const float scale = At<float>(frame, Offsets::OFF_FRAME_LAYOUT_SCALE);
    *width = *reinterpret_cast<const float *>(static_cast<uintptr_t>(Offsets::VAR_NAMEPLATE_WIDTH)) * scale;
    *height = *reinterpret_cast<const float *>(static_cast<uintptr_t>(Offsets::VAR_NAMEPLATE_HEIGHT)) * scale;
}

// The shown plates, as the engine's list holds them.
void Collect(bool stackEnemy, bool stackFriendly, float overlapH, float overlapV) {
    g_plates.clear();
    void *player = Unit::LocalPlayer();
    constexpr int kMaxPlates = 1024; // a broken link must not spin forever
    uintptr_t node = *reinterpret_cast<const uintptr_t *>(static_cast<uintptr_t>(Offsets::VAR_NAMEPLATE_LIST_HEAD));
    for (int guard = 0; Storm::IsNode(node) && guard < kMaxPlates; ++guard) {
        auto *frame = reinterpret_cast<uint8_t *>(node);
        node = At<uintptr_t>(frame, Offsets::OFF_NAMEPLATE_LINK_NEXT);
        const uint64_t guid = At<uint64_t>(frame, Offsets::OFF_NAMEPLATE_GUID);
        const float *point = &At<float>(frame, Offsets::OFF_NAMEPLATE_POSITION);
        float width = 0.0f, height = 0.0f;
        PlateSize(frame, &width, &height);
        const int token = TokenIndex(guid);
        Plate plate{};
        plate.frame = frame;
        plate.x = point[0];
        plate.y = point[1];
        plate.z = point[2];
        plate.height = height;
        plate.cy = point[1] - height * 0.5f;
        plate.hw = width * overlapH * 0.5f;
        plate.hh = height * overlapV * 0.5f;
        plate.order = token > 0 ? token : INT_MAX;
        plate.stacks = (stackEnemy || stackFriendly) && (IsEnemy(player, guid) ? stackEnemy : stackFriendly);
        g_plates.push_back(plate);

        Glide &glide = g_glides[frame];
        if (glide.guid != guid)
            glide = {guid, 0.0f, false};
        glide.seen = true;
    }
}

float Centre(const Plate &p) { return p.cy + p.target; }

bool Overlaps(const Plate &a, const Plate &b) {
    return std::fabs(a.x - b.x) < a.hw + b.hw && std::fabs(Centre(a) - Centre(b)) < a.hh + b.hh;
}

// Each stacking plate, by nameplateN number, moves up onto every plate already
// placed that its box overlaps; then a tall stack closes up.
void Stack() {
    g_order.clear();
    for (int i = 0; i < static_cast<int>(g_plates.size()); ++i)
        if (g_plates[i].stacks)
            g_order.push_back(i);
    std::stable_sort(g_order.begin(), g_order.end(),
                     [](int a, int b) { return g_plates[a].order < g_plates[b].order; });

    // Placed plates, lowest centre first.
    g_placed.clear();
    for (int i : g_order) {
        Plate &p = g_plates[i];
        for (int j : g_placed) {
            const Plate &q = g_plates[j];
            if (!Overlaps(p, q))
                continue;
            p.target = Centre(q) + p.hh + q.hh + 0.001f - p.cy;
            p.below = j;
        }
        auto at = std::find_if(g_placed.begin(), g_placed.end(), [&p](int k) { return Centre(p) < Centre(g_plates[k]); });
        g_placed.insert(at, i);
    }

    // A plate's depth is the length of the longest chain it is part of.
    for (size_t n = g_placed.size(); n-- > 1;) {
        Plate &p = g_plates[g_placed[n]];
        if (p.depth != 0)
            continue;
        int length = 1;
        for (int k = p.below; k >= 0; k = g_plates[k].below)
            ++length;
        for (int k = g_placed[n]; k >= 0; k = g_plates[k].below)
            g_plates[k].depth = std::max(g_plates[k].depth, length);
    }

    // Lowest first: a plate in a long stack sits closer on the one below
    // it, and a plate on one that moved follows it.
    for (int i : g_placed) {
        Plate &p = g_plates[i];
        if (p.below < 0) {
            p.depth = 0;
            continue;
        }
        const Plate &q = g_plates[p.below];
        float gap = kGap;
        if (p.depth >= kLongStack)
            gap = kLongStackGap;
        else if (q.depth != -1) {
            p.depth = 0;
            continue;
        }
        p.target = std::max(0.0f, Centre(q) + (p.hh + q.hh) * 2.0f * gap - p.cy);
        p.depth = -1;
    }
}

// Moves each plate a step along its glide and anchors it there.
void Place(void *worldFrame) {
    const auto *worldRect = &At<float>(worldFrame, Offsets::OFF_FRAME_RECT); // {minY, minX, maxY, maxX}
    const float screenHeight = worldRect[2] - worldRect[0];
    const float settle = screenHeight * 0.0005f;
    const float step = std::min(1.0f, std::max(0.0f, Tick::FrameTick::ElapsedSeconds() * kGlidePerSecond));
    const float worldDepth = At<float>(worldFrame, Offsets::OFF_FRAME_LAYOUT_DEPTH);
    void *worldLayout = static_cast<uint8_t *>(worldFrame) + Offsets::OFF_FRAME_LAYOUT;

    using SetPoint_t = void(__thiscall *)(void *layout, int point, void *relative, int relativePoint, float x, float y,
                                          int resize);
    using SetFrameDepth_t = bool(__thiscall *)(void *frame, float depth, int force);

    g_gliding = false;
    for (const Plate &p : g_plates) {
        Glide &glide = g_glides[p.frame];
        glide.offset += (p.target - glide.offset) * step;
        if (std::fabs(p.target - glide.offset) < settle)
            glide.offset = p.target;
        else
            g_gliding = true;

        float y = p.y + glide.offset;
        if (std::fabs(glide.offset) >= 2.3841858e-07f)
            y = std::min(y, screenHeight * kTopLimit + p.height * 0.5f);

        reinterpret_cast<SetPoint_t>(Offsets::FUN_LAYOUT_SET_POINT)(
            p.frame + Offsets::OFF_FRAME_LAYOUT, Offsets::FRAMEPOINT_TOP, worldLayout, Offsets::FRAMEPOINT_BOTTOMLEFT,
            p.x, y, 1);
        reinterpret_cast<SetFrameDepth_t>(Offsets::FUN_FRAME_SET_FRAME_DEPTH)(p.frame, p.z - worldDepth, 1);
    }
    reinterpret_cast<void(__cdecl *)()>(Offsets::FUN_LAYOUT_RESIZE_PENDING)();
}

void Forget() {
    for (auto it = g_glides.begin(); it != g_glides.end();) {
        if (it->second.seen) {
            it->second.seen = false;
            ++it;
        } else {
            it = g_glides.erase(it);
        }
    }
}

using Reposition_t = void(__cdecl *)(void *worldFrame);
Reposition_t g_original = nullptr;

void __cdecl Reposition_h(void *worldFrame) {
    const bool stackEnemy = StackBit(kBitEnemy);
    const bool stackFriendly = StackBit(kBitFriendly);
    if (worldFrame == nullptr || (!stackEnemy && !stackFriendly && !g_gliding)) {
        g_glides.clear();
        g_gliding = false;
        g_original(worldFrame);
        return;
    }
    Collect(stackEnemy, stackFriendly, g_overlapH != nullptr ? CVar::Float(g_overlapH) : 1.0f,
            g_overlapV != nullptr ? CVar::Float(g_overlapV) : 1.0f);
    Stack();
    Place(worldFrame);
    Forget();
}

const Game::HookAutoRegister _hook{Offsets::FUN_UNIT_NAMEPLATES_REPOSITION, reinterpret_cast<void *>(&Reposition_h),
                                   reinterpret_cast<void **>(&g_original)};

// Lays the plates out again on the next frame.
void RequestLayout() {
    void *worldFrame = *reinterpret_cast<void **>(static_cast<uintptr_t>(Offsets::VAR_WORLD_FRAME));
    if (worldFrame != nullptr)
        reinterpret_cast<void(__thiscall *)(void *)>(Offsets::FUN_WORLDFRAME_SET_NAMEPLATE_UPDATE)(worldFrame);
}

void OnFrame() {
    if (g_gliding)
        RequestLayout();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

bool __cdecl OnChange(CVar::Handle, const char *, const char *, void *) {
    RequestLayout();
    return true;
}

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

} // namespace NamePlate::Stacking
