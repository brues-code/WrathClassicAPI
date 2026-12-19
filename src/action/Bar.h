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

#include "Offsets.h"

#include <cstdint>

namespace Action::Bar {

// Whether the action bar shows the temporary page for `page`, one of
// Offsets::ACTIONBAR_TEMP_PAGE_* (CGActionBar::m_tempPageActiveFlags).
inline bool TempPageShown(uint32_t page) {
    return (*reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_ACTIONBAR_TEMP_PAGES)) & page) != 0;
}

// CGActionBar's bonus bar offset: 0 none, 1..4 a stance or form bar, 5 the
// temporary page.
inline int BonusBarOffset() {
    return *reinterpret_cast<const int32_t *>(static_cast<uintptr_t>(Offsets::VAR_ACTIONBAR_BONUS_BAR_OFFSET));
}

} // namespace Action::Bar
