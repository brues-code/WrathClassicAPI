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

// Sends a client packet whose payload is one uint32, through the
// engine's own packet buffer and world connection.
void SendUint32(uint32_t opcode, uint32_t value);

// The same with one uint64 (a GUID), low dword first as the engine's
// CDataStore::Put(uint64) writes it.
void SendUint64(uint32_t opcode, uint64_t value);

} // namespace Net::Packet
