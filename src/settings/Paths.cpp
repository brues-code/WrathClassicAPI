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

// See `Paths.h`. The three names are the globals the engine's SavedVariables
// loader (FUN_005F80B0) builds its paths from (see Offsets::VAR_ACCOUNT_NAME).

#include "settings/Paths.h"

#include "Offsets.h"

#include <cstdint>

namespace Settings::Paths {

namespace {

using NameGetter_t = const char *(__cdecl *)();

std::string FromGetter(uintptr_t getter) {
    const char *name = reinterpret_cast<NameGetter_t>(getter)();
    return name != nullptr ? name : "";
}

} // namespace

std::string AccountName() {
    return reinterpret_cast<const char *>(static_cast<uintptr_t>(Offsets::VAR_ACCOUNT_NAME));
}

std::string RealmName() { return FromGetter(Offsets::FUN_GET_REALM_NAME); }

std::string CharacterName() { return FromGetter(Offsets::FUN_GET_LOGIN_ACCOUNT_NAME); }

std::string AccountFile(const char *leaf) {
    const std::string account = AccountName();
    if (account.empty())
        return {};
    return "WTF\\Account\\" + account + "\\" + leaf;
}

} // namespace Settings::Paths
