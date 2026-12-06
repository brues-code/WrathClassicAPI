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

// The soft-target icons: `SoftTargetIconEnemy` over `softenemy`,
// `SoftTargetIconFriend` over `softfriend`, `SoftTargetIconInteract` over
// `softinteract` (3.80.2 defaults 0, 0, 1). The image is the cursor the mouse
// shows over the object (Cursor::Hover), its Unable form while the object is
// out of reach; the plain pointer shows only with `SoftTargetLowPriorityIcons`
// 1. One object gets one icon whatever roles it holds, in the order enemy,
// friend, interact. The icons show while the interface shows.
//
// 3.80.2 draws the icon in one of two places (ClassicAPI's
// docs/notes/soft-targeting-3802.md, "Soft-target visuals"):
//   - a unit with a nameplate: on top of the plate, SoftTargetNameplateSize
//     (19) square, 0 for none. Here the icon's BOTTOM is anchored to the
//     plate's TOP, so it follows the plate wherever the engine puts it;
//   - any other object: the engine's world icon (FUN_141378e70), above the
//     name; a raid marker takes that place first. Here the place is 3.3.5's
//     raid marker: the object's name position, raised by the name block and
//     its scale while the name shows, projected onto the world frame.
// The world icon is SoftTargetWorldtextSize square at every distance, scaled
// by SoftTargetWorldtextNearScale at NearDist down to 1 at FarDist from the
// camera when NearScale is above 1, and it pops in from half size (3.80.2's
// steps, below). SoftTargetIconGameObject is registered as 3.80.2 registers
// it; nothing in its engine reads it. Off screen an icon hides.
//
// The textures belong to the world frame, so they draw under the rest of the
// interface, and are anchored rather than parented to a plate: a nameplate
// addon that reads a plate's regions sees none of them.

#include "Game.h"
#include "Offsets.h"
#include "cursor/Hover.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "tick/FrameTick.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace Target::SoftTargetIcon {

