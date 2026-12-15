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

// See `File.h` (ported from ClassicAPI's src/os/File.cpp). The open arguments
// are the ones the engine's own config writers pass: GENERIC_READ +
// OPEN_EXISTING to read, GENERIC_WRITE + CREATE_ALWAYS to write, no sharing,
// FILE_ATTRIBUTE_NORMAL. Before a write it creates the folder with
// FUN_OS_CREATE_DIRECTORY (recursive).

#include "os/File.h"

#include "Offsets.h"

#include <cstdint>

namespace Os::File {

namespace {

using Create_t = void *(__cdecl *)(const char *path, uint32_t access, uint32_t share,
                                   uint32_t disposition, uint32_t attributes, uint32_t extra);
using Close_t = int(__cdecl *)(void *file);
using Read_t = int(__cdecl *)(void *file, void *buffer, uint32_t size, uint32_t *read);
using Write_t = int(__cdecl *)(void *file, const void *buffer, uint32_t size, uint32_t *written);
using Size_t = uint64_t(__cdecl *)(void *file);
using Path_t = int(__cdecl *)(const char *path);
using Move_t = int(__cdecl *)(const char *from, const char *to);
using CreateDirectory_t = int(__cdecl *)(const char *path, int recursive);

constexpr uint32_t kGenericRead = 0x80000000;
constexpr uint32_t kGenericWrite = 0x40000000;
constexpr uint32_t kCreateAlways = 2;
constexpr uint32_t kOpenExisting = 3;
constexpr uint32_t kAttributeNormal = 0x80;
void *const kNoFile = reinterpret_cast<void *>(-1);

template <typename Fn> Fn Engine(uintptr_t address) { return reinterpret_cast<Fn>(address); }

void *Open(const char *path, uint32_t access, uint32_t disposition) {
    return Engine<Create_t>(Offsets::FUN_OS_CREATE_FILE)(path, access, 0, disposition,
                                                         kAttributeNormal, 0);
}

void Close(void *file) { Engine<Close_t>(Offsets::FUN_OS_CLOSE_FILE)(file); }

void Delete(const char *path) { Engine<Path_t>(Offsets::FUN_OS_DELETE_FILE)(path); }

} // namespace

bool Read(const std::string &path, std::string &out) {
    out.clear();
    void *file = Open(path.c_str(), kGenericRead, kOpenExisting);
    if (file == kNoFile)
        return false;
    const auto size = static_cast<uint32_t>(Engine<Size_t>(Offsets::FUN_OS_GET_FILE_SIZE)(file));
    out.resize(size);
    uint32_t read = 0;
    const bool ok = size == 0 || Engine<Read_t>(Offsets::FUN_OS_READ_FILE)(file, out.data(), size,
                                                                          &read) != 0;
    out.resize(ok ? read : 0);
    Close(file);
    return ok;
}

bool Write(const std::string &path, std::string_view data) {
    const auto slash = path.find_last_of("\\/");
    if (slash != std::string::npos)
        Engine<CreateDirectory_t>(Offsets::FUN_OS_CREATE_DIRECTORY)(path.substr(0, slash).c_str(),
                                                                    1);

    const std::string temp = path + ".tmp";
    void *file = Open(temp.c_str(), kGenericWrite, kCreateAlways);
    if (file == kNoFile)
        return false;
    const auto size = static_cast<uint32_t>(data.size());
    uint32_t written = 0;
    const bool ok = size == 0 || (Engine<Write_t>(Offsets::FUN_OS_WRITE_FILE)(
                                      file, data.data(), size, &written) != 0 &&
                                  written == size);
    Close(file);
    if (!ok) {
        Delete(temp.c_str());
        return false;
    }
    // FUN_OS_MOVE_FILE does not replace an existing file.
    Delete(path.c_str());
    return Engine<Move_t>(Offsets::FUN_OS_MOVE_FILE)(temp.c_str(), path.c_str()) != 0;
}

} // namespace Os::File
