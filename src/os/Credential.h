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

// `Os::Credential` — secrets in the Windows Credential Manager (generic
// credentials, saved for the Windows user on this machine). Windows encrypts
// each secret for the Windows user, and it shows in Control Panel >
// Credential Manager > Windows Credentials under its target name.
//
// Targets and user names are UTF-8.

#include <cstdint>
#include <string>
#include <vector>

namespace Os::Credential {

struct Entry {
    std::string target;
    std::string user;
    int64_t lastWritten; // seconds since 1970-01-01 UTC
};

// Creates or replaces the credential `target`. Writing the same secret again
// updates its last-written time.
bool Write(const std::string &target, const std::string &user, const std::vector<uint8_t> &secret);

// The secret of `target`. False, with `secret` empty, when there is none.
bool Read(const std::string &target, std::vector<uint8_t> &secret);

bool Exists(const std::string &target);

// False when there was no such credential.
bool Delete(const std::string &target);

// Every credential whose target starts with `prefix`.
std::vector<Entry> List(const std::string &prefix);

} // namespace Os::Credential
