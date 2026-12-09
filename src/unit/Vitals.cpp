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

#include "unit/Vitals.h"

#include "Offsets.h"
#include "unit/Resolve.h"

namespace Unit::Vitals {

namespace {

constexpr int kPowerTypes = 7;

uint32_t U16(const uint8_t *p, unsigned off) { return *reinterpret_cast<const uint16_t *>(p + off); }
uint32_t U32(const uint8_t *p, unsigned off) { return *reinterpret_cast<const uint32_t *>(p + off); }

// The display divisor for `type` (1 for most, 10 for rage / runic power).
uint32_t Divisor(int type) {
    const uint32_t d = *reinterpret_cast<const uint32_t *>(
        static_cast<uintptr_t>(Offsets::VAR_POWER_DISPLAY_DIVISOR_TABLE) + static_cast<uintptr_t>(type) * 4u);
    return d != 0 ? d : 1;
}

uint32_t PredictedHealth(const void *unit) {
    using Fn = uint32_t(__fastcall *)(const void *unit);
    return reinterpret_cast<Fn>(Offsets::FUN_UNIT_GET_HEALTH)(unit);
}

// __thiscall(unit, type) through __fastcall with an unused EDX.
uint32_t PredictedPower(const void *unit, int type) {
    using Fn = uint32_t(__fastcall *)(const void *unit, void *edx, int type);
    return reinterpret_cast<Fn>(Offsets::FUN_UNIT_GET_POWER)(unit, nullptr, type);
}

} // namespace

bool Health(const char *token, bool predicted, Reading &out) {
    const Member m = ResolveMember(token);
    switch (m.source) {
    case MemberSource::Object:
        out.current = predicted ? PredictedHealth(m.object) : U32(m.data, Offsets::OFF_UNIT_FIELD_HEALTH);
        out.max = U32(m.data, Offsets::OFF_UNIT_FIELD_MAXHEALTH);
        return true;
    case MemberSource::Party:
        out.current = U32(m.data, Offsets::OFF_PARTY_MEMBER_HEALTH);
        out.max = U32(m.data, Offsets::OFF_PARTY_MEMBER_MAXHEALTH);
        return true;
    case MemberSource::Raid:
        out.current = U32(m.data, Offsets::OFF_RAID_MEMBER_HEALTH);
        out.max = U32(m.data, Offsets::OFF_RAID_MEMBER_MAXHEALTH);
        return true;
    case MemberSource::None:
        break;
    }
    return false;
}

bool Power(const char *token, int type, bool unmodified, bool predicted, Reading &out) {
    const Member m = ResolveMember(token);
    switch (m.source) {
    case MemberSource::Object: {
        if (type == kActivePowerType)
            type = *(m.data + Offsets::OFF_UNIT_DESCRIPTOR_POWER_TYPE);
        if (type < 0 || type >= kPowerTypes)
            return false;
        out.current = predicted ? PredictedPower(m.object, type)
                                : U32(m.data, Offsets::OFF_UNIT_FIELD_POWER_BASE + type * 4);
        out.max = U32(m.data, Offsets::OFF_UNIT_FIELD_MAXPOWER_BASE + type * 4);
        break;
    }
    case MemberSource::Party: {
        const int stored = *(m.data + Offsets::OFF_PARTY_MEMBER_POWER_TYPE);
        if (type != kActivePowerType && type != stored)
            return false;
        type = stored;
        out.current = U16(m.data, Offsets::OFF_PARTY_MEMBER_POWER);
        out.max = U16(m.data, Offsets::OFF_PARTY_MEMBER_MAXPOWER);
        break;
    }
    case MemberSource::Raid: {
        const int stored = *(m.data + Offsets::OFF_RAID_MEMBER_POWER_TYPE);
        if (type != kActivePowerType && type != stored)
            return false;
        type = stored;
        out.current = U16(m.data, Offsets::OFF_RAID_MEMBER_POWER);
        out.max = U16(m.data, Offsets::OFF_RAID_MEMBER_MAXPOWER);
        break;
    }
    case MemberSource::None:
        return false;
    }
    if (!unmodified && type >= 0 && type < kPowerTypes) {
        const uint32_t d = Divisor(type);
        out.current /= d;
        out.max /= d;
    }
    return true;
}

} // namespace Unit::Vitals
