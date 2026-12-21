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

// The nameplateUseClassColorForFriendlyPlayerUnitNames cvar, as 3.80.2 has
// it (registered at 0x140196570: a bool, default 0, the help text below): a
// friendly player's nameplate shows the name in the player's class colour.
// 3.80.2's plate (Blizzard_NamePlateUnitFrame UpdateNameClassColor, then
// CompactUnitFrame_UpdateName) takes the unit for a friendly player when
// UnitIsPlayer(unit) and UnitIsFriend("player", unit), unless the unit is in
// the player's party and the player can attack it, and asks again when the
// unit's faction or the cvar changes. The class colour takes the place of
// the name's plain colour; the mouseover colour still comes first, and a
// class with no colour shows white.
//
// 3.3.5 draws the plate's name itself: white, yellow while the plate holds
// the mouse focus, red while it shows damage feedback. Here a friendly
// player's white becomes the class colour at each place the engine writes
// white (Offsets::FUN_REGION_SET_VERTEX_COLOR's notes):
//   - UpdateColorDisplay, which ends Initialize and runs again whenever the
//     unit's reaction can change: after it, a plate that shows the plain
//     colour takes the colour again, so a duel turns the name back to white;
//   - OnLoseFocus, after its white;
//   - the end of the damage feedback, whose white goes through a helper that
//     nothing else calls;
// and a change of the cvar colours every shown plate again. 3.80.2 takes the
// class colour from RAID_CLASS_COLORS; here it is the engine's own table,
// the one its plates colour a hostile player's health bar with.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "nameplate/Plates.h"
#include "object/Object.h"
#include "unit/Player.h"

#include <cstdint>
#include <cstdlib>

namespace NamePlate::NameColor {

namespace {

constexpr uint32_t kWhite = 0xFFFFFFFF; // CImVector, BGRA

bool g_on = false;

using UnitPair_t = bool(__thiscall *)(void *unit, void *other);
using GuidTest_t = int(__cdecl *)(const uint64_t *guid);
using SetVertexColor_t = void(__thiscall *)(void *region, const uint32_t *color);

// 3.80.2's friendly player: UnitIsFriend("player", unit) is the player's
// IsFriendly, or the unit is in the player's group; a party member the
// player can attack is not one.
bool IsFriendlyPlayer(void *unit) {
    void *player = Unit::LocalPlayer();
    if (player == nullptr || Object::TypeId(unit) != Offsets::OBJECT_TYPE_PLAYER)
        return false;
    const uint64_t guid = Object::Guid(unit);
    const bool friendly = reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_IS_FRIENDLY)(player, unit) ||
                          reinterpret_cast<GuidTest_t>(Offsets::FUN_GAMEUI_IS_RAID_MEMBER_OR_PET)(&guid) != 0;
    return friendly && !(reinterpret_cast<GuidTest_t>(Offsets::FUN_PARTY_IS_MEMBER)(&guid) != 0 &&
                         reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_CAN_ATTACK)(player, unit));
}

// The name's plain colour: a friendly player's class colour while the cvar
// is on, else white.
uint32_t PlainColor(void *unit) {
    if (!g_on || unit == nullptr || !IsFriendlyPlayer(unit))
        return kWhite;
    const uint8_t *fields = Object::UnitFields(unit);
    if (fields == nullptr)
        return kWhite;
    const uint8_t classID = fields[Offsets::OFF_UNIT_DESCRIPTOR_CLASS_BYTE];
    if (classID >= Offsets::NAMEPLATE_CLASS_COLOR_COUNT)
        return kWhite;
    const uint32_t color =
        Object::ReadGlobal<uint32_t>(Offsets::VAR_NAMEPLATE_CLASS_COLORS + classID * sizeof(uint32_t));
    return (color & 0x00FFFFFF) != 0 ? color : kWhite; // black: no class
}

void *NameText(const void *plate) { return Object::Read<void *>(plate, Offsets::OFF_NAMEPLATE_NAME_TEXT); }

void *UnitOf(const void *plate) {
    return Object::ByGuid(Object::Read<uint64_t>(plate, Offsets::OFF_NAMEPLATE_GUID), Offsets::OBJ_FLAGS_UNIT);
}

bool InFeedback(const void *plate) { return Object::Read<int32_t>(plate, Offsets::OFF_NAMEPLATE_FEEDBACK_MS) > 0; }

// Whether the plate's name shows its plain colour: no damage feedback and
// not the mouse focus.
bool ShowsPlain(const void *plate) {
    return !InFeedback(plate) && Object::ReadGlobal<const void *>(Offsets::VAR_NAMEPLATE_FOCUS) != plate;
}

void WritePlain(const void *plate, void *unit) {
    const uint32_t color = PlainColor(unit);
    reinterpret_cast<SetVertexColor_t>(Offsets::FUN_REGION_SET_VERTEX_COLOR)(NameText(plate), &color);
}

using UpdateColorDisplay_t = void(__fastcall *)(void *plate, void *edx, void *unit);
UpdateColorDisplay_t g_colorOriginal = nullptr;

void __fastcall UpdateColorDisplay_h(void *plate, void *edx, void *unit) {
    g_colorOriginal(plate, edx, unit);
    if (g_on && ShowsPlain(plate))
        WritePlain(plate, unit);
}

using OnLoseFocus_t = void(__fastcall *)(void *plate, void *edx);
OnLoseFocus_t g_loseFocusOriginal = nullptr;

void __fastcall OnLoseFocus_h(void *plate, void *edx) {
    g_loseFocusOriginal(plate, edx);
    if (g_on && !InFeedback(plate))
        WritePlain(plate, UnitOf(plate));
}

using SetNameRgba_t = void(__fastcall *)(void *text, void *edx, float r, float g, float b, float a);
SetNameRgba_t g_rgbaOriginal = nullptr;

void __fastcall SetNameRgba_h(void *text, void *edx, float r, float g, float b, float a) {
    if (g_on && r == 1.0f && g == 1.0f && b == 1.0f) {
        const void *plate = Object::Read<const void *>(text, Offsets::OFF_FRAME_PARENT);
        if (plate != nullptr && NameText(plate) == text) {
            WritePlain(plate, UnitOf(plate));
            return;
        }
    }
    g_rgbaOriginal(text, edx, r, g, b, a);
}

const Game::HookAutoRegister _colorHook{Offsets::FUN_NAMEPLATE_UPDATE_COLOR_DISPLAY,
                                        reinterpret_cast<void *>(&UpdateColorDisplay_h),
                                        reinterpret_cast<void **>(&g_colorOriginal)};
const Game::HookAutoRegister _loseFocusHook{Offsets::FUN_NAMEPLATE_ON_LOSE_FOCUS,
                                            reinterpret_cast<void *>(&OnLoseFocus_h),
                                            reinterpret_cast<void **>(&g_loseFocusOriginal)};
const Game::HookAutoRegister _rgbaHook{Offsets::FUN_NAMEPLATE_SET_NAME_RGBA, reinterpret_cast<void *>(&SetNameRgba_h),
                                       reinterpret_cast<void **>(&g_rgbaOriginal)};

bool __cdecl OnChange(CVar::Handle, const char *, const char *value, void *) {
    g_on = value != nullptr && std::atoi(value) != 0;
    ForEachShown([](const uint8_t *plate, uint64_t guid) {
        if (ShowsPlain(plate))
            WritePlain(plate, Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT));
    });
    return true;
}

void Register() {
    CVar::Register("nameplateUseClassColorForFriendlyPlayerUnitNames",
                   "Used to display the class color in friendly player unit nameplate names.", "0", &OnChange);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::NameColor
