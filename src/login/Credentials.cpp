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

// C_Login.Login / CachedLogin / GetCachedCredentials / GetLastLoginTime /
// DeleteCachedCredentials, glue state only (ported from ClassicAPI's
// src/login/Credentials.cpp).
//
// Login is 3.80.2's (0x1413B5C20): the password argument is the edit box, not a
// string. The client copies the box's text in C, clears the box and zeroes
// its text and class buffers to capacity, so the password never becomes a Lua
// string. Here the copy goes to CGlueMgr::LoginServerLogin
// (FUN_GLUE_LOGIN_SERVER_LOGIN), which zeroes it after ClientServices::Logon.
//
// 3.80.2 registers the three cached-credential names on one `xor eax,eax; ret`:
// the feature is compiled out, so only the Classic Lua
// (Blizzard_GlueXML/Classic/AccountLogin.lua) gives the contract — a list of
// account names, a login by name, a delete by name. GetLastLoginTime is
// ClassicAPI's.
//
// What is cached is not the password but the engine's own credential:
// SRP6_Client::BeginAuthentication (FUN_SRP6_CLIENT_BEGIN_AUTHENTICATION) turns
// ACCOUNT and PASSWORD into SHA1(ACCOUNT ":" PASSWORD) at
// OFF_SRP6_CLIENT_CREDENTIALS_HASH, and every later SRP6 step reads only that
// hash. A post-hook there:
//   - after a typed login, holds the hash the engine just computed as
//     PENDING. It goes to the vault only once the logon is authenticated —
//     StartAccountLogin (FUN_GLUE_START_ACCOUNT_LOGIN), which CGlueMgr::Idle
//     calls on the main thread when it sees the authenticated latch — and only
//     when the account is the remembered one (the accountName CVar, which the
//     stock "Remember account name" check box sets right after the login
//     call). A failed logon never reaches that point; the next login drops
//     its PENDING.
//   - after a cached login, which passed kPlaceholder as the password,
//     overwrites the hash with the stored one. The stored hash stays ARMED
//     until the next login starts, for every logon challenge of the session.
//
// The SRP hook can run off the main thread (the glue reads the login status
// under its own lock), so g_lock guards both states.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "login/Vault.h"
#include "ui/FrameObject.h"

#include <windows.h>

#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace Login::Credentials {

