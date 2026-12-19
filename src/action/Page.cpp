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

// The action bar page and bonus bar reads of C_ActionBar, as 3.80.2 has them
// (WowClassicGM-China.exe 3.80.2.69496):
//
//   GetActionBarPage()      the page the player chose, 1..6 (FUN_140b1ba70).
//                           Unlike the native global, a temporary page (a
//                           vehicle, possess or form bar) does not make it 1.
//   SetActionBarPage(pageIndex)
//                           FUN_140b1fb40: pageIndex a luaIndex; a page outside
//                           1..6 raises "SetActionBarPage(): invalid action bar
//                           page (got <n>, must be between 1 to 6". 3.80.2
//                           passes 6 alone to that two-number format, so its
//                           message shows the wrong numbers; this one shows
//                           the page given. Then the native ChangeActionBarPage
//                           (0x005A7F60): tainted code in combat is blocked
//                           (CGGameUI::CanPerformAction), and a new page fires
//                           ACTIONBAR_PAGE_CHANGED.
//   GetBonusBarOffset()     CGActionBar's bonus bar offset: 0 none, 1..4 a
//                           stance or form bar, 5 the temporary page.
//   HasBonusActionBar()     the offset is not 0 (FUN_140b1de40: a bonus bar
//                           index is set).
//   IsPossessBarVisible()   the native rule (Script_IsPossessBarVisible
//                           0x005A8820, the same as FUN_140b1f740): you possess
//                           a unit with a spell that does not control a
//                           vehicle.
//   Get*BarIndex()          a bar's 1-based page. 3.80.2 gives the vehicle,
//                           temporary form, override and extra bars pages of
//                           their own (16 to 19); here the first three share
//                           the temporary page, 11. GetBonusBarIndex is the
//                           bonus bar's page, 0 with none (FUN_140b1d280);
//                           GetMultiCastBarIndex 12 in both.
//   HasVehicleActionBar, HasTempShapeshiftActionBar, HasOverrideActionBar
//                           bits 0..2 of 3.80.2's temporary bar word
//                           (DAT_1468cfc48), which 3.3.5 keeps on the same
//                           terms in CGActionBar's temporary page flags.
//   HasExtraActionBar       bit 3: an override set flagged 0x8, which no 3.3.5
//                           OverrideSpellData row is (its flags are 0, 1 or 5),
//                           so false.
//   GetOverrideBarSkin, ShouldOverrideBarShowHealthBar / ManaBar
//                           the active override set's skin column and flag
//                           bits 0x10 / 0x20 (FUN_140b1d660, FUN_140b1fc80,
//                           FUN_140b1fd50). 3.3.5's OverrideSpellData has no
//                           skin column and neither bit: nil, false, false.

#include "Game.h"
#include "Offsets.h"
#include "action/Bar.h"
#include "event/Custom.h"
#include "lua/Arg.h"
#include "spell/Lookup.h"

#include <cstdint>

namespace Action::Page {

namespace {

uint32_t Read(uintptr_t address) { return *reinterpret_cast<const uint32_t *>(address); }

// The 1-based pages of the special bars. The bonus bars are pages 7 to 11
// (6 + the bonus bar offset); the vehicle, possess, form and override bars
// all fill the temporary page, slots 121 to 132; the totem bar is slots 133
// to 144. 3.80.2's own extra bar page (19) has no slots here.
constexpr int kBonusBarBase = 6;
constexpr int kTempPageIndex = 11;
constexpr int kMultiCastBarIndex = 12;
constexpr int kExtraBarIndex = 19;

int __cdecl Script_GetActionBarPage(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(Read(Offsets::VAR_ACTIONBAR_CURRENT_PAGE) + 1));
    return 1;
}

int __cdecl Script_SetActionBarPage(void *L) {
    using CanPerformAction_t = int(__cdecl *)(uint32_t action);
    uint32_t page = 0;
    Game::Lua::Arg::Index(L, 1, "Usage: C_ActionBar.SetActionBarPage(pageIndex)", page);
    if (page >= static_cast<uint32_t>(Offsets::NUM_ACTIONBAR_PAGES))
        return Game::Lua::Error(L, "SetActionBarPage(): invalid action bar page (got %d, must be between 1 to %d",
                                static_cast<int>(page) + 1, static_cast<int>(Offsets::NUM_ACTIONBAR_PAGES));
    if (reinterpret_cast<CanPerformAction_t>(Offsets::FUN_GAMEUI_CAN_PERFORM_ACTION)(
            Offsets::UI_ACTION_ACTION_MANIPULATION) == 0 ||
        page == Read(Offsets::VAR_ACTIONBAR_CURRENT_PAGE))
        return 0;
    *reinterpret_cast<uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_ACTIONBAR_CURRENT_PAGE)) = page;
    Event::Custom::Fire(Offsets::EVENT_ACTIONBAR_PAGE_CHANGED, "");
    return 0;
}

int __cdecl Script_GetBonusBarOffset(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(Bar::BonusBarOffset()));
    return 1;
}

