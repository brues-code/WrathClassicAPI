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

// The nameplateMaxDistance cvar, as 3.80.2 has it (registered at
// 0x1401973c0, read through FUN_1419b7050): the farthest, in yards, that a
// unit shows a nameplate, clamped to 0..1000. Its default and help text are
// 3.80.2's for this client: 41, "The max distance to show nameplates."
//
// 3.3.5's ShouldShowNamePlate compares the unit's squared distance from the
// camera's target with VAR_NAMEPLATE_MAX_DISTANCE_SQ (41 yards), and skips the
// test on arena maps. The cvar's change callback writes its square there;
// registration runs the saved value through it.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"

#include <algorithm>
#include <cstdlib>

namespace NamePlate::Distance {

namespace {

bool __cdecl OnChange(CVar::Handle, const char *, const char *value, void *) {
    const float yards = std::clamp(static_cast<float>(std::atof(value)), 0.0f, 1000.0f);
    *reinterpret_cast<float *>(static_cast<uintptr_t>(Offsets::VAR_NAMEPLATE_MAX_DISTANCE_SQ)) = yards * yards;
    return true;
}

void Register() {
    CVar::Register("nameplateMaxDistance", "The max distance to show nameplates.", "41", &OnChange);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::Distance