namespace {

// The password a cached login passes. The edit box takes no control
// characters, so no typed password is this. SStrUpper leaves it as it is.
constexpr char kPlaceholder[] = "\x01";

struct Held {
    bool set = false;
    std::string account;
    Vault::Hash hash{};
};
std::mutex g_lock;
Held g_armed;   // a cached login's stored hash; guarded by g_lock
Held g_pending; // a typed login's computed hash; guarded by g_lock

// With g_lock held.
void Clear(Held &held) {
    SecureZeroMemory(held.hash.data(), held.hash.size());
    held.account.clear();
    held.set = false;
}

std::string CurrentRealm() {
    CVar::Handle cvar = CVar::Find("realmList");
    return cvar != nullptr ? CVar::Value(cvar) : "";
}

// The account as the engine sends and hashes it: at most 1279 bytes (the
// LoginServerLogin and Grunt copies are char[1280]), upper-cased with
// SStrUpper.
std::string EngineAccount(const char *account) {
    std::string out(account != nullptr ? account : "");
    if (out.size() > 1279)
        out.resize(1279);
    using SStrUpper_t = void(__stdcall *)(char *text);
    reinterpret_cast<SStrUpper_t>(static_cast<uintptr_t>(Offsets::FUN_SSTR_UPPER))(out.data());
    return out;
}

void LoginServerLogin(const char *account, char *password) {
    using LoginServerLogin_t = void(__cdecl *)(const char *account, char *password);
    reinterpret_cast<LoginServerLogin_t>(
        static_cast<uintptr_t>(Offsets::FUN_GLUE_LOGIN_SERVER_LOGIN))(account, password);
}

// --- hooks ---------------------------------------------------------------

using BeginAuthentication_t = int(__fastcall *)(void *srp, void *edx, const char *account,
                                                const char *password);
BeginAuthentication_t g_origBeginAuthentication = nullptr;

int __fastcall BeginAuthentication_h(void *srp, void *edx, const char *account,
                                     const char *password) {
    const int ret = g_origBeginAuthentication(srp, edx, account, password);
    if (ret != 0)
        return ret;
    auto *hash = static_cast<uint8_t *>(srp) + Offsets::OFF_SRP6_CLIENT_CREDENTIALS_HASH;
    const std::lock_guard<std::mutex> lock(g_lock);
    if (std::strcmp(password, kPlaceholder) == 0) {
        Clear(g_pending);
        if (g_armed.set && g_armed.account == account)
            std::memcpy(hash, g_armed.hash.data(), g_armed.hash.size());
        return ret;
    }
    g_pending.set = true;
    g_pending.account = account; // Grunt's upper-cased, undecorated copy
    std::memcpy(g_pending.hash.data(), hash, g_pending.hash.size());
    return ret;
}

const Game::HookAutoRegister _srpHook{Offsets::FUN_SRP6_CLIENT_BEGIN_AUTHENTICATION,
                                      reinterpret_cast<void *>(&BeginAuthentication_h),
                                      reinterpret_cast<void **>(&g_origBeginAuthentication)};

bool IsRemembered(const std::string &account) {
    CVar::Handle cvar = CVar::Lookup("accountName"); // hidden
    const char *remembered = cvar != nullptr ? CVar::Value(cvar) : "";
    return *remembered != '\0' && EngineAccount(remembered) == account;
}

using StartAccountLogin_t = void(__cdecl *)();
StartAccountLogin_t g_origStartAccountLogin = nullptr;

// The logon is authenticated: save a typed login's hash when the account is
// remembered, then stamp the last-login time of a saved account, cached or
// typed. VAR_GLUE_ACCOUNT_NAME is the account this logon was started with.
void __cdecl StartAccountLogin_h() {
    g_origStartAccountLogin();
    const std::string realm = CurrentRealm();
    Held pending;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        pending = g_pending;
        Clear(g_pending);
    }
    if (pending.set && IsRemembered(pending.account))
        Vault::Save(realm, pending.account, pending.hash);
    SecureZeroMemory(pending.hash.data(), pending.hash.size());

    const char *account =
        reinterpret_cast<const char *>(static_cast<uintptr_t>(Offsets::VAR_GLUE_ACCOUNT_NAME));
    if (*account != '\0' && Vault::Has(realm, account))
        Vault::RecordLogin(realm, account);
}

const Game::HookAutoRegister _startHook{Offsets::FUN_GLUE_START_ACCOUNT_LOGIN,
                                        reinterpret_cast<void *>(&StartAccountLogin_h),
                                        reinterpret_cast<void **>(&g_origStartAccountLogin)};

// --- C_Login ---------------------------------------------------------------

