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
// At the TOC-executor seam the engine has just pushed the addon's fresh
// namespace table, so it is the stack top (as AddOns::GetAddOnLocalTable reads
// it).

#include "addons/Embedded.h"

#include "Game.h"
#include "cvar/CVar.h"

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

} // namespace

void OnTocExecute(const char * /*tocPath*/, const char *addonName) {
    void *L = Game::Lua::State();
    if (L == nullptr || addonName == nullptr || _stricmp(addonName, kAddonName) != 0 ||
        Game::Lua::Type(L, -1) != Game::Lua::TYPE_TABLE)
        return;
    Game::Lua::PushCClosure(L, &Script_GetCVarList, 0); // [..., ns, fn]
    Game::Lua::SetField(L, -2, "GetCVarList");          // [..., ns]
}

} // namespace Addons::Embedded
