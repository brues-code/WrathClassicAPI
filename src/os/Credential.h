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
// Targets are UTF-8. Secrets read into memory are wiped before the buffer goes
// back to Windows; the caller wipes its own copy.

#include <cstdint>
#include <string>
#include <vector>

namespace Os::Credential {

// Creates or replaces the credential `target`.
bool Write(const std::string &target, const std::string &user, const std::vector<uint8_t> &secret);

// The secret of `target`. False, with `secret` empty, when there is none.
bool Read(const std::string &target, std::vector<uint8_t> &secret);

// False when there was no such credential.
bool Delete(const std::string &target);

// The targets that start with `prefix`.
std::vector<std::string> List(const std::string &prefix);

} // namespace Os::Credential
