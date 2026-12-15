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

// `Os::Registry` — values under HKEY_CURRENT_USER (per Windows user).
// Keys and value names are UTF-8; `key` is relative to HKEY_CURRENT_USER,
// for example `Software\WrathClassicAPI\CachedLogins`.

#include <cstdint>
#include <string>

namespace Os::Registry {

// Creates the key when needed.
bool WriteQword(const std::string &key, const std::string &name, uint64_t value);

// False, with `value` 0, when there is no such REG_QWORD value.
bool ReadQword(const std::string &key, const std::string &name, uint64_t &value);

void Delete(const std::string &key, const std::string &name);

} // namespace Os::Registry
