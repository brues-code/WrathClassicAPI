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

#include "spell/Cast.h"

#include "spell/Lookup.h"
#include "time/Clock.h"

namespace Spell::Cast {

bool Reported(const void *unit, const Slot &slot, uint8_t *record) {
    return Spell::Lookup::CopyRecord(Field(unit, slot.spellID), record) &&
           static_cast<int32_t>(Time::Clock::NowMs() - Field(unit, slot.endMs)) < 0;
}

} // namespace Spell::Cast
