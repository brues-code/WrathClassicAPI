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

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// The cached login credentials (ported from ClassicAPI's src/login/Vault), in
// the Windows Credential Manager (Os::Credential). Each entry is one account
// on one realmlist:
//
//     target  WrathClassicAPI/SRP6/<realmList>/<ACCOUNT>
//     secret  SHA1(ACCOUNT ":" PASSWORD), the 20 bytes the engine's
//             SRP6_Client::BeginAuthentication stores at
//             OFF_SRP6_CLIENT_CREDENTIALS_HASH
//
// The password itself is never stored. The hash logs in to that realmlist's
// auth server (it is all SRP6 needs) but it is not the password.
//
// The time of each account's last login is kept apart from the credential, so
// a login never rewrites the secret: a REG_QWORD of Unix seconds named
// `<realmList>/<ACCOUNT>` under HKCU\Software\WrathClassicAPI\CachedLogins
// (Os::Registry, the same per-Windows-user scope as the credential).
//
// `realm` is the realmList CVar (the address, not the realm name), and
// `account` is upper-case, as the engine hashes it.
namespace Login::Vault {

using Hash = std::array<uint8_t, Offsets::SRP6_CREDENTIALS_HASH_SIZE>;

// Writes the entry, unless an equal one is stored already. False when an
// argument is empty or Windows refuses the write.
bool Save(const std::string &realm, const std::string &account, const Hash &hash);

// Reads the entry into `out`. False when there is none (or it is not 20 bytes).
bool Load(const std::string &realm, const std::string &account, Hash &out);

bool Has(const std::string &realm, const std::string &account);

// Removes the entry and its last-login time. False when there was no entry.
bool Delete(const std::string &realm, const std::string &account);

// Stores now as the account's last-login time.
void RecordLogin(const std::string &realm, const std::string &account);

// The account's last-login time in Unix seconds, or 0 when none is stored.
uint64_t LastLogin(const std::string &realm, const std::string &account);

// The accounts with an entry under `realm`, sorted.
std::vector<std::string> List(const std::string &realm);

} // namespace Login::Vault
