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

// Which nameplate draws on top, as the 3.80.2 client orders them each frame
// (FUN_1419b5b60, sort FUN_1419b7ca0): by focus rank (NamePlate::Focus), then
// the plate farthest from the camera first, each at a frame level above the
// one before. So the target draws over every other plate, then the soft
// targets, then a near plate over a far one. Forever 1.60.1 does the same.
//
// 3.3.5 sets each plate's level itself, each frame, in CGNamePlateFrame::
// OnLayerUpdate: 20 for the target's plate, 10 for the others, the children
// moved along. While nameplateStackingTypes stacks plates, that one call
// (SITE_NAMEPLATE_UPDATE_LEVEL) raises the plate by a number of levels taken
// here before the frame's updates, from where the plates were drawn last.
// Where this differs from 3.80.2:
//   - only plates that overlap are raised, each just above the plates behind
//     it that it covers. The others keep the engine's level, and so share
//     their draw batches;
//   - a plate is raised by its whole range of levels, the frames an addon put
//     on it included, so no part of one plate draws between parts of another;
//   - "farther" is the plate's depth, the measure 3.3.5's own pick of the
//     plate under the cursor (SetNamePlateFocus) uses: the nearest plate but
//     the target's. So of the other plates, the one on top takes the mouse,
//     unless it is a soft target's over a nearer one.

#include "Game.h"
#include "Offsets.h"
#include "frame/BoundsRect.h"
#include "nameplate/Focus.h"
#include "nameplate/Plates.h"
#include "nameplate/Stacking.h"
#include "object/Object.h"
#include "patch/Patch.h"
#include "storm/List.h"
#include "tick/FrameTick.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <vector>

namespace NamePlate::DrawOrder {

namespace {

using Frame::Layout::Rect;

constexpr int kTargetLevel = 20; // OnLayerUpdate's levels
constexpr int kLevel = 10;

struct Plate {
    void *frame;
    int focus;
    float depth; // larger is farther
    int index;   // the nameplateN number, for plates at one depth
    Rect rect;   // all it draws
    int low, high; // the levels it draws at, at the engine's level
    int raise;
};

struct Raised {
    const void *frame;
    int by;
};

std::vector<Plate> g_plates;
std::vector<Raised> g_raised;

template <typename T>
T At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(object) + offset);
}

int LevelOf(const void *frame) { return At<int>(frame, Offsets::OFF_FRAME_LEVEL); }

// The levels a frame and its shown children draw at. A child of another
// stratum does not follow its parent's level, so it does not count.
void AddLevels(const void *frame, int strata, int &low, int &high) {
    const int level = LevelOf(frame);
    low = std::min(low, level);
    high = std::max(high, level);
    for (uintptr_t node = At<uintptr_t>(frame, Offsets::OFF_FRAME_CHILDREN_HEAD); Storm::IsNode(node);
         node = At<uintptr_t>(reinterpret_cast<void *>(node), Offsets::OFF_FRAME_CHILD_NODE_NEXT)) {
        const void *child = At<const void *>(reinterpret_cast<void *>(node), Offsets::OFF_FRAME_CHILD_NODE_FRAME);
        if (child != nullptr && At<uint32_t>(child, Offsets::OFF_SIMPLEFRAME_IS_SHOWN) != 0 &&
            At<int>(child, Offsets::OFF_FRAME_STRATA) == strata)
            AddLevels(child, strata, low, high);
    }
}

// The shown plates, back to front, their levels as the engine will set them.
void Collect() {
    g_plates.clear();
    const uint64_t target = Object::ReadGlobal<uint64_t>(Offsets::VAR_TARGET_GUID);
    ForEachShown([target](const uint8_t *frame, uint64_t guid) {
        Plate p{};
        p.frame = const_cast<uint8_t *>(frame);
        if (!Frame::BoundsRect::Of(p.frame, p.rect))
            return;
        p.focus = Focus::Rank(guid);
        p.depth = At<float>(frame, Offsets::OFF_NAMEPLATE_POSITION + 2 * sizeof(float));
        const int index = TokenIndex(guid);
        p.index = index > 0 ? index : INT_MAX;
        const int level = LevelOf(frame);
        int low = level, high = level;
        AddLevels(frame, At<int>(frame, Offsets::OFF_FRAME_STRATA), low, high);
        const int base = guid == target ? kTargetLevel : kLevel;
        p.low = base + (low - level);
        p.high = base + (high - level);
        g_plates.push_back(p);
    });
    std::sort(g_plates.begin(), g_plates.end(), [](const Plate &a, const Plate &b) {
        if (a.focus != b.focus)
            return a.focus < b.focus;
        if (a.depth != b.depth)
            return a.depth > b.depth;
        return a.index < b.index;
    });
}

bool Intersects(const Rect &a, const Rect &b) {
    return a.left < b.right && b.left < a.right && a.bottom < b.top && b.bottom < a.top;
}

// Before the frame's updates: how far each plate goes up this frame.
void BeforeUpdate() {
    g_raised.clear();
    if (!Stacking::IsOn() || !Object::InWorld())
        return;
    Collect();
    for (size_t i = 0; i < g_plates.size(); ++i) {
        Plate &p = g_plates[i];
        for (size_t k = 0; k < i; ++k) {
            const Plate &q = g_plates[k];
            if (Intersects(p.rect, q.rect))
                p.raise = std::max(p.raise, q.high + q.raise + 1 - p.low);
        }
        if (p.raise > 0)
            g_raised.push_back({p.frame, p.raise});
    }
}

const Tick::FrameTick::AutoSubscribeBefore _before{&BeforeUpdate};

// Stands in for OnLayerUpdate's SetFrameLevel call, with its `__thiscall
// (frame, int level, int shiftChildren)` shape.
void __fastcall SetPlateLevel(void *plate, void * /*edx*/, int level, int shiftChildren) {
    for (const Raised &r : g_raised) {
        if (r.frame == plate) {
            level += r.by;
            break;
        }
    }
    using SetFrameLevel_t = void(__thiscall *)(void *frame, int level, int shiftChildren);
    reinterpret_cast<SetFrameLevel_t>(Offsets::FUN_FRAME_SET_FRAME_LEVEL)(plate, level, shiftChildren);
}

void Register() {
    Patch::RedirectCall(Offsets::SITE_NAMEPLATE_UPDATE_LEVEL, Offsets::FUN_FRAME_SET_FRAME_LEVEL,
                        reinterpret_cast<const void *>(&SetPlateLevel));
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::DrawOrder
