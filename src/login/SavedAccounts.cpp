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

// `C_SavedAccounts` — saved logins for the login screen (glue state only):
//
//   C_SavedAccounts.GetAccounts()           -> { { name, lastLogin }, ... }
//   C_SavedAccounts.Login(name [, password]) -> started
//   C_SavedAccounts.Remove(name)            -> removed
//
// What is saved is not the password. A Grunt logon reduces the password to
// SHA1(ACCOUNT ":" PASSWORD) in SRP6_Client::BeginAuthentication, and
// everything after that uses only this hash (see
// Offsets::FUN_SRP6_CLIENT_BEGIN_AUTHENTICATION). So:
//
//   - Saving reads the hash the engine computed, never the password, and only
//     keeps it once SRP6_Client::VerifyServerProof succeeds: the server
//     accepted it, so a typo is never saved.
//   - A saved login starts the engine's own login (CGlueMgr::LoginServerLogin,
//     with its guards and dialogs) with a placeholder password, then replaces
//     the hash BeginAuthentication computed from it with the saved one.
//   - The hash goes to the Windows Credential Manager (Os::Credential), one
//     credential per realm list and account:
//     `WrathClassicAPI/<realmlist>/<ACCOUNT>`. The same account name on two
//     servers is two entries.
//   - A successful login to an account that is already saved updates it, by
//     any path (DefaultServerLogin too): a changed password replaces the old
//     hash, and the credential's last-written time is the last login.
//
// The hash is not the password, but it logs in to that account on that
// server, so it is kept as a secret like one.
//
// One login runs across three hooks, all on the main thread:
//   1. CGlueMgr::LoginServerLogin takes the request a Login() call left in
//      g_next (none for DefaultServerLogin, which so clears any left over).
//   2. BeginAuthentication applies it: puts the saved hash in place, and notes
//      the account, the hash and whether to save, keyed by the SRP6_Client.
//   3. VerifyServerProof on that client saves the hash when the proof matches.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "os/Credential.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace Login::SavedAccounts {

namespace {

constexpr std::size_t kHashSize = Offsets::SRP6_CREDENTIALS_HASH_SIZE;

std::string Upper(std::string s) {
    for (char &c : s)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - ('a' - 'A'));
    return s;
}

std::string Lower(std::string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c + ('a' - 'A'));
    return s;
}

// `WrathClassicAPI/<realmlist>/`, or "" when no realm list is set.
std::string Prefix() {
    CVar::Handle cvar = CVar::Find("realmList");
    const std::string realmList = cvar != nullptr ? Lower(CVar::Value(cvar)) : std::string();
    if (realmList.empty())
        return {};
    return "WrathClassicAPI/" + realmList + "/";
}

std::string Target(const std::string &account) {
    const std::string prefix = Prefix();
    return prefix.empty() ? std::string() : prefix + account;
}

void Wipe(std::vector<uint8_t> &secret) {
    if (!secret.empty())
        SecureZeroMemory(secret.data(), secret.size());
    secret.clear();
}

// ---- The login flow ---------------------------------------------------------

enum class Kind { None, Save, Saved };

struct Request {
    Kind kind = Kind::None;
    std::string account;          // upper-cased
    std::vector<uint8_t> hash;    // Kind::Saved: the saved hash
};

Request g_next;    // set by Login() for the LoginServerLogin call it makes
Request g_request; // the running login's, until BeginAuthentication takes it

void Clear(Request &r) {
    r.kind = Kind::None;
    r.account.clear();
    Wipe(r.hash);
}

struct Attempt {
    void *client = nullptr; // the SRP6_Client, to match VerifyServerProof
    std::string account;
    std::string target;
    std::vector<uint8_t> hash;
    bool save = false;
};

Attempt g_attempt;

void ClearAttempt() {
    g_attempt.client = nullptr;
    g_attempt.account.clear();
    g_attempt.target.clear();
    Wipe(g_attempt.hash);
    g_attempt.save = false;
}

using LoginServerLogin_t = void(__cdecl *)(const char *account, char *password);
LoginServerLogin_t g_origLoginServerLogin = nullptr;

void __cdecl LoginServerLogin_h(const char *account, char *password) {
    Clear(g_request);
    g_request = std::exchange(g_next, Request{});
    g_origLoginServerLogin(account, password);
}

using BeginAuthentication_t = int(__fastcall *)(void *self, void *edx, const char *account,
                                                const char *password);
BeginAuthentication_t g_origBeginAuthentication = nullptr;

int __fastcall BeginAuthentication_h(void *self, void *edx, const char *account,
                                     const char *password) {
    const int result = g_origBeginAuthentication(self, edx, account, password);
    Request request = std::exchange(g_request, Request{});
    ClearAttempt();
    if (result == 0 && account != nullptr) {
        uint8_t *hash = static_cast<uint8_t *>(self) + Offsets::OFF_SRP6_CLIENT_CREDENTIALS_HASH;
        const bool forThis = request.account == account;
        if (forThis && request.kind == Kind::Saved && request.hash.size() == kHashSize)
            std::memcpy(hash, request.hash.data(), kHashSize);
        g_attempt.client = self;
        g_attempt.account = account;
        g_attempt.target = Target(account);
        g_attempt.hash.assign(hash, hash + kHashSize);
        g_attempt.save = forThis && request.kind == Kind::Save;
    }
    Clear(request);
    return result;
}

using VerifyServerProof_t = int(__fastcall *)(void *self, void *edx, const uint8_t *proof,
                                              uint32_t size);
VerifyServerProof_t g_origVerifyServerProof = nullptr;

