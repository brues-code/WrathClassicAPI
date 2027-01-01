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

#include "lua/Arg.h"

#include "Game.h"
#include "unit/Resolve.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace Game::Lua::Arg {

namespace {

// Where a read is: the stack slot, and the field it holds, if any.
struct Slot {
    int index;
    const char *field;
};

// Records the error, then raises it, or leaves it in `error` and returns false.
bool Record(void *L, const Slot &at, const char *what, const char *usage, Error *error) {
    Error local;
    Error &e = error != nullptr ? *error : local;
    e.text[0] = '\0';
    e.arg = at.index;
    e.field = at.field;
    std::snprintf(e.what, sizeof e.what, "%s", what != nullptr ? what : "");
    e.usage = usage;
    if (error == nullptr)
        Raise(L, e);
    return false;
}

// The longest message RaiseNamed writes (it is not cut to kErrorCap). A fixed
// buffer, as the raise is a longjmp that would leak a std::string.
constexpr std::size_t kMessageMax = 512;

// What goes inside the parentheses of `e`'s message.
void Detail(const Error &e, char (&out)[kMessageMax]) {
    char detail[kMessageMax];
    if (e.what[0] != '\0')
        std::snprintf(detail, sizeof detail, "%s - %s", e.what, e.usage);
    else
        std::snprintf(detail, sizeof detail, "%s", e.usage);
    if (e.field != nullptr)
        std::snprintf(out, sizeof out, "Current Field: [%s], %s", e.field, detail);
    else
        std::snprintf(out, sizeof out, "%s", detail);
}

// 1 when there is a value to read, 0 when there is nothing to read (missing
// and optional), -1 when the read failed (missing and required).
int Present(void *L, const Slot &at, const char *usage, bool optional, Error *error) {
    if (Type(L, at.index) > TYPE_NIL)
        return 1;
    if (optional)
        return 0;
    Record(L, at, nullptr, usage, error);
    return -1;
}

bool ReadFiniteNumber(void *L, const Slot &at, const char *usage, double &out, bool optional, Error *error) {
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    const double v = IsNumber(L, at.index) ? ToNumber(L, at.index) : NAN;
    if (!std::isfinite(v))
        return Record(L, at, "must be a finite number", usage, error);
    out = v;
    return true;
}

bool ReadFiniteFloat(void *L, const Slot &at, const char *usage, float &out, bool optional, Error *error) {
    double v = 0.0;
    if (!ReadFiniteNumber(L, at, usage, v, optional, error))
        return false;
    if (Type(L, at.index) <= TYPE_NIL)
        return true; // optional and absent
    if (!(v >= -FLT_MAX && v <= FLT_MAX)) {
        char what[96];
        std::snprintf(what, sizeof what, "outside of expected range %e to %e", -FLT_MAX, FLT_MAX);
        return Record(L, at, what, usage, error);
    }
    out = static_cast<float>(v);
    return true;
}

bool ReadString(void *L, const Slot &at, const char *usage, const char *&out, bool optional, Error *error) {
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    if (!IsString(L, at.index))
        return Record(L, at, nullptr, usage, error);
    out = ToString(L, at.index);
    return true;
}

bool ReadBool(void *L, const Slot &at, const char *usage, bool &out, bool optional, Error *error) {
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    out = ToBoolean(L, at.index) != 0;
    return true;
}

// Pushes field `key` of the table at stack `table` to the top (lua_gettable,
// so __index runs), reads it there with `read`, and pops it.
template <typename Read>
bool ReadField(void *L, int table, const char *key, const char *path, Read read) {
    PushString(L, key);
    GetTable(L, table);
    const bool ok = read(Slot{GetTop(L), path != nullptr ? path : key});
    SetTop(L, -2);
    return ok;
}

} // namespace

void RaiseMessage(void *L, const char *text) {
    char capped[kErrorCap + 1];
    std::snprintf(capped, sizeof capped, "%s", text);
    PushString(L, capped);
    RawError(L);
}

void Raise(void *L, const Error &e) {
    if (e.arg == 0) {
        RaiseMessage(L, e.text);
        return;
    }
    char detail[kMessageMax];
    Detail(e, detail);
    char text[kMessageMax];
    std::snprintf(text, sizeof text, "bad argument #%d to '?' (%s)", e.arg, detail);
    RaiseMessage(L, text);
}

// luaL_argerror (0x0084F8B0) names the running function and puts the Lua
// caller's position in front.
void RaiseNamed(void *L, const Error &e) {
    if (e.arg == 0) {
        Game::Lua::Error(L, "%s", e.text);
        return;
    }
    char detail[kMessageMax];
    Detail(e, detail);
    ArgError(L, e.arg, detail);
}

bool MethodError(Error &e, const char *className, const char *method, const char *message) {
    std::snprintf(e.text, sizeof e.text, "%s:%s(): %s", className, method, message);
    e.arg = 0;
    return false;
}

bool Usage(void *L, int arg, const char *usage, Error *error, const char *field) {
    return Record(L, Slot{arg, field}, nullptr, usage, error);
}

bool Fail(void *L, int arg, const char *what, const char *usage, Error *error, const char *field) {
    return Record(L, Slot{arg, field}, what, usage, error);
}

bool String(void *L, int arg, const char *usage, const char *&out, bool optional, Error *error) {
    return ReadString(L, Slot{arg, nullptr}, usage, out, optional, error);
}