template <typename T> T &Field(void *object, uint32_t offset) {
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

int __cdecl Script_Login(void *L) {
    void *editBox =
        Game::Lua::IsString(L, 1)
            ? UI::FrameObject::Resolve(L, 2, UI::FrameObject::TypeId(Offsets::VAR_EDITBOX_OBJECT_TYPE))
            : nullptr;
    if (editBox == nullptr) {
        Game::Lua::Error(L, "Usage: C_Login.Login(\"accountName\", AccountLoginPasswordEdit)");
        return 0;
    }
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        Clear(g_pending);
        Clear(g_armed);
    }

    const char *text = Field<const char *>(editBox, Offsets::OFF_EDITBOX_TEXT);
    const int32_t length = Field<int32_t>(editBox, Offsets::OFF_EDITBOX_TEXT_LENGTH);
    std::vector<char> password(static_cast<size_t>(length > 0 ? length : 0) + 1, '\0');
    if (text != nullptr && length > 0)
        std::memcpy(password.data(), text, static_cast<size_t>(length));

    using SetText_t = void(__fastcall *)(void *editBox, void *edx, const char *text, const char *taint);
    reinterpret_cast<SetText_t>(static_cast<uintptr_t>(Offsets::FUN_EDITBOX_SET_TEXT))(editBox, nullptr,
                                                                                    "", nullptr);
    const uint32_t capacity = Field<uint32_t>(editBox, Offsets::OFF_EDITBOX_TEXT_CAPACITY);
    if (char *buffer = Field<char *>(editBox, Offsets::OFF_EDITBOX_TEXT))
        SecureZeroMemory(buffer, capacity);
    if (uint32_t *classes = Field<uint32_t *>(editBox, Offsets::OFF_EDITBOX_TEXT_INFO))
        SecureZeroMemory(classes, capacity * sizeof(uint32_t));

    LoginServerLogin(Game::Lua::ToLString(L, 1, nullptr), password.data());
    SecureZeroMemory(password.data(), password.size());
    return 0;
}

int __cdecl Script_CachedLogin(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Login.CachedLogin(\"accountName\")");
        return 0;
    }
    const std::string account = EngineAccount(Game::Lua::ToLString(L, 1, nullptr));
    Vault::Hash hash{};
    const bool cached = Vault::Load(CurrentRealm(), account, hash);
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        Clear(g_pending);
        Clear(g_armed);
        if (cached) {
            g_armed.set = true;
            g_armed.account = account;
            g_armed.hash = hash;
        }
    }
    SecureZeroMemory(hash.data(), hash.size());
    if (!cached)
        return 0;

    char password[sizeof(kPlaceholder)];
    std::memcpy(password, kPlaceholder, sizeof(kPlaceholder));
    LoginServerLogin(account.c_str(), password);
    return 0;
}

int __cdecl Script_GetCachedCredentials(void *L) {
    const std::vector<std::string> accounts = Vault::List(CurrentRealm());
    Game::Lua::CreateTable(L, static_cast<int>(accounts.size()), 0);
    int index = 0;
    for (const std::string &account : accounts) {
        Game::Lua::PushString(L, account.c_str());
        Game::Lua::RawSetI(L, -2, ++index);
    }
    return 1;
}

int __cdecl Script_GetLastLoginTime(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Login.GetLastLoginTime(\"accountName\")");
        return 0;
    }
    const uint64_t seconds =
        Vault::LastLogin(CurrentRealm(), EngineAccount(Game::Lua::ToLString(L, 1, nullptr)));
    if (seconds == 0)
        Game::Lua::PushNil(L);
    else
        Game::Lua::PushNumber(L, static_cast<double>(seconds));
    return 1;
}

int __cdecl Script_DeleteCachedCredentials(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_Login.DeleteCachedCredentials(\"accountName\")");
        return 0;
    }
    const std::string account = EngineAccount(Game::Lua::ToLString(L, 1, nullptr));
    Vault::Delete(CurrentRealm(), account);
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_armed.set && g_armed.account == account)
        Clear(g_armed);
    return 0;
}

void RegisterGlue() {
    Game::Lua::RegisterTableFunction("C_Login", "Login", &Script_Login);
    Game::Lua::RegisterTableFunction("C_Login", "CachedLogin", &Script_CachedLogin);
    Game::Lua::RegisterTableFunction("C_Login", "GetCachedCredentials", &Script_GetCachedCredentials);
    Game::Lua::RegisterTableFunction("C_Login", "GetLastLoginTime", &Script_GetLastLoginTime);
    Game::Lua::RegisterTableFunction("C_Login", "DeleteCachedCredentials", &Script_DeleteCachedCredentials);
}

const Game::GlueModuleAutoRegister _autoreg{&RegisterGlue};

} // namespace

} // namespace Login::Credentials
