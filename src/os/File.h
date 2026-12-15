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

// `Os::File` — whole-file reads and writes of files on disk, through the
// engine's own OS wrappers (Offsets::FUN_OS_CREATE_FILE and its siblings).
// They take a UTF-8 path and convert it the way the engine converts its own,
// so a path built from an account, realm or character name names the folder
// the engine made. The CRT and std::fstream would read the same bytes as an
// ANSI path, which differs for any name outside ASCII.
//
// Use these for every file this project writes to disk. Files in the game's
// archives and the loose-file index go through the engine's reader
// (Offsets::FUN_FILE_READ) instead.

#include <string>
#include <string_view>

namespace Os::File {

// The whole file at `path`. False, with `out` empty, when it does not open.
bool Read(const std::string &path, std::string &out);

// Replaces the file at `path` with `data`, creating its folders. The data goes
// to `<path>.tmp` first and replaces the old file only when it was all
// written, so a failed write never truncates the old file.
bool Write(const std::string &path, std::string_view data);

} // namespace Os::File
