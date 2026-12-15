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

#include "os/Registry.h"

#include "os/Unicode.h"

#include <windows.h>

namespace Os::Registry {

bool WriteQword(const std::string &key, const std::string &name, uint64_t value) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, Unicode::Wide(key).c_str(), Unicode::Wide(name).c_str(),
                           REG_QWORD, &value, sizeof value) == ERROR_SUCCESS;
}

bool ReadQword(const std::string &key, const std::string &name, uint64_t &value) {
    value = 0;
    DWORD size = sizeof value;
    if (RegGetValueW(HKEY_CURRENT_USER, Unicode::Wide(key).c_str(), Unicode::Wide(name).c_str(),
                     RRF_RT_REG_QWORD, nullptr, &value, &size) == ERROR_SUCCESS)
        return true;
    value = 0;
    return false;
}

void Delete(const std::string &key, const std::string &name) {
    RegDeleteKeyValueW(HKEY_CURRENT_USER, Unicode::Wide(key).c_str(), Unicode::Wide(name).c_str());
}

} // namespace Os::Registry
