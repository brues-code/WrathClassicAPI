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

#include <cstdint>

namespace Net::Packet {

// A client packet built field by field in the engine's own packet buffer
// (CDataStore), sent on its world connection.
class Writer {
public:
    explicit Writer(uint32_t opcode);
    ~Writer();
    Writer(const Writer &) = delete;
    Writer &operator=(const Writer &) = delete;

    Writer &U8(uint8_t value);
    Writer &U32(uint32_t value);
    // Low dword first, as CDataStore::Put(uint64) writes it.
    Writer &U64(uint64_t value);
    void Send();

private:
    alignas(4) uint8_t store_[0x18];
};

// Sends a client packet whose payload is one uint32.
void SendUint32(uint32_t opcode, uint32_t value);

// The same with one uint64 (a GUID).
void SendUint64(uint32_t opcode, uint64_t value);

} // namespace Net::Packet
