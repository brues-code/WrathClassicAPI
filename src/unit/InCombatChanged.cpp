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

// `PLAYER_IN_COMBAT_CHANGED(inCombat)` — a change of
// UnitAffectingCombat("player"), as the 3.80.2 client fires it. Ported from
// ClassicAPI's src/unit/InCombatChanged.cpp.
//
// 3.80.2 fires it from its CGGameUI::SetRegenEnabled (0x14169CB10), next to
// the regen events: entering combat, PLAYER_REGEN_DISABLED and then
// PLAYER_IN_COMBAT_CHANGED(true); leaving it, PLAYER_IN_COMBAT_CHANGED(false)
// and then PLAYER_REGEN_ENABLED. 3.3.5 fires the regen events at the same
// moments (see EVENT_PLAYER_REGEN_DISABLED), so the event rides on them in
// that order: after the handlers of DISABLED, before those of ENABLED.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"

#include <cstdarg>

namespace Unit::InCombatChanged {

namespace {

constexpr const char *kName = "PLAYER_IN_COMBAT_CHANGED";
const Event::Custom::AutoReserve _reserve{kName};

void Fire(bool inCombat) { Event::Custom::Fire(Event::Custom::Lookup(kName), "%b", inCombat ? 1 : 0); }

void AfterRegenDisabled(const char *, va_list) { Fire(true); }
void OnRegenEnabled() { Fire(false); }

const Event::SignalHook::AutoObserveAfter _disabled{Offsets::EVENT_PLAYER_REGEN_DISABLED,
                                                    &AfterRegenDisabled};
const Event::SignalHook::AutoObserve _enabled{Offsets::EVENT_PLAYER_REGEN_ENABLED, &OnRegenEnabled};

} // namespace

} // namespace Unit::InCombatChanged
