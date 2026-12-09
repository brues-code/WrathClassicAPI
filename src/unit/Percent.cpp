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

// `UnitHealthPercent(unit [, usePredicted, curve])` and
// `UnitPowerPercent(unitToken [, powerType, unmodified, curve])`, as the
// 3.80.2 client has them (0x140E38DE0 / 0x140E41E10).
//
//   - The percent is current / max, 0 to 1, and 0 when max is 0 (an unknown
//     unit included). Health divides in double, power in float; either way the
//     result is a float. Without a curve it is pushed as a number; with one,
//     the curve's value at it (a number, or a ColorMixin for a colour curve).
//   - The values are UnitHealth's and UnitPower's (unit/Vitals): the live
//     unit, else the group roster for a member out of range. usePredicted
//     (default true) reads current health as UnitHealth does, the client's
//     prediction while the predictedHealth CVar is on; false reads the
//     server's value. Power reads as UnitPower does, divided per side by the
//     display divisor (rage and runic power) unless `unmodified`.
//   - powerType: nil is the unit's active type; else a number whose low byte
//     is 0 to 29 (3.80.2's PowerType reader 0x140B0AC20; this client has 0 to
//     6, the rest read as 0), any other value the usage error.
//   - The unit is a string, or a number read as one (lua_tolstring, 3.80.2's
//     0x140E4E080); nil is the usage error, any other type "Expected a
//     string. - <usage>".
//   - Neither is wrapped in a pcall there, so the argument errors name the
//     function and carry the caller's position (Arg::RaiseNamed).

#include "Game.h"
#include "curve/Curve.h"
#include "lua/Arg.h"
#include "unit/Vitals.h"

#include <cstdint>

namespace Unit::Percent {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;

constexpr int kMaxPowerType = 29;

bool UnitArg(void *L, const char *usage, const char *&token, Arg::Error &e) {
    const int type = Lua::Type(L, 1);
    if (type <= Lua::TYPE_NIL)
        return Arg::Usage(L, 1, usage, &e);
    if (type != Lua::TYPE_STRING && type != Lua::TYPE_NUMBER)
        return Arg::Fail(L, 1, "Expected a string.", usage, &e);
    token = Lua::ToString(L, 1);
    return true;
}

// An optional curve of either kind at `slot`: nil leaves `out` null.
bool CurveArg(void *L, int slot, const char *usage, const Curve::Base *&out, Arg::Error &e) {
    out = nullptr;
    if (Lua::Type(L, slot) <= Lua::TYPE_NIL)
        return true;
    out = Curve::ToAny(L, slot);
    return out != nullptr || Arg::Usage(L, slot, usage, &e);
}

// An optional PowerType: nil is the active type; else lua_tointeger's low byte, 0 to 29.
bool PowerTypeArg(void *L, int slot, const char *usage, int &out, Arg::Error &e) {
    out = Unit::Vitals::kActivePowerType;
    if (Lua::Type(L, slot) <= Lua::TYPE_NIL)
        return true;
    if (!Lua::IsNumber(L, slot))
        return Arg::Usage(L, slot, usage, &e);
    const double v = Lua::ToNumber(L, slot);
    const int64_t whole = v > -9223372036854775808.0 && v < 9223372036854775808.0 ? static_cast<int64_t>(v)
                                                                                   : INT64_MIN;
    const uint8_t byte = static_cast<uint8_t>(whole);
    if (byte > kMaxPowerType)
        return Arg::Usage(L, slot, usage, &e);
    out = byte;
    return true;
}

void Push(void *L, float percent, const Curve::Base *curve) {
    if (curve != nullptr)
        curve->PushEvaluated(L, percent);
    else
        Lua::PushNumber(L, percent);
}

int __cdecl Script_UnitHealthPercent(void *L) {
    constexpr const char *kUsage = "Usage: local result = UnitHealthPercent(unit [, usePredicted, curve])";
    Arg::Error e;
    const char *token = nullptr;
    bool predicted = true;
    const Curve::Base *curve = nullptr;
    if (!UnitArg(L, kUsage, token, e) || !Arg::Bool(L, 2, kUsage, predicted, true, &e) ||
        !CurveArg(L, 3, kUsage, curve, e)) {
        Arg::RaiseNamed(L, e);
        return 0;
    }
    Unit::Vitals::Reading r;
    double percent = 0.0;
    if (Unit::Vitals::Health(token, predicted, r) && r.max != 0)
        percent = static_cast<double>(r.current) / static_cast<double>(r.max);
    Push(L, static_cast<float>(percent), curve);
    return 1;
}

int __cdecl Script_UnitPowerPercent(void *L) {
    constexpr const char *kUsage =
        "Usage: local result = UnitPowerPercent(unitToken [, powerType, unmodified, curve])";
    Arg::Error e;
    const char *token = nullptr;
    int type = Unit::Vitals::kActivePowerType;
    bool unmodified = false;
    const Curve::Base *curve = nullptr;
    if (!UnitArg(L, kUsage, token, e) || !PowerTypeArg(L, 2, kUsage, type, e) ||
        !Arg::Bool(L, 3, kUsage, unmodified, true, &e) || !CurveArg(L, 4, kUsage, curve, e)) {
        Arg::RaiseNamed(L, e);
        return 0;
    }
    Unit::Vitals::Reading r;
    float percent = 0.0f;
    if (Unit::Vitals::Power(token, type, unmodified, true, r) && r.max != 0)
        percent = static_cast<float>(r.current) / static_cast<float>(r.max);
    Push(L, percent, curve);
    return 1;
}

void RegisterLuaFunctions() {
    Lua::RegisterGlobalFunction("UnitHealthPercent", &Script_UnitHealthPercent);
    Lua::RegisterGlobalFunction("UnitPowerPercent", &Script_UnitPowerPercent);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::Percent
