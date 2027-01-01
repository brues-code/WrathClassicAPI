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

// `PLAYER_LEVEL_CHANGED(oldLevel, newLevel, real)` — a change of the player's
// UNIT_FIELD_LEVEL. Ported from ClassicAPI's src/unit/LevelChanged.cpp.
//
// 3.80.2 fires it from the player's level-field watcher (0x141427880, reached
// from 0x1414B9730 for the active player only), with the level it had before.
// 3.3.5's watcher for that field is UnitFieldChangedHandler (0x0060C240),
// which fires UNIT_LEVEL for each of the unit's tokens; the player always has
// "player". So after each UNIT_LEVEL the player's level is compared with the
// one last seen: taken at each PLAYER_ENTERING_WORLD (a new character may be
// in the world) and after each change. PLAYER_LEVEL_UP, from the level-up
// message, comes before the field changes, so it fires first, as in 3.80.2.
//
// `real` is 3.80.2's false for a level that only scales; this client has no
// such level, so it is always true.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"
#include "object/Object.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cstdarg>
#include <cstdint>

namespace Unit::LevelChanged {

namespace {

constexpr const char *kName = "PLAYER_LEVEL_CHANGED";
const Event::Custom::AutoReserve _reserve{kName};

int g_level = 0; // the player's level as last seen; 0 for none

int PlayerLevel() {
    const uint8_t *fields = Unit::Descriptor(Unit::LocalPlayer());
    return fields != nullptr ? Object::Read<int32_t>(fields, Offsets::OFF_UNIT_FIELD_LEVEL) : 0;
}

void OnEnteringWorld() { g_level = PlayerLevel(); }

void AfterUnitLevel(const char *, va_list) {
    const int level = PlayerLevel();
    const int old = g_level;
    g_level = level;
    if (old == 0 || level == 0 || level == old)
        return;
    Event::Custom::Fire(Event::Custom::Lookup(kName), "%d%d%b", old, level, 1);
}

const Event::SignalHook::AutoObserve _enteringWorld{Offsets::EVENT_PLAYER_ENTERING_WORLD,
                                                    &OnEnteringWorld};
const Event::SignalHook::AutoObserveAfter _unitLevel{Offsets::EVENT_UNIT_LEVEL, &AfterUnitLevel};

} // namespace

} // namespace Unit::LevelChanged
