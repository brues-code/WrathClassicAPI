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

namespace Localization::Locale {

// The client locale code ("enUS", "deDE", ...), the exact string GetLocale()
// returns, read as Script_GetLocale (0x004DBFD0) reads it: the locale-name
// table indexed by the live locale index. "enUS" if the entry is null.
const char *Client();

} // namespace Localization::Locale
