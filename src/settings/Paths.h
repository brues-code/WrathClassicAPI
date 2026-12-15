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

#include <string>

// `Settings::Paths` — the session names under `WTF\Account\`, and the one place
// this project builds paths to its own files there.
//
// Every function returns an empty string until the session global it needs is
// populated, so a caller can treat "empty" as "not available yet".
//
// The names and paths are UTF-8. Open the paths with `Os::File`, never with
// std::fstream or the CRT (see os/File.h).
namespace Settings::Paths {

// The logged-in account name, upper-cased by the engine. Set at account
// login, before character select.
std::string AccountName();

// The name of the realm the session is on (the `realmName` cvar).
std::string RealmName();

// The name of the character in the world. Empty before entering the world.
std::string CharacterName();

// `WTF\Account\<account>\<leaf>` — for this project's data shared by every
// character on the account.
std::string AccountFile(const char *leaf);

} // namespace Settings::Paths
