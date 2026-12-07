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

// The soft-target circles: `softenemy`, `softfriend` and a `softinteract`
// unit get a soft circle under them. No cvar of their own: they follow
// SoftTargetEnemy / SoftTargetFriend / SoftTargetInteract, and show while the
// interface shows, as the target's circle does.
//
// 3.80.2 draws its soft slots with the target's own circle call
// (FUN_14119d880, ClassicAPI's docs/notes/soft-targeting-3802.md). Retail
// tells them apart: its soft circle is drawn with
// textures/unitselecttexture-full.blp (an even ring over a filled disc, no
// facing tip), smaller, paler and fainter than the target's (ClassicAPI's
// screenshot fits: radius 0.75, the reaction colour halfway to white, 0.55 of
// the alpha). 3.3.5 has no file there; retail's is embedded at
// Textures\UnitSelectTexture-Full.blp (Texture::Builtin). The circle is a
// mirror of CGUnit_C::RenderTargetSelection (0x00725980) with the radius and
// colour changed, and the ring's state binding the retail texture: it reads
// its texture from VAR_SELECTION_TEXTURE each time it runs, so the global
// holds the soft texture for that call only.
//
// It is drawn where the target's is: CGWorldFrame's tracked-object draw
// (0x004F6F90), inside the world render, before the target's own. A soft
// unit that is also the target gets only the target's circle. Units only:
// a game object has no selection circle.
//
// A loose target (Target::Reason: the SoftTargetForce target among them) is
// not a chosen one, so its circle is the soft one too.

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"
#include "target/Reason.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "texture/Load.h"

#include <cstdint>

namespace Target::SoftTargetCircle {

namespace {

using RenderTracked_t = void(__fastcall *)(void *worldFrame);
using GetPosition_t = void(__thiscall *)(void *object, float out[3]);
using SelectionColor_t = void(__thiscall *)(void *object, uint32_t *argb);
using YawMatrix_t = void(__thiscall *)(void *object, float m[16], const float pos[3]);
using CircleState_t = int(__thiscall *)(void *object);
using DrawDecal_t = void(__cdecl *)(const float box[6], const uint32_t *argb, const float m[16], float fade,
                                    uint32_t flags, int stage, float arg);
using Device_t = void(__thiscall *)(void *device);

constexpr const char *kTexture = "Textures\\UnitSelectTexture-Full.blp";
constexpr float kScale = 0.75f;

RenderTracked_t g_original = nullptr;

// The soft circle's texture, loaded on the first draw with the ring's filter
// (linear, clamped) and kept: one reference for the DLL's life.
void *g_texture = nullptr;
bool g_textureTried = false;

// The reaction colour halfway to white, at 0.55 of its alpha (140 of 255).
uint32_t SoftColor(uint32_t argb) {
    uint32_t out = (argb >> 24) * 140 / 255 << 24;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t c = argb >> shift & 0xFF;
        out |= (c + (0xFF - c) / 2) << shift;
    }
    return out;
}

// 0x00725999-0x00725A8F with the radius scaled, the soft colour and the soft
// texture.
void DrawSoftCircle(void *unit) {
    if (!g_textureTried) {
        g_textureTried = true;
        g_texture = Texture::LoadFile(kTexture);
    }
    if (g_texture == nullptr)
        return;

    float pos[3];
    reinterpret_cast<GetPosition_t>(Offsets::FUN_CGOBJECT_GET_POSITION)(unit, pos);
    const float r = kScale * Object::Read<float>(unit, Offsets::OFF_UNIT_SELECTION_RADIUS);
    const float box[6] = {pos[0] - r, pos[1] - r, pos[2] - r, pos[0] + r, pos[1] + r, pos[2] + r};

    uint32_t argb = 0;
    Object::Virtual<SelectionColor_t>(unit, Offsets::OFF_CGOBJECT_VTBL_SELECTION_COLOR)(unit, &argb);
    argb = SoftColor(argb);

    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    reinterpret_cast<YawMatrix_t>(Offsets::FUN_CGOBJECT_YAW_MATRIX)(unit, m, pos);

    void *device = Object::ReadGlobal<void *>(Offsets::VAR_GX_DEVICE);
    reinterpret_cast<Device_t>(Offsets::FUN_GX_PUSH)(device);
    void **ring = reinterpret_cast<void **>(Offsets::VAR_SELECTION_TEXTURE);
    void *stock = *ring;
    *ring = g_texture;
    const int ready = reinterpret_cast<CircleState_t>(Offsets::FUN_SELECTION_CIRCLE_STATE)(unit);
    *ring = stock;
    if (ready != 0)
        reinterpret_cast<DrawDecal_t>(Offsets::FUN_DRAW_DECAL)(box, &argb, m, 0.5f, Offsets::DECAL_SELECTION_FLAGS, 1,
                                                               0.4f);
    reinterpret_cast<Device_t>(Offsets::FUN_GX_POP)(device);
}

// A side that is off can still hold the target (SoftTargetMatchLocked), and
// keeps it until the next rebuild once the target is cleared: the circle
// follows the side's cvar, so an off side draws none.
uint64_t CircleUnit(SoftUnit::Side side) { return SoftUnit::Enabled(side) ? SoftUnit::Get(side) : 0; }

void __fastcall RenderTracked_h(void *worldFrame) {
    if (Object::ReadGlobal<int>(Offsets::VAR_UI_VISIBLE) != 0) {
        const uint64_t target = Object::ReadGlobal<uint64_t>(Offsets::VAR_TARGET_GUID);
        const uint64_t soft[3] = {CircleUnit(SoftUnit::Side::Enemy), CircleUnit(SoftUnit::Side::Friend),
                                  SoftInteract::Get()};
        for (int i = 0; i < 3; ++i) {
            const uint64_t guid = soft[i];
            if (guid == 0 || guid == target || (i > 0 && guid == soft[0]) || (i > 1 && guid == soft[1]))
                continue;
            if (void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT))
                DrawSoftCircle(unit);
        }
    }
    g_original(worldFrame);
}

const Game::HookAutoRegister _hook{Offsets::FUN_WORLDFRAME_RENDER_TRACKED, reinterpret_cast<void *>(&RenderTracked_h),
                                   reinterpret_cast<void **>(&g_original)};

using RenderTarget_t = void(__fastcall *)(void *unit, void *edx);
RenderTarget_t g_targetOriginal = nullptr;

void __fastcall RenderTarget_h(void *unit, void *edx) {
    if (Reason::IsLoose()) {
        if (Object::ReadGlobal<int>(Offsets::VAR_UI_VISIBLE) != 0)
            DrawSoftCircle(unit);
    } else {
        g_targetOriginal(unit, edx);
    }
}

const Game::HookAutoRegister _targetHook{Offsets::FUN_UNIT_RENDER_TARGET_SELECTION,
                                         reinterpret_cast<void *>(&RenderTarget_h),
                                         reinterpret_cast<void **>(&g_targetOriginal)};

} // namespace

} // namespace Target::SoftTargetCircle
