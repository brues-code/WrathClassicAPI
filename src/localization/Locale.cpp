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

#include "localization/Locale.h"

#include "Offsets.h"

#include <cstdint>

namespace Localization::Locale {

const char *Client() {
    const uint32_t index = *reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_LOCALE_INDEX));
    const char *const *table =
        reinterpret_cast<const char *const *>(static_cast<uintptr_t>(Offsets::VAR_LOCALE_NAME_TABLE));
    const char *name = table[index];
    return name != nullptr ? name : "enUS";
}

} // namespace Localization::Locale
