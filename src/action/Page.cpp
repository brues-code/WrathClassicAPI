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

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "lua/Arg.h"
#include "spell/Lookup.h"

#include <cstdint>

namespace Action::Page {

namespace {

uint32_t Read(uintptr_t address) { return *reinterpret_cast<const uint32_t *>(address); }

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
    Game::Lua::PushNumber(L, static_cast<double>(static_cast<int32_t>(Read(Offsets::VAR_ACTIONBAR_BONUS_BAR_OFFSET))));
    return 1;
}

int __cdecl Script_HasBonusActionBar(void *L) {
    Game::Lua::PushBool(L, Read(Offsets::VAR_ACTIONBAR_BONUS_BAR_OFFSET) != 0);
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
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Action::Page
