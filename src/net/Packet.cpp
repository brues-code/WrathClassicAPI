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

#include "net/Packet.h"

#include "Offsets.h"

namespace Net::Packet {

namespace {

using Ctor_t = void *(__thiscall *)(void *self);
using PutU8_t = void *(__thiscall *)(void *self, uint8_t value);
using PutU32_t = void *(__thiscall *)(void *self, uint32_t value);
using PutU64_t = void *(__thiscall *)(void *self, uint64_t value);
using Finalize_t = void(__thiscall *)(void *self);
using Dtor_t = void(__thiscall *)(void *self);
using Send2_t = void(__cdecl *)(void *msg);

} // namespace

static_assert(sizeof(Writer) >= Offsets::CDATASTORE_SIZE, "a Writer holds a CDataStore");

Writer::Writer(uint32_t opcode) {
    reinterpret_cast<Ctor_t>(Offsets::FUN_CDATASTORE_CTOR)(store_);
    U32(opcode);
}

Writer::~Writer() { reinterpret_cast<Dtor_t>(Offsets::FUN_CDATASTORE_DTOR)(store_); }

Writer &Writer::U8(uint8_t value) {
    reinterpret_cast<PutU8_t>(Offsets::FUN_CDATASTORE_PUT_U8)(store_, value);
    return *this;
}

Writer &Writer::U32(uint32_t value) {
    reinterpret_cast<PutU32_t>(Offsets::FUN_CDATASTORE_PUT_U32)(store_, value);
    return *this;
}

Writer &Writer::U64(uint64_t value) {
    reinterpret_cast<PutU64_t>(Offsets::FUN_CDATASTORE_PUT_U64)(store_, value);
    return *this;
}

void Writer::Send() {
    reinterpret_cast<Finalize_t>(Offsets::FUN_CDATASTORE_FINALIZE)(store_);
    reinterpret_cast<Send2_t>(Offsets::FUN_CLIENT_SERVICES_SEND2)(store_);
}

void SendUint32(uint32_t opcode, uint32_t value) { Writer(opcode).U32(value).Send(); }

void SendUint64(uint32_t opcode, uint64_t value) { Writer(opcode).U64(value).Send(); }

} // namespace Net::Packet