namespace {

using GetData_t = void *(__fastcall *)(void *heap, void *, int, const char *, int);
using Constructor_t = void *(__fastcall *)(void *block, void *, void *frame, uint32_t layer, int show);
using SetTextureFile_t = int(__thiscall *)(void *texture, const char *path, int wrapU, int wrapV, int filter,
                                           int imageMode);
using SetPoint_t = void(__fastcall *)(void *layout, void *, int point, void *relative, int relativePoint, float x,
                                      float y, int doResize);
using ClearAllPoints_t = void(__thiscall *)(void *layout);
using SetSize_t = void(__thiscall *)(void *layout, float size);
using Region_t = void(__fastcall *)(void *region);
using NamePosition_t = void(__thiscall *)(void *object, float out[3]);
using NameScale_t = float(__cdecl *)(void *object);
using RaidTargetIndex_t = uint32_t(__cdecl *)(uint32_t lo, uint32_t hi);
using ShouldDrawRaidMarker_t = int(__thiscall *)(void *object, uint32_t index);
using ScreenCoords_t = bool(__thiscall *)(void *worldFrame, const float world[3], float out[3], uint32_t *flags);
using AsyncTimeMs_t = uint32_t(__cdecl *)();

constexpr int kTypeMask = Offsets::OBJ_FLAGS_UNIT | Offsets::OBJ_FLAGS_GAMEOBJECT | Offsets::OBJ_FLAGS_CORPSE;
constexpr uint32_t kRaidMarkers = 8;

CVar::Handle g_enemy = nullptr;
CVar::Handle g_friend = nullptr;
CVar::Handle g_interact = nullptr;
CVar::Handle g_lowPriority = nullptr;
CVar::Handle g_plateSize = nullptr;
CVar::Handle g_worldSize = nullptr;
CVar::Handle g_nearScale = nullptr;
CVar::Handle g_nearDist = nullptr;
CVar::Handle g_farDist = nullptr;

struct Icon {
    void *tex;
    char path[260];
    float size;
    bool shown;
    uint64_t guid; // the object the pop-in belongs to
    float pop;     // the world icon's pop-in scale, 0 while it is not drawn
};

// One per soft unit: enemy, friend, interact.
constexpr int kIcons = 3;
Icon g_icons[kIcons] = {};
void *g_parent = nullptr; // the world frame the icons' textures belong to
uint32_t g_lastMs = 0;
float g_elapsed = 0.0f; // seconds since the previous frame

void *LayoutOf(void *region) { return static_cast<uint8_t *>(region) + Offsets::OFF_REGION_LAYOUT; }

// UI units at scale 1 to layout units.
float ToDdc(float units) {
    return units / (Object::ReadGlobal<float>(Offsets::VAR_ASPECT_COMPENSATION) * 1024.0f) *
           Object::ReadGlobal<float>(Offsets::VAR_DDC_WIDTH_SCALE);
}

void *CreateTexture(void *frame) {
    void *block = reinterpret_cast<GetData_t>(Offsets::FUN_DATA_ALLOCATOR_GET)(
        reinterpret_cast<void *>(Offsets::VAR_SIMPLETEXTURE_HEAP), nullptr, 0,
        reinterpret_cast<const char *>(Offsets::VAR_SIMPLETEXTURE_TYPE_NAME), -2);
    if (block == nullptr)
        return nullptr;
    return reinterpret_cast<Constructor_t>(Offsets::FUN_SIMPLETEXTURE_CONSTRUCTOR)(block, nullptr, frame,
                                                                                   Offsets::DRAWLAYER_ARTWORK, 0);
}

void SetShown(Icon &icon, bool shown) {
    if (icon.tex == nullptr || shown == icon.shown)
        return;
    icon.shown = shown;
    auto &flags = *(static_cast<uint8_t *>(icon.tex) + Offsets::OFF_REGION_SHOWN_FLAGS);
    if (shown) {
        flags |= static_cast<uint8_t>(Offsets::REGION_SHOWN_BIT);
        reinterpret_cast<Region_t>(Offsets::FUN_REGION_SHOW_UPDATE)(icon.tex);
    } else {
        flags &= ~static_cast<uint8_t>(Offsets::REGION_SHOWN_BIT);
        reinterpret_cast<Region_t>(Offsets::FUN_REGION_HIDE_UPDATE)(icon.tex);
    }
}

void Hide(Icon &icon) {
    icon.pop = 0.0f;
    SetShown(icon, false);
}

// 3.80.2's smoothing step (FUN_142a5c1d0): toward `target` by
// (1 - e^(-rate dt)) of the gap, at least minRate dt and at most maxRate dt
// per call, landing on it once the gap is within minRate dt.
float Approach(float cur, float target, float minRate, float maxRate, float rate, float dt) {
    const float minStep = minRate * dt;
    const float gap = target - cur;
    const float sign = gap > 0.0f ? 1.0f : (gap < 0.0f ? -1.0f : 0.0f);
    if (!(minStep < sign * gap))
        return target;
    float step = (1.0f - std::exp(-(rate * dt))) * sign * gap;
    if (step < minStep)
        step = minStep;
    else if (step > maxRate * dt)
        step = maxRate * dt;
    return step * sign + cur;
}

// The pop-in (0x141379B5B-0x141379BB8): from at least half size toward 1,
// rate 35, steps of 1 to 1000 per second, while it is more than 2^-21 off.
float Pop(Icon &icon) {
    if (std::fabs(icon.pop - 1.0f) >= 4.76837158203125e-07f)
        icon.pop = Approach(std::fmax(icon.pop, 0.5f), 1.0f, 1.0f, 1000.0f, 35.0f, g_elapsed);
    return icon.pop;
}

// The world icon's point (the raid marker's, 0x007E5640) and the name
// position it is measured from; false when the object's raid marker is drawn
// there.
bool WorldPoint(void *object, uint64_t guid, float point[3], float namePos[3]) {
    const uint32_t mark = reinterpret_cast<RaidTargetIndex_t>(Offsets::FUN_RAID_TARGET_INDEX)(
        static_cast<uint32_t>(guid), static_cast<uint32_t>(guid >> 32));
    if (mark < kRaidMarkers &&
        reinterpret_cast<ShouldDrawRaidMarker_t>(Offsets::FUN_SHOULD_DRAW_RAID_MARKER)(object, mark) != 0)
        return false;
    Object::Virtual<NamePosition_t>(object, Offsets::OFF_CGOBJECT_VTBL_GET_NAME_POSITION)(object, namePos);
    std::memcpy(point, namePos, 3 * sizeof(float));
    void *model = Object::Read<void *>(object, Offsets::OFF_UNIT_WORLD_MODEL);
    if (model != nullptr && Object::Read<uintptr_t>(model, Offsets::OFF_MODEL_DRAW_CALLBACK) == Offsets::FUN_NAME_DRAW) {
        void *name = Object::Read<void *>(model, Offsets::OFF_MODEL_DRAW_CALLBACK_ARG);
        if (name != nullptr && Object::Read<void *>(name, Offsets::OFF_NAME_RECORD_TEXT) != nullptr)
            point[2] += Object::Read<float>(name, Offsets::OFF_NAME_RECORD_HEIGHT) +
                        reinterpret_cast<NameScale_t>(Offsets::FUN_OBJECT_NAME_SCALE)(object) * 0.2f;
    }
    return true;
}

// FUN_141378E70's size: SoftTargetWorldtextSize, or with NearScale above 1
// and NearDist below FarDist, size x NearScale at NearDist blending to size
// at FarDist by the camera's distance to the name position.
float WorldSize(void *worldFrame, const float namePos[3]) {
    const float size = CVar::Float(g_worldSize);
    const float nearScale = CVar::Float(g_nearScale);
    const float nearDist = CVar::Float(g_nearDist);
    const float farDist = CVar::Float(g_farDist);
    if (!(1.0f < nearScale && nearDist < farDist))
        return size;
    float dist = 1.0f;
    if (void *camera = Object::Read<void *>(worldFrame, Offsets::OFF_WORLD_FRAME_CAMERA)) {
        const float *cam =
            reinterpret_cast<const float *>(static_cast<uint8_t *>(camera) + Offsets::OFF_CAMERA_POSITION);
        const float dx = namePos[0] - cam[0], dy = namePos[1] - cam[1], dz = namePos[2] - cam[2];
        dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    const float t = dist < nearDist ? nearDist : (dist > farDist ? farDist : dist);
    return (t - nearDist) / (farDist - nearDist) * (size - size * nearScale) + size * nearScale;
}

void Place(Icon &icon, void *relative, int relativePoint, float x, float y, float size) {
    void *layout = LayoutOf(icon.tex);
    if (size != icon.size) {
        Object::Virtual<SetSize_t>(layout, Offsets::VTBL_LAYOUT_SET_WIDTH)(layout, size);
        Object::Virtual<SetSize_t>(layout, Offsets::VTBL_LAYOUT_SET_HEIGHT)(layout, size);
        icon.size = size;
    }
    reinterpret_cast<SetPoint_t>(Offsets::FUN_LAYOUT_SET_POINT)(layout, nullptr, Offsets::FRAMEPOINT_BOTTOM,
                                                                LayoutOf(relative), relativePoint, x, y, 1);
}

void Show(Icon &icon, uint64_t guid, void *worldFrame) {
    if (guid != icon.guid) {
        icon.guid = guid;
        icon.pop = 0.0f;
    }
    void *object = guid != 0 ? Object::ByGuid(guid, kTypeMask) : nullptr;
    char path[sizeof icon.path];
    if (object == nullptr || !Cursor::Hover::ImagePath(object, CVar::Int(g_lowPriority) != 0, path, sizeof path)) {
        Hide(icon);
        return;
    }
    if (icon.tex == nullptr && (icon.tex = CreateTexture(worldFrame)) == nullptr)
        return;

    const int type = Object::TypeId(object);
    const bool isUnit = type == Offsets::OBJECT_TYPE_UNIT || type == Offsets::OBJECT_TYPE_PLAYER;
    void *plate = isUnit ? Object::Read<void *>(object, Offsets::OFF_UNIT_NAMEPLATE) : nullptr;
    if (plate != nullptr) {
        icon.pop = 0.0f;
        const int size = CVar::Int(g_plateSize);
        if (size <= 0) {
            SetShown(icon, false);
            return;
        }
        Place(icon, plate, Offsets::FRAMEPOINT_TOP, 0.0f, 0.0f, ToDdc(static_cast<float>(size)));
    } else {
        float point[3], namePos[3], screen[3];
        if (!WorldPoint(object, guid, point, namePos) ||
            !reinterpret_cast<ScreenCoords_t>(Offsets::FUN_WORLDFRAME_GET_SCREEN_COORDS)(worldFrame, point, screen,
                                                                                         nullptr)) {
            Hide(icon);
            return;
        }
        Place(icon, worldFrame, Offsets::FRAMEPOINT_BOTTOMLEFT, screen[0], screen[1],
              ToDdc(WorldSize(worldFrame, namePos) * Pop(icon)));
    }
    if (std::strcmp(path, icon.path) != 0) {
        reinterpret_cast<SetTextureFile_t>(Offsets::FUN_SIMPLETEXTURE_SET_TEXTURE_FILE)(
            icon.tex, path, 0, 0, Object::ReadGlobal<int>(Offsets::VAR_TEXTURE_FILTER_DEFAULT), 0);
        std::memcpy(icon.path, path, sizeof icon.path);
    }
    SetShown(icon, true);
}

void Forget() {
    for (Icon &icon : g_icons)
        icon = {};
}

void OnFrameTick() {
    const uint32_t now = reinterpret_cast<AsyncTimeMs_t>(Offsets::FUN_OS_GET_ASYNC_TIME_MS)();
    g_elapsed = g_lastMs != 0 ? static_cast<float>(now - g_lastMs) / 1000.0f : 0.0f;
    g_lastMs = now;
    if (g_enemy == nullptr)
        return;

    void *worldFrame = Object::ReadGlobal<void *>(Offsets::VAR_WORLD_FRAME);
    if (worldFrame != g_parent) {
        g_parent = worldFrame;
        Forget();
    }
    if (worldFrame == nullptr)
        return;
    uint64_t guids[kIcons] = {};
    if (Object::InWorld() && Object::ReadGlobal<int>(Offsets::VAR_UI_VISIBLE) != 0) {
        if (CVar::Int(g_enemy) != 0 && SoftUnit::Enabled(SoftUnit::Side::Enemy))
            guids[0] = SoftUnit::Get(SoftUnit::Side::Enemy);
        if (CVar::Int(g_friend) != 0 && SoftUnit::Enabled(SoftUnit::Side::Friend))
            guids[1] = SoftUnit::Get(SoftUnit::Side::Friend);
        if (CVar::Int(g_interact) != 0)
            guids[2] = SoftInteract::Get();
    }
    // One icon per object, in the order enemy, friend, interact.
    for (int i = 1; i < kIcons; ++i)
        for (int j = 0; j < i; ++j)
            if (guids[i] == guids[j])
                guids[i] = 0;
    for (int i = 0; i < kIcons; ++i)
        Show(g_icons[i], guids[i], worldFrame);
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};

// Before /reload tears the interface down: hide the icons and drop their
// anchors (a plate's among them) while their world frame is still alive, and
// let the next one get textures of its own.
void PrepareForReload() {
    if (g_parent != nullptr && g_parent == Object::ReadGlobal<void *>(Offsets::VAR_WORLD_FRAME))
        for (Icon &icon : g_icons)
            if (icon.tex != nullptr) {
                SetShown(icon, false);
                reinterpret_cast<ClearAllPoints_t>(Offsets::FUN_LAYOUT_CLEAR_ALL_POINTS)(LayoutOf(icon.tex));
            }
    g_parent = nullptr;
    Forget();
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

// 3.80.2's registrations: names, defaults and help (the Worldtext cvars have
// none).
void Register() {
    g_enemy = CVar::Register("SoftTargetIconEnemy", "Show icon for soft enemy target", "0");
    g_friend = CVar::Register("SoftTargetIconFriend", "Show icon for soft friend target", "0");
    g_interact = CVar::Register("SoftTargetIconInteract", "Show icon for soft interact target", "1");
    CVar::Register("SoftTargetIconGameObject",
                   "Show icon for sot interact game objects (interactable objects you cannot normally target)", "0");
    g_lowPriority = CVar::Register(
        "SoftTargetLowPriorityIcons",
        "Show interact icons even when there is other visual indicators, such as quest or loot effects", "0");
    g_plateSize = CVar::Register("SoftTargetNameplateSize", "Size of soft target icon on nameplate (0 to disable)", "19");
    g_worldSize = CVar::Register("SoftTargetWorldtextSize", "", "32");
    g_nearScale = CVar::Register("SoftTargetWorldtextNearScale", "", "1");
    g_nearDist = CVar::Register("SoftTargetWorldtextNearDist", "", "4");
    g_farDist = CVar::Register("SoftTargetWorldtextFarDist", "", "40");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Target::SoftTargetIcon
