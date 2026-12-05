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

#pragma once

#include <cstddef>
#include <cstdint>

namespace Cursor::Hover {

// The world cursor the mouse would show over `object` (a unit, player, game
// object or corpse), worked out without showing it.
struct Verdict {
    uint32_t mode = 0;   // 0: none / the resting cursor; Offsets::CURSOR_MODE_NAMED: `path`
    char path[260] = {}; // the named image, for CURSOR_MODE_NAMED
};
Verdict Classify(void *object);

// What the cursor over `object` says about interacting with it: None (no
// interact cursor — none, Point, Cast or Attack), Out (an Unable form: out of
// reach or not usable now), Now.
enum class Reach { None, Out, Now };
Reach InteractReach(void *object);

// The image file of the cursor the mouse would show over `object`, its Unable
// form included; false for none. The resting pointer counts only with
// `lowPriority` (a unit with nothing to do), and a quest giver's cursors
// never.
bool ImagePath(void *object, bool lowPriority, char *buf, std::size_t size);

} // namespace Cursor::Hover
