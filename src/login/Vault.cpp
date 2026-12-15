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

#include "login/Vault.h"

#include "os/Credential.h"
#include "os/Registry.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <ctime>

namespace Login::Vault {

namespace {

constexpr const char *kPrefix = "WrathClassicAPI/SRP6/";
constexpr const char *kLoginTimesKey = "Software\\WrathClassicAPI\\CachedLogins";

// `WrathClassicAPI/SRP6/<realm>/` — empty when there is no realm.
std::string RealmPrefix(const std::string &realm) {
    return realm.empty() ? std::string() : kPrefix + realm + '/';
}

// `WrathClassicAPI/SRP6/<realm>/<account>` — empty when either part is.
std::string Target(const std::string &realm, const std::string &account) {
    return realm.empty() || account.empty() ? std::string() : RealmPrefix(realm) + account;
}

// `<realm>/<account>`, the registry value name of the last-login time.
std::string LoginTimeName(const std::string &realm, const std::string &account) {
    return realm.empty() || account.empty() ? std::string() : realm + '/' + account;
}

bool ReadHash(const std::string &target, Hash &out) {
    std::vector<uint8_t> secret;
    const bool ok = Os::Credential::Read(target, secret) && secret.size() == out.size();
    if (ok)
        std::memcpy(out.data(), secret.data(), out.size());
    if (!secret.empty())
        SecureZeroMemory(secret.data(), secret.size());
    return ok;
}

} // namespace

bool Save(const std::string &realm, const std::string &account, const Hash &hash) {
    const std::string target = Target(realm, account);
    if (target.empty())
        return false;

    Hash stored{};
    const bool same = ReadHash(target, stored) && stored == hash;
    SecureZeroMemory(stored.data(), stored.size());
    if (same)
        return true;

    std::vector<uint8_t> secret(hash.begin(), hash.end());
    const bool ok = Os::Credential::Write(target, account, secret);
    SecureZeroMemory(secret.data(), secret.size());
    return ok;
}

bool Load(const std::string &realm, const std::string &account, Hash &out) {
    const std::string target = Target(realm, account);
    return !target.empty() && ReadHash(target, out);
}

bool Has(const std::string &realm, const std::string &account) {
    Hash hash{};
    const bool found = Load(realm, account, hash);
    SecureZeroMemory(hash.data(), hash.size());
    return found;
}

bool Delete(const std::string &realm, const std::string &account) {
    const std::string name = LoginTimeName(realm, account);
    if (!name.empty())
        Os::Registry::Delete(kLoginTimesKey, name);
    const std::string target = Target(realm, account);
    return !target.empty() && Os::Credential::Delete(target);
}

void RecordLogin(const std::string &realm, const std::string &account) {
    const std::string name = LoginTimeName(realm, account);
    if (!name.empty())
        Os::Registry::WriteQword(kLoginTimesKey, name, static_cast<uint64_t>(std::time(nullptr)));
}

uint64_t LastLogin(const std::string &realm, const std::string &account) {
    const std::string name = LoginTimeName(realm, account);
    uint64_t seconds = 0;
    if (!name.empty())
        Os::Registry::ReadQword(kLoginTimesKey, name, seconds);
    return seconds;
}

std::vector<std::string> List(const std::string &realm) {
    std::vector<std::string> accounts;
    const std::string prefix = RealmPrefix(realm);
    if (prefix.empty())
        return accounts;
    for (const std::string &target : Os::Credential::List(prefix)) {
        // The filter is a prefix wildcard, so the account is everything after
        // the prefix; a '/' there would be a deeper path this store never writes.
        if (target.compare(0, prefix.size(), prefix) != 0)
            continue;
        const std::string account = target.substr(prefix.size());
        if (!account.empty() && account.find('/') == std::string::npos)
            accounts.push_back(account);
    }
    std::sort(accounts.begin(), accounts.end());
    return accounts;
}

} // namespace Login::Vault
