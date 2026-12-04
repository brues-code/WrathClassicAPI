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

#include "Guid.h"
#include "Offsets.h"
#include "unit/Resolve.h"

#include <cstdint>

// The in-world objects (CGObject_C and kin) as the soft-target modules read
// them: by GUID, their fields, and their virtuals.
namespace Object {

template <typename T> T Read(const void *base, uintptr_t offset) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(base) + offset);
}

template <typename T> T ReadGlobal(uintptr_t address) { return *reinterpret_cast<const T *>(address); }

// The `__thiscall` virtual at byte `slot` of `object`'s vtable.
template <typename Fn> Fn Virtual(const void *object, uintptr_t slot) {
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(object))[slot / sizeof(void *)]);
}

// The player is in the world: the object manager exists and the visible
// objects can be walked.
inline bool InWorld() { return ReadGlobal<uint8_t>(Offsets::VAR_IN_WORLD) != 0; }

inline uint64_t PlayerGuid() {
    return reinterpret_cast<uint64_t(__cdecl *)()>(static_cast<uintptr_t>(Offsets::FUN_LOCAL_PLAYER_GUID))();
}

// The object `guid` names, if it is one of `typeMask` (OBJ_FLAGS_*), else null.
inline void *ByGuid(uint64_t guid, int typeMask) {
    return guid != 0 ? Guid::ResolveObject(Guid::Split(guid), typeMask) : nullptr;
}

inline int TypeId(const void *object) { return Read<int>(object, Offsets::OFF_CGOBJECT_TYPE_ID); }

// The object's GUID: OBJECT_FIELD_GUID, the first of its descriptor fields.
inline uint64_t Guid(const void *object) {
    return Read<uint64_t>(Read<const uint8_t *>(object, Offsets::OFF_OBJECT_DESCRIPTORS), 0);
}

// The unit's descriptor fields, or null (see Unit::Descriptor).
inline const uint8_t *UnitFields(const void *unit) { return Unit::Descriptor(unit); }

} // namespace Object
