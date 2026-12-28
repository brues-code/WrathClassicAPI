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

// GameTooltip:AddSpellByID(spellID [, isPet [, showSubtext]]), as 3.80.2 has it
// (WowClassicGM-China.exe FUN_141B3FF30):
//   - The ID must be a number (lua_isnumber) of at least 0, read as x64
//     lua_tointeger reads it, else "Invalid spell ID in %s:SetSpellByID" (the
//     tooltip's name): 3.80.2 raises SetSpellByID's message.
//   - isPet and showSubtext are lua_toboolean.
//   - Any spell, known or not: there is no spellbook check.
//   - The cooldown passed to the builder is the time left when the spell's
//     cooldown (the pet's, with isPet) is enabled, started and has a
//     duration, else 0.
//   - It returns the builder's result as a boolean: whether it added a line
//     that changes over time (the cooldown left).
//
// The tooltip is the engine's own: CGTooltip::SetSpell (FUN_TOOLTIP_SET_SPELL)
// in append mode, as Script SetSpellByID (0x00625B90) calls it otherwise. The
// spell's lines go below what the tooltip shows, headed by the spell's name
// (and its rank with showSubtext); the tooltip's spell stays the one it had.

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "time/Clock.h"
#include "tooltip/Methods.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <iterator>

namespace Tooltip::AddSpell {

namespace {

using SetSpell_t = int(__thiscall *)(void *tooltip, int spellID, int brief, uint32_t cooldown, int isPet,
                                     int showRank, int isInspect, int useRank, const void *talent,
                                     void *talentGroup, int append, int usePreview, int spellRank, int rank,
                                     int maxRank, int showLearn);
using GetSpellCooldown_t = bool(__cdecl *)(int spellID, int petSpell, uint32_t *duration, uint32_t *start,
                                           uint32_t *enable);

// The ms left on the spell's cooldown, as Script SetSpellByID computes it.
uint32_t CooldownLeft(int spellID, bool isPet) {
    uint32_t duration = 0;
    uint32_t start = 0;
    uint32_t enable = 0;
    reinterpret_cast<GetSpellCooldown_t>(Offsets::FUN_SPELL_GET_COOLDOWN)(spellID, isPet ? 1 : 0, &duration,
                                                                         &start, &enable);
    if (enable == 0 || start == 0 || duration == 0)
        return 0;
    return start + duration - Time::Clock::NowMs();
}

int __cdecl Script_AddSpellByID(void *L) {
    void *tooltip = UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_TOOLTIP_OBJECT_TYPE));
    if (tooltip == nullptr)
        return 0;
    int spellID = 0;
    if (Game::Lua::IsNumber(L, 2) == 0 ||
        (spellID = static_cast<int>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 2)))) < 0) {
        Game::Lua::Error(L, "Invalid spell ID in %s:SetSpellByID", UI::FrameObject::DisplayName(tooltip));
        return 0;
    }
    const bool isPet = Game::Lua::ToBoolean(L, 3) != 0;
    const bool showSubtext = Game::Lua::ToBoolean(L, 4) != 0;
    const int result = reinterpret_cast<SetSpell_t>(Offsets::FUN_TOOLTIP_SET_SPELL)(
        tooltip, spellID, 0, CooldownLeft(spellID, isPet), isPet ? 1 : 0, showSubtext ? 1 : 0, 0, 0, nullptr,
        nullptr, 1, 0, -1, -1, 0, 0);
    Game::Lua::PushBool(L, result != 0);
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"AddSpellByID", &Script_AddSpellByID},
};

const Tooltip::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace Tooltip::AddSpell