bool StringView(void *L, int arg, const char *usage, Text &out, bool optional, Error *error) {
    const Slot at{arg, nullptr};
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    if (!IsString(L, arg))
        return Record(L, at, nullptr, usage, error);
    unsigned int size = 0;
    out.data = ToLString(L, arg, &size); // converts a number in place, as lua_tolstring does
    out.size = size;
    return true;
}

bool FiniteNumber(void *L, int arg, const char *usage, double &out, bool optional, Error *error) {
    return ReadFiniteNumber(L, Slot{arg, nullptr}, usage, out, optional, error);
}

bool Int32(void *L, int arg, const char *usage, int32_t &out, bool optional, Error *error) {
    const Slot at{arg, nullptr};
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    const double v = IsNumber(L, arg) ? ToNumber(L, arg) : NAN;
    if (!(v >= -2147483648.0 && v <= 2147483647.0))
        return Record(L, at, "outside of expected range -2147483648 to 2147483647", usage, error);
    out = static_cast<int32_t>(v);
    return true;
}

bool UInt32(void *L, int arg, const char *usage, uint32_t &out, bool optional, Error *error) {
    const Slot at{arg, nullptr};
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    const double v = IsNumber(L, arg) ? ToNumber(L, arg) : NAN;
    if (!(v >= 0.0 && v <= 4294967295.0))
        return Record(L, at, "outside of expected range 0 to 4294967295", usage, error);
    out = static_cast<uint32_t>(v);
    return true;
}

bool UnitToken(void *L, int arg, const char *usage, uint64_t &guid, bool optional, Error *error) {
    const Slot at{arg, nullptr};
    guid = 0;
    const int present = Present(L, at, usage, optional, error);
    if (present <= 0)
        return present == 0;
    const int type = Type(L, arg);
    if (type != TYPE_NUMBER && type != TYPE_STRING)
        return Record(L, at, nullptr, usage, error);
    if (type == TYPE_STRING)
        guid = Unit::GuidForToken(ToString(L, arg));
    return true;
}

bool FiniteFloat(void *L, int arg, const char *usage, float &out, bool optional, Error *error) {
    return ReadFiniteFloat(L, Slot{arg, nullptr}, usage, out, optional, error);
}

bool Index(void *L, int arg, const char *usage, uint32_t &out, Error *error) {
    const Slot at{arg, nullptr};
    const double v = IsNumber(L, arg) ? ToNumber(L, arg) : NAN;
    if (!(v >= 0.0 && v <= 4294967295.0))
        return Record(L, at, "outside of expected range 0 to 4294967295", usage, error);
    // cvttsd2si into 32 bits: out of int32 range is 0x80000000.
    const double zeroBased = v - 1.0;
    const int32_t i =
        zeroBased >= -2147483648.0 && zeroBased < 2147483648.0 ? static_cast<int32_t>(zeroBased) : INT32_MIN;
    out = static_cast<uint32_t>(i);
    return true;
}

bool Enum8(void *L, int arg, const char *usage, uint8_t maxValue, uint8_t &out, Error *error) {
    const Slot at{arg, nullptr};
    if (Present(L, at, usage, false, error) < 0)
        return false;
    if (!IsNumber(L, arg))
        return Record(L, at, nullptr, usage, error);
    // The reader keeps the low byte.
    const uint8_t value = static_cast<uint8_t>(ToInteger64(ToNumber(L, arg)));
    if (value > maxValue)
        return Record(L, at, nullptr, usage, error);
    out = value;
    return true;
}

bool Enum32(void *L, int arg, const char *usage, uint32_t maxValue, uint32_t &out, Error *error) {
    const Slot at{arg, nullptr};
    if (Present(L, at, usage, false, error) < 0)
        return false;
    if (!IsNumber(L, arg))
        return Record(L, at, nullptr, usage, error);
    const uint32_t value = static_cast<uint32_t>(ToInteger64(ToNumber(L, arg)));
    if (value > maxValue)
        return Record(L, at, nullptr, usage, error);
    out = value;
    return true;
}

bool Bool(void *L, int arg, const char *usage, bool &out, bool optional, Error *error) {
    return ReadBool(L, Slot{arg, nullptr}, usage, out, optional, error);
}

bool FieldString(void *L, int table, const char *key, const char *usage, const char *&out, bool optional,
                 Error *error, const char *path) {
    return ReadField(L, table, key, path,
                     [&](const Slot &at) { return ReadString(L, at, usage, out, optional, error); });
}

bool FieldFiniteNumber(void *L, int table, const char *key, const char *usage, double &out, bool optional,
                       Error *error, const char *path) {
    return ReadField(L, table, key, path,
                     [&](const Slot &at) { return ReadFiniteNumber(L, at, usage, out, optional, error); });
}

bool FieldBool(void *L, int table, const char *key, const char *usage, bool &out, bool optional, Error *error,
               const char *path) {
    return ReadField(L, table, key, path,
                     [&](const Slot &at) { return ReadBool(L, at, usage, out, optional, error); });
}

bool FieldFiniteFloat(void *L, int table, const char *key, const char *usage, float &out, bool optional,
                      Error *error, const char *path) {
    return ReadField(L, table, key, path,
                     [&](const Slot &at) { return ReadFiniteFloat(L, at, usage, out, optional, error); });
}

} // namespace Game::Lua::Arg
