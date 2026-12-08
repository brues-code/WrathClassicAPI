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

// `C_NamePlateManager.SetNamePlateHitTestInsets(type, left, right, top,
// bottom)` / `GetNamePlateHitTestInsets(type)` — how far in from each edge a
// nameplate stops taking the cursor, as 3.80.2 keeps it (FUN_140d4c480 /
// FUN_140d4c210):
//   - two entries, by Enum.NamePlateType: 0 for a friendly plate, 1 for an
//     enemy one; any other type reads and writes entry 0;
//   - the insets are UI units times the plate's scale. The cursor is on a
//     plate only inside the plate's rect AND inside it with each edge moved
//     in by its inset (FUN_14194efc0), so a positive inset shrinks the area
//     and a negative one cannot grow it past the plate;
//   - a plate's type is taken when the cursor is tested: 1 for a unit the
//     player can attack, or with no player (FUN_1416273d0);
//   - both entries are 0 again when the UI shuts down, so a /reload clears
//     them.
// A missing or non-number argument raises the usage error at that argument.
//
// 3.3.5 finds the plate under the cursor in CGUnit_C::SetNamePlateFocus,
// which tests each plate's rect with CLayoutFrame::PtInFrameRect. That one
// call is pointed at PlateContains, which adds the inset test when the
// engine's says yes.

#include "Game.h"
#include "Offsets.h"
#include "nameplate/Plates.h"
#include "object/Object.h"
#include "patch/Patch.h"
#include "ui/Units.h"
#include "unit/Player.h"

#include <cstdint>

namespace NamePlate::HitTest {

namespace {

constexpr const char kGetUsage[] =
    "Usage: local left, right, top, bottom = C_NamePlateManager.GetNamePlateHitTestInsets(type)";
constexpr const char kSetUsage[] =
    "Usage: C_NamePlateManager.SetNamePlateHitTestInsets(type, left, right, top, bottom)";

struct Insets {
    float left, right, top, bottom;
};

// By type: 0 friendly, 1 enemy.
Insets g_insets[2] = {};

int TypeIndex(int type) { return type == 1 ? 1 : 0; }

bool IsZero(const Insets &in) {
    return in.left == 0.0f && in.right == 0.0f && in.top == 0.0f && in.bottom == 0.0f;
}

// The plate's type: 0 for a unit the player cannot attack, else 1.
int PlateType(const uint8_t *plate) {
    void *player = Unit::LocalPlayer();
    void *unit = Object::ByGuid(Object::Read<uint64_t>(plate, Offsets::OFF_NAMEPLATE_GUID), Offsets::OBJ_FLAGS_UNIT);
    if (player == nullptr || unit == nullptr)
        return 1;
    using CanAttack_t = bool(__thiscall *)(void *self, void *target);
    return reinterpret_cast<CanAttack_t>(Offsets::FUN_UNIT_CAN_ATTACK)(player, unit) ? 1 : 0;
}

// `point` (DDC x, y) lies inside the plate's rect, each edge moved in by its
// type's insets in UI units times the plate's scale.
bool InsideInsets(const uint8_t *plate, const float *point) {
    const Insets &in = g_insets[PlateType(plate)];
    if (IsZero(in) || !UI::Units::Ready())
        return true;
    // CRect {minY, minX, maxY, maxX}.
    const auto *rect = reinterpret_cast<const float *>(plate + Offsets::OFF_FRAME_RECT);
    const float scale = Object::Read<float>(plate, Offsets::OFF_FRAME_LAYOUT_SCALE);
    const auto inset = [scale](float ui) { return UI::Units::ToLayout(ui) * scale; };
    return point[0] >= rect[1] + inset(in.left) && point[0] <= rect[3] - inset(in.right) &&
           point[1] >= rect[0] + inset(in.bottom) && point[1] <= rect[2] - inset(in.top);
}

// Stands in for SetNamePlateFocus's PtInFrameRect call, with its
// `__thiscall(layout, const C2Vector *)` shape.
int __fastcall PlateContains(void *layout, void * /*edx*/, const float *point) {
    using PtInFrameRect_t = int(__thiscall *)(void *layout, const float *point);
    const int hit = reinterpret_cast<PtInFrameRect_t>(Offsets::FUN_LAYOUT_PT_IN_FRAME_RECT)(layout, point);
    if (hit == 0 || (IsZero(g_insets[0]) && IsZero(g_insets[1])))
        return hit;
    const auto *plate = static_cast<const uint8_t *>(layout) - Offsets::OFF_FRAME_LAYOUT;
    return InsideInsets(plate, point) ? hit : 0;
}

int __cdecl Script_GetNamePlateHitTestInsets(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1, kGetUsage);
    const Insets &in = g_insets[TypeIndex(static_cast<int>(Game::Lua::ToNumber(L, 1)))];
    Game::Lua::PushNumber(L, in.left);
    Game::Lua::PushNumber(L, in.right);
    Game::Lua::PushNumber(L, in.top);
    Game::Lua::PushNumber(L, in.bottom);
    return 4;
}

int __cdecl Script_SetNamePlateHitTestInsets(void *L) {
    for (int arg = 1; arg <= 5; ++arg)
        if (!Game::Lua::IsNumber(L, arg))
            return Game::Lua::ArgError(L, arg, kSetUsage);
    Insets &in = g_insets[TypeIndex(static_cast<int>(Game::Lua::ToNumber(L, 1)))];
    in.left = static_cast<float>(Game::Lua::ToNumber(L, 2));
    in.right = static_cast<float>(Game::Lua::ToNumber(L, 3));
    in.top = static_cast<float>(Game::Lua::ToNumber(L, 4));
    in.bottom = static_cast<float>(Game::Lua::ToNumber(L, 5));
    return 0;
}

void Register() {
    Patch::RedirectCall(Offsets::SITE_NAMEPLATE_FOCUS_HIT_TEST, Offsets::FUN_LAYOUT_PT_IN_FRAME_RECT,
                        reinterpret_cast<const void *>(&PlateContains));
    Game::Lua::RegisterTableFunction("C_NamePlateManager", "GetNamePlateHitTestInsets",
                                     &Script_GetNamePlateHitTestInsets);
    Game::Lua::RegisterTableFunction("C_NamePlateManager", "SetNamePlateHitTestInsets",
                                     &Script_SetNamePlateHitTestInsets);
}

void ClearOnReload() {
    for (Insets &in : g_insets)
        in = {};
}

const Game::ModuleAutoRegister _autoreg{&Register};
const Game::ReloadAutoRegister _reload{&ClearOnReload};

} // namespace

} // namespace NamePlate::HitTest
