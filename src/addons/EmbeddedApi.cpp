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

// The functions only the embedded addon gets, in its namespace table, so its
// own UI can read DLL state without a global that no Blizzard client has.
//
//   ns.GetCVarList() -> { {name = s, help = s}, ... }
//       Every cvar the DLL registered that isn't hidden, sorted by name
//       without regard to case (Options/CVarList.lua lists them).
//
//   ns.AddSecureSlashCommand(key, fn)
//       Makes every SLASH_<key><n> command run `fn(msg)` as a secure command,
//       as Blizzard's /cast runs (FrameXML/SlashCommands.lua adds them). Those
//       live in ChatFrame.lua's local hash_SecureCmdList, an upvalue of
//       ChatEdit_ParseText (which runs them, from the chat box and from
//       macros, before any addon's SlashCmdList entry) and of IsSecureCmd.
//       The embedded addon loads secure, so the entries are untainted and a
//       protected call in `fn` is not blocked. SlashCmdList would not do:
//       ChatEdit_ParseText finds those by walking every addon's entries,
//       which taints the call.
//
// At the TOC-executor seam the engine has just pushed the addon's fresh
// namespace table, so it is the stack top (as AddOns::GetAddOnLocalTable reads
// it).

#include "addons/Embedded.h"

#include "Game.h"
#include "cvar/CVar.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace Addons::Embedded {

namespace {

int __cdecl Script_GetCVarList(void *L) {
    const std::vector<CVar::Registered> cvars = CVar::RegisteredByDll();
    Game::Lua::CreateTable(L, static_cast<int>(cvars.size()), 0);
    int index = 0;
    for (const CVar::Registered &cvar : cvars) {
        Game::Lua::CreateTable(L, 0, 2);
        Game::Lua::SetFieldString(L, "name", cvar.name);
        Game::Lua::SetFieldString(L, "help", cvar.help);
        Game::Lua::RawSetI(L, -2, ++index);
    }
    return 1;
}

int __cdecl Script_AddSecureSlashCommand(void *L) {
    const char *key = Game::Lua::CheckLString(L, 1, nullptr);
    if (Game::Lua::Type(L, 2) != Game::Lua::TYPE_FUNCTION)
        return Game::Lua::ArgError(L, 2, "function expected");

    Game::Lua::GetGlobal(L, "ChatEdit_ParseText"); // [key, fn, parse]
    const int parse = Game::Lua::GetTop(L);
    if (Game::Lua::Type(L, parse) != Game::Lua::TYPE_FUNCTION)
        return Game::Lua::Error(L, "AddSecureSlashCommand: no ChatEdit_ParseText");
    for (int n = 1;; ++n) {
        const char *name = Game::Lua::GetUpvalue(L, parse, n);
        if (name == nullptr)
            return Game::Lua::Error(L, "AddSecureSlashCommand: ChatEdit_ParseText has no hash_SecureCmdList");
        if (std::strcmp(name, "hash_SecureCmdList") == 0 && Game::Lua::Type(L, -1) == Game::Lua::TYPE_TABLE)
            break;
        Game::Lua::SetTop(L, -2);
    }
    const int commands = Game::Lua::GetTop(L); // [key, fn, parse, hash]

    for (int n = 1;; ++n) {
        char global[128];
        std::snprintf(global, sizeof(global), "SLASH_%s%d", key, n);
        Game::Lua::GetGlobal(L, global);
        if (Game::Lua::Type(L, -1) != Game::Lua::TYPE_STRING)
            break;
        // ChatEdit_ParseText looks the typed command up upper-cased.
        char command[128];
        std::snprintf(command, sizeof(command), "%s", Game::Lua::ToString(L, -1));
        for (char *c = command; *c != '\0'; ++c)
            if (*c >= 'a' && *c <= 'z')
                *c = static_cast<char>(*c - 'a' + 'A');
        Game::Lua::SetTop(L, -2);
        Game::Lua::PushString(L, command);
        Game::Lua::PushValue(L, 2);
        Game::Lua::RawSet(L, commands);
    }
    Game::Lua::SetTop(L, 2);
    return 0;
}

} // namespace

void OnTocExecute(const char * /*tocPath*/, const char *addonName) {
    void *L = Game::Lua::State();
    if (L == nullptr || addonName == nullptr || _stricmp(addonName, kAddonName) != 0 ||
        Game::Lua::Type(L, -1) != Game::Lua::TYPE_TABLE)
        return;
    Game::Lua::PushCClosure(L, &Script_GetCVarList, 0); // [..., ns, fn]
    Game::Lua::SetField(L, -2, "GetCVarList");          // [..., ns]
    Game::Lua::PushCClosure(L, &Script_AddSecureSlashCommand, 0);
    Game::Lua::SetField(L, -2, "AddSecureSlashCommand");
}

} // namespace Addons::Embedded