int __fastcall VerifyServerProof_h(void *self, void *edx, const uint8_t *proof, uint32_t size) {
    const int result = g_origVerifyServerProof(self, edx, proof, size);
    if (self == g_attempt.client) {
        if (result == 0 && !g_attempt.target.empty() &&
            (g_attempt.save || Os::Credential::Exists(g_attempt.target)))
            Os::Credential::Write(g_attempt.target, g_attempt.account, g_attempt.hash);
        ClearAttempt();
    }
    return result;
}

const Game::HookAutoRegister _loginHook{Offsets::FUN_GLUE_LOGIN_SERVER_LOGIN,
                                        reinterpret_cast<void *>(&LoginServerLogin_h),
                                        reinterpret_cast<void **>(&g_origLoginServerLogin)};
const Game::HookAutoRegister _beginHook{Offsets::FUN_SRP6_CLIENT_BEGIN_AUTHENTICATION,
                                        reinterpret_cast<void *>(&BeginAuthentication_h),
                                        reinterpret_cast<void **>(&g_origBeginAuthentication)};
const Game::HookAutoRegister _verifyHook{Offsets::FUN_SRP6_CLIENT_VERIFY_SERVER_PROOF,
                                         reinterpret_cast<void *>(&VerifyServerProof_h),
                                         reinterpret_cast<void **>(&g_origVerifyServerProof)};

int IdleState() {
    return *reinterpret_cast<const int *>(static_cast<uintptr_t>(Offsets::VAR_GLUE_IDLE_STATE));
}

// Runs the engine's login with `request` attached; true when it started.
bool StartLogin(const std::string &account, char *password, Request request) {
    const bool idle = IdleState() == Offsets::GLUE_IDLE_NONE;
    g_next = std::move(request);
    reinterpret_cast<LoginServerLogin_t>(
        static_cast<uintptr_t>(Offsets::FUN_GLUE_LOGIN_SERVER_LOGIN))(account.c_str(), password);
    Clear(g_next);
    const bool started = idle && IdleState() == Offsets::GLUE_IDLE_LOGIN_SERVER_LOGIN;
    if (!started)
        Clear(g_request);
    return started;
}

// ---- Lua surface ------------------------------------------------------------

const char *StringArg(void *L, int index) {
    return Game::Lua::Type(L, index) == Game::Lua::TYPE_STRING
               ? Game::Lua::ToLString(L, index, nullptr)
               : nullptr;
}

int __cdecl Script_GetAccounts(void *L) {
    const std::string prefix = Prefix();
    std::vector<Os::Credential::Entry> entries;
    if (!prefix.empty())
        entries = Os::Credential::List(prefix);
    std::stable_sort(entries.begin(), entries.end(),
                     [](const auto &a, const auto &b) { return a.lastWritten > b.lastWritten; });

    Game::Lua::CreateTable(L, static_cast<int>(entries.size()), 0);
    int i = 0;
    for (const auto &entry : entries) {
        Game::Lua::CreateTable(L, 0, 2);
        Game::Lua::PushString(L, entry.target.substr(prefix.size()).c_str());
        Game::Lua::SetField(L, -2, "name");
        Game::Lua::PushNumber(L, static_cast<double>(entry.lastWritten));
        Game::Lua::SetField(L, -2, "lastLogin");
        Game::Lua::RawSetI(L, -2, ++i);
    }
    return 1;
}

int __cdecl Script_Login(void *L) {
    const char *name = StringArg(L, 1);
    const bool hasPassword = Game::Lua::Type(L, 2) > Game::Lua::TYPE_NIL;
    const char *password = StringArg(L, 2);
    if (name == nullptr || (hasPassword && password == nullptr)) {
        Game::Lua::Error(L, "Usage: local started = C_SavedAccounts.Login(name [, password])");
        return 0;
    }
    const std::string account = Upper(name);
    // An account with '@' logs in through Battle.net, which has no SRP hash.
    if (account.empty() || account.find('@') != std::string::npos) {
        Game::Lua::PushBool(L, false);
        return 1;
    }

    bool started;
    if (password != nullptr) {
        // As DefaultServerLogin does: the engine reads the Lua string's own
        // bytes and zero-fills them after the logon has copied them.
        started = StartLogin(account, const_cast<char *>(password),
                             Request{Kind::Save, account, {}});
    } else {
        Request request{Kind::Saved, account, {}};
        const std::string target = Target(account);
        if (target.empty() || !Os::Credential::Read(target, request.hash) ||
            request.hash.size() != kHashSize) {
            Wipe(request.hash);
            Game::Lua::PushBool(L, false);
            return 1;
        }
        char placeholder[] = "*"; // replaced by the saved hash; never sent
        started = StartLogin(account, placeholder, std::move(request));
    }
    Game::Lua::PushBool(L, started);
    return 1;
}

int __cdecl Script_Remove(void *L) {
    const char *name = StringArg(L, 1);
    if (name == nullptr) {
        Game::Lua::Error(L, "Usage: local removed = C_SavedAccounts.Remove(name)");
        return 0;
    }
    const std::string target = Target(Upper(name));
    Game::Lua::PushBool(L, !target.empty() && Os::Credential::Delete(target));
    return 1;
}

void RegisterGlue() {
    Game::Lua::RegisterTableFunction("C_SavedAccounts", "GetAccounts", &Script_GetAccounts);
    Game::Lua::RegisterTableFunction("C_SavedAccounts", "Login", &Script_Login);
    Game::Lua::RegisterTableFunction("C_SavedAccounts", "Remove", &Script_Remove);
}

const Game::GlueModuleAutoRegister _autoreg{&RegisterGlue};

} // namespace

} // namespace Login::SavedAccounts
