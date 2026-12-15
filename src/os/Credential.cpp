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

// See `Credential.h`. The W API with CRED_TYPE_GENERIC and
// CRED_PERSIST_LOCAL_MACHINE.

#include "os/Credential.h"

#include "os/Unicode.h"

#include <windows.h>

#include <wincred.h>

namespace Os::Credential {

bool Write(const std::string &target, const std::string &user, const std::vector<uint8_t> &secret) {
    std::wstring wTarget = Unicode::Wide(target);
    std::wstring wUser = Unicode::Wide(user);
    CREDENTIALW cred = {};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = wTarget.data();
    cred.UserName = wUser.data();
    cred.CredentialBlobSize = static_cast<DWORD>(secret.size());
    cred.CredentialBlob = const_cast<LPBYTE>(secret.data());
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteW(&cred, 0) != FALSE;
}

bool Read(const std::string &target, std::vector<uint8_t> &secret) {
    secret.clear();
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(Unicode::Wide(target).c_str(), CRED_TYPE_GENERIC, 0, &cred))
        return false;
    secret.assign(cred->CredentialBlob, cred->CredentialBlob + cred->CredentialBlobSize);
    SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize); // CredFree does not
    CredFree(cred);
    return true;
}

bool Delete(const std::string &target) {
    return CredDeleteW(Unicode::Wide(target).c_str(), CRED_TYPE_GENERIC, 0) != FALSE;
}

std::vector<std::string> List(const std::string &prefix) {
    std::vector<std::string> targets;
    DWORD count = 0;
    PCREDENTIALW *creds = nullptr;
    if (!CredEnumerateW((Unicode::Wide(prefix) + L"*").c_str(), 0, &count, &creds))
        return targets; // ERROR_NOT_FOUND: none
    for (DWORD i = 0; i < count; ++i) {
        SecureZeroMemory(creds[i]->CredentialBlob, creds[i]->CredentialBlobSize);
        if (creds[i]->Type == CRED_TYPE_GENERIC)
            targets.push_back(Unicode::Narrow(creds[i]->TargetName));
    }
    CredFree(creds);
    return targets;
}

} // namespace Os::Credential
