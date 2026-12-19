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

// The special bar events 3.80.2 adds (WowClassicGM-China.exe 3.80.2.69496),
// fired from the 3.3.5 functions that do the same work:
//
//   UPDATE_POSSESS_BAR        when the possess spell changes: 3.80.2's
//                             SetPossessedSpell (FUN_141739670), here
//                             CGPetInfo::SetPossessedSpell, after its own
//                             UPDATE_BONUS_ACTIONBAR.
//   UPDATE_VEHICLE_ACTIONBAR  every time the vehicle and possess bar is
//                             updated: FUN_141739bb0, here
//                             CGPetInfo::UpdatePetTempBar, after its own
//                             PET_BAR_UPDATE.
//   UPDATE_EXTRA_ACTIONBAR, UPDATE_OVERRIDE_ACTIONBAR
//                             when the player's override spell set changes:
//                             FUN_14175e280 queues both, and they fire once
//                             at the end of the frame. Here after
//                             CGActionBar::UpdateOverrideSpellBar finds a new
//                             set ID.
//
// 3.80.2 fires the first two only in the world; all four wait for it here
// (VAR_IN_WORLD), the override pair until the first frame in the world.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "tick/FrameTick.h"
#include "unit/Player.h"

#include <cstdint>

namespace Action::BarEvents {

namespace {

constexpr const char *kPossessBar = "UPDATE_POSSESS_BAR";
constexpr const char *kVehicleBar = "UPDATE_VEHICLE_ACTIONBAR";
constexpr const char *kExtraBar = "UPDATE_EXTRA_ACTIONBAR";
constexpr const char *kOverrideBar = "UPDATE_OVERRIDE_ACTIONBAR";

const Event::Custom::AutoReserve _possess{kPossessBar};
const Event::Custom::AutoReserve _vehicle{kVehicleBar};
const Event::Custom::AutoReserve _extra{kExtraBar};
const Event::Custom::AutoReserve _override{kOverrideBar};

bool InWorld() {
    return *reinterpret_cast<const volatile uint8_t *>(static_cast<uintptr_t>(Offsets::VAR_IN_WORLD)) != 0;
}

void Fire(const char *name) {
    if (InWorld())
        Event::Custom::Fire(Event::Custom::Lookup(name), "");
}

// The player's override spell set ID, 0 with no player.
int OverrideSetID() {
    const auto *player = static_cast<const uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return 0;
    const auto *data = *reinterpret_cast<const uint8_t *const *>(player + Offsets::OFF_CGPLAYER_INFO);
    return data != nullptr ? *reinterpret_cast<const int16_t *>(data + Offsets::OFF_PLAYER_DATA_OVERRIDE_SPELLS_ID)
                           : 0;
}

int g_overrideSetID = 0;
bool g_overridePending = false;

using SetPossessedSpell_t = void(__cdecl *)(int spellID);
SetPossessedSpell_t SetPossessedSpell_o = nullptr;
void __cdecl SetPossessedSpell_h(int spellID) {
    const int previous = *reinterpret_cast<const int *>(static_cast<uintptr_t>(Offsets::VAR_PET_POSSESS_SPELL));
    SetPossessedSpell_o(spellID);
    if (previous != spellID)
        Fire(kPossessBar);
}

using Update_t = void(__cdecl *)();
Update_t UpdatePetTempBar_o = nullptr;
void __cdecl UpdatePetTempBar_h() {
    UpdatePetTempBar_o();
    Fire(kVehicleBar);
}

Update_t UpdateOverrideSpellBar_o = nullptr;
void __cdecl UpdateOverrideSpellBar_h() {
    UpdateOverrideSpellBar_o();
    const int id = OverrideSetID();
    if (id != g_overrideSetID) {
        g_overrideSetID = id;
        g_overridePending = true;
    }
}

void OnFrame() {
    if (!g_overridePending || !InWorld())
        return;
    g_overridePending = false;
    Fire(kExtraBar);
    Fire(kOverrideBar);
}

const Game::HookAutoRegister _hookPossess{Offsets::FUN_PETINFO_SET_POSSESSED_SPELL,
                                          reinterpret_cast<void *>(&SetPossessedSpell_h),
                                          reinterpret_cast<void **>(&SetPossessedSpell_o)};
const Game::HookAutoRegister _hookPetTempBar{Offsets::FUN_PETINFO_UPDATE_PET_TEMP_BAR,
                                             reinterpret_cast<void *>(&UpdatePetTempBar_h),
                                             reinterpret_cast<void **>(&UpdatePetTempBar_o)};
const Game::HookAutoRegister _hookOverride{Offsets::FUN_ACTIONBAR_UPDATE_OVERRIDE_SPELL_BAR,
                                           reinterpret_cast<void *>(&UpdateOverrideSpellBar_h),
                                           reinterpret_cast<void **>(&UpdateOverrideSpellBar_o)};
const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

} // namespace

} // namespace Action::BarEvents
