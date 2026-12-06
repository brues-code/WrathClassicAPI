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

#include <cstdint>

namespace Spell::Classify {

enum Intent : int {
    Neither = 0,
    Helpful = 1,
    Harmful = 2,
};

// The engine's verdict for a copied Spell.dbc record (Spell::Lookup::CopyRecord):
// cast at allies, at enemies, or neither (utility and ground-targeted spells).
Intent IntentOf(const uint8_t *record);

} // namespace Spell::Classify