int __cdecl Script_HasBonusActionBar(void *L) {
    Game::Lua::PushBool(L, Bar::BonusBarOffset() != 0);
    return 1;
}

int PushIndex(void *L, int index) {
    Game::Lua::PushNumber(L, static_cast<double>(index));
    return 1;
}

int __cdecl Script_GetBonusBarIndex(void *L) {
    const int offset = Bar::BonusBarOffset();
    return PushIndex(L, offset != 0 ? kBonusBarBase + offset : 0);
}

int __cdecl Script_GetMultiCastBarIndex(void *L) { return PushIndex(L, kMultiCastBarIndex); }
int __cdecl Script_GetVehicleBarIndex(void *L) { return PushIndex(L, kTempPageIndex); }
int __cdecl Script_GetTempShapeshiftBarIndex(void *L) { return PushIndex(L, kTempPageIndex); }
int __cdecl Script_GetOverrideBarIndex(void *L) { return PushIndex(L, kTempPageIndex); }
int __cdecl Script_GetExtraBarIndex(void *L) { return PushIndex(L, kExtraBarIndex); }

int PushTempPage(void *L, uint32_t page) {
    Game::Lua::PushBool(L, Bar::TempPageShown(page));
    return 1;
}

int __cdecl Script_HasVehicleActionBar(void *L) { return PushTempPage(L, Offsets::ACTIONBAR_TEMP_PAGE_PET); }
int __cdecl Script_HasTempShapeshiftActionBar(void *L) {
    return PushTempPage(L, Offsets::ACTIONBAR_TEMP_PAGE_SHAPESHIFT);
}
int __cdecl Script_HasOverrideActionBar(void *L) {
    return PushTempPage(L, Offsets::ACTIONBAR_TEMP_PAGE_OVERRIDE_SPELLS);
}

int PushFalse(void *L) {
    Game::Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_HasExtraActionBar(void *L) { return PushFalse(L); }
int __cdecl Script_ShouldOverrideBarShowHealthBar(void *L) { return PushFalse(L); }
int __cdecl Script_ShouldOverrideBarShowManaBar(void *L) { return PushFalse(L); }

int __cdecl Script_GetOverrideBarSkin(void *L) {
    Game::Lua::PushNil(L);
    return 1;
}

int __cdecl Script_IsPossessBarVisible(void *L) {
    using HasAura_t = bool(__cdecl *)(const uint8_t *record, int aura);
    const uint32_t spellID = Read(Offsets::VAR_PET_POSSESS_SPELL);
    bool visible = false;
    if (spellID != 0) {
        uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE] = {};
        Spell::Lookup::CopyRecord(spellID, record);
        visible = !reinterpret_cast<HasAura_t>(Offsets::FUN_SPELL_RECORD_HAS_AURA)(
            record, Offsets::SPELL_AURA_CONTROL_VEHICLE);
    }
    Game::Lua::PushBool(L, visible);
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetActionBarPage", &Script_GetActionBarPage);
    Game::Lua::RegisterTableFunction("C_ActionBar", "SetActionBarPage", &Script_SetActionBarPage);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetBonusBarOffset", &Script_GetBonusBarOffset);
    Game::Lua::RegisterTableFunction("C_ActionBar", "HasBonusActionBar", &Script_HasBonusActionBar);
    Game::Lua::RegisterTableFunction("C_ActionBar", "IsPossessBarVisible", &Script_IsPossessBarVisible);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetBonusBarIndex", &Script_GetBonusBarIndex);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetMultiCastBarIndex", &Script_GetMultiCastBarIndex);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetVehicleBarIndex", &Script_GetVehicleBarIndex);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetTempShapeshiftBarIndex", &Script_GetTempShapeshiftBarIndex);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetOverrideBarIndex", &Script_GetOverrideBarIndex);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetExtraBarIndex", &Script_GetExtraBarIndex);
    Game::Lua::RegisterTableFunction("C_ActionBar", "HasVehicleActionBar", &Script_HasVehicleActionBar);
    Game::Lua::RegisterTableFunction("C_ActionBar", "HasTempShapeshiftActionBar", &Script_HasTempShapeshiftActionBar);
    Game::Lua::RegisterTableFunction("C_ActionBar", "HasOverrideActionBar", &Script_HasOverrideActionBar);
    Game::Lua::RegisterTableFunction("C_ActionBar", "HasExtraActionBar", &Script_HasExtraActionBar);
    Game::Lua::RegisterTableFunction("C_ActionBar", "GetOverrideBarSkin", &Script_GetOverrideBarSkin);
    Game::Lua::RegisterTableFunction("C_ActionBar", "ShouldOverrideBarShowHealthBar",
                                     &Script_ShouldOverrideBarShowHealthBar);
    Game::Lua::RegisterTableFunction("C_ActionBar", "ShouldOverrideBarShowManaBar", &Script_ShouldOverrideBarShowManaBar);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Action::Page
