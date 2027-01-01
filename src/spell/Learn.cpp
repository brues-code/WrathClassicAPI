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

// `LEARNED_SPELL_IN_SKILL_LINE(spellID, skillLineIndex, isGuildPerkSpell)` —
// as the 3.80.2 client fires it. Ported from ClassicAPI's src/spell/Learn.cpp.
//
// 3.80.2 fires it from its spellbook's add-spell step (0x141746B30) when a
// notified spell gets a new spellbook slot: the spell, the 1-based tab that
// holds it, and whether it is a guild perk (a table this client does not
// have, so false). 3.3.5's CGSpellBook::AddKnownSpell fires
// LEARNED_SPELL_IN_TAB(tab) at that point, with the same tab; so the event
// follows it, with the spell that call is adding. The spells restored at
// login are not notified, so they fire neither.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"

#include <cstdarg>

namespace Spell::Learn {

namespace {

constexpr const char *kName = "LEARNED_SPELL_IN_SKILL_LINE";
const Event::Custom::AutoReserve _reserve{kName};

int g_adding = 0; // the spell AddKnownSpell is adding, 0 outside it

using AddKnownSpell_t = void(__cdecl *)(int spellID, int notify, int replaceSpellID);
AddKnownSpell_t g_original = nullptr;

void __cdecl AddKnownSpell_h(int spellID, int notify, int replaceSpellID) {
    const int outer = g_adding;
    g_adding = spellID;
    g_original(spellID, notify, replaceSpellID);
    g_adding = outer;
}

void AfterLearnedSpellInTab(const char *, va_list args) {
    if (g_adding == 0)
        return;
    const int tab = va_arg(args, int);
    Event::Custom::Fire(Event::Custom::Lookup(kName), "%d%d%b", g_adding, tab, 0);
}

const Game::HookAutoRegister _hook{Offsets::FUN_SPELLBOOK_ADD_KNOWN_SPELL,
                                   reinterpret_cast<void *>(&AddKnownSpell_h),
                                   reinterpret_cast<void **>(&g_original)};
const Event::SignalHook::AutoObserveAfter _learned{Offsets::EVENT_LEARNED_SPELL_IN_TAB,
                                                   &AfterLearnedSpellInTab};

} // namespace

} // namespace Spell::Learn
