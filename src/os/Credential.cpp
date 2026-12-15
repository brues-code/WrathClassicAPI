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
// CRED_PERSIST_LOCAL_MACHINE; secrets read into memory are wiped before the
// buffer goes back to Windows.

#include "os/Credential.h"

#include <windows.h>

#include <wincred.h>

namespace Os::Credential {

namespace {

std::wstring Wide(const std::string &s) {
    if (s.empty())
        return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string Narrow(const wchar_t *s) {
    if (s == nullptr || *s == L'\0')
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s, -1, out.data(), n, nullptr, nullptr);
    out.resize(n - 1); // drop the terminator
    return out;
}

int64_t UnixSeconds(const FILETIME &ft) {
    const uint64_t ticks = (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    constexpr uint64_t kEpochDelta = 116444736000000000ULL; // 1601 -> 1970, in 100 ns
    return ticks < kEpochDelta ? 0 : static_cast<int64_t>((ticks - kEpochDelta) / 10000000ULL);
}

} // namespace

bool Write(const std::string &target, const std::string &user, const std::vector<uint8_t> &secret) {
    std::wstring wTarget = Wide(target);
    std::wstring wUser = Wide(user);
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
    if (!CredReadW(Wide(target).c_str(), CRED_TYPE_GENERIC, 0, &cred))
        return false;
    secret.assign(cred->CredentialBlob, cred->CredentialBlob + cred->CredentialBlobSize);
    SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
    CredFree(cred);
    return true;
}

bool Exists(const std::string &target) {
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(Wide(target).c_str(), CRED_TYPE_GENERIC, 0, &cred))
        return false;
    SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
    CredFree(cred);
    return true;
}

bool Delete(const std::string &target) {
    return CredDeleteW(Wide(target).c_str(), CRED_TYPE_GENERIC, 0) != FALSE;
}

std::vector<Entry> List(const std::string &prefix) {
    std::vector<Entry> entries;
    DWORD count = 0;
    PCREDENTIALW *creds = nullptr;
    if (!CredEnumerateW((Wide(prefix) + L"*").c_str(), 0, &count, &creds))
        return entries;
    for (DWORD i = 0; i < count; ++i) {
        const CREDENTIALW *cred = creds[i];
        if (cred->Type != CRED_TYPE_GENERIC)
            continue;
        SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
        entries.push_back(
            Entry{Narrow(cred->TargetName), Narrow(cred->UserName), UnixSeconds(cred->LastWritten)});
    }
    CredFree(creds);
    return entries;
}

} // namespace Os::Credential
