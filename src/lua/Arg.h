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

#include <cstddef>
#include <cstdint>

// The 3.80.2 client's script argument readers (ported from ClassicAPI's
// src/lua/Arg.h), for the functions it generates from API documentation. Each
// reads one argument and, when it is wrong, raises luaL_argerror from a
// function Lua knows no name for:
//   "bad argument #<n> to '?' (<usage>)", or "(<what> - <usage>)"
// where `usage` is the function's whole "Usage: ..." text. A field of a table
// argument is read from the stack slot it is pushed to, and says which:
//   "bad argument #<slot> to '?' (Current Field: [<field>], <what - usage>)"
// The generated wrapper then copies the message into char[200], so every
// message is cut to 199 characters (kErrorCap), and raises it with no
// "file:line:" in front.
//
// A missing argument (nil or none) is the plain usage error unless the reader
// is told it is optional, when it leaves `out` as it was. Secret values (the
// readers' other checks) do not exist here.
//
// The raise is a longjmp, which runs no destructors. A reader raises at once
// unless it is given an Error, which it fills instead, returning false: the
// caller then raises the message once whatever owns memory is gone.
namespace Game::Lua::Arg {

constexpr std::size_t kErrorCap = 199;

// A failed read: an argument error by its parts, or (`arg` 0) a whole
// message in `text`.
struct Error {
    char text[kErrorCap + 1] = {};
    int arg = 0;                 // the stack slot
    const char *field = nullptr; // the Current Field path, or null
    char what[96] = {};          // the problem in front of the usage, or ""
    const char *usage = nullptr;
};

// Raises `text` cut to kErrorCap as the error value, with no position in
// front: 3.80.2 raises the message its pcall caught (lua_error), not
// luaL_error, which would add the Lua caller's "file:line:".
void RaiseMessage(void *L, const char *text);

// Raises `e`'s message, as RaiseMessage, the function named '?'.
void Raise(void *L, const Error &e);

// Raises `e` as luaL_argerror does in a function 3.80.2 does not wrap in a
// pcall (C_CurveUtil's Evaluate*): the running function's name in place of
// '?', the Lua caller's "file:line:" in front, not cut.
void RaiseNamed(void *L, const Error &e);

// "<className>:<method>(): <message>", the error a method raises about its
// own work. 3.80.2 adds a "\nNo Lua Taint" line; there is no taint here.
// Returns false.
bool MethodError(Error &e, const char *className, const char *method, const char *message);

// The usage error (no `what`) at `arg`, as the readers give it.
bool Usage(void *L, int arg, const char *usage, Error *error = nullptr, const char *field = nullptr);

// The usage error with `what` in front of the usage.
bool Fail(void *L, int arg, const char *what, const char *usage, Error *error = nullptr,
          const char *field = nullptr);

// A cstring argument (FUN_140A6DC70): anything lua_isstring takes, numbers
// included (converted in place, as lua_tolstring does), read up to its first
// NUL. Otherwise the usage error. `out` is left as it was for a missing
// optional one.
bool String(void *L, int arg, const char *usage, const char *&out, bool optional = false,
            Error *error = nullptr);

struct Text {
    const char *data = nullptr;
    std::size_t size = 0;
};

// A stringView argument (FUN_140B27EE0): what String takes, kept whole with
// any NUL in it.
bool StringView(void *L, int arg, const char *usage, Text &out, bool optional = false,
                Error *error = nullptr);

// A number argument (FUN_140ACEB10): a number, or a string that reads as one,
// that is finite. Otherwise "must be a finite number - <usage>".
bool FiniteNumber(void *L, int arg, const char *usage, double &out, bool optional = false,
                  Error *error = nullptr);

// An int32 argument (FUN_140A91460, range check FUN_140A65EE0): a number from
// -2147483648 to 2147483647, truncated toward zero. Otherwise "outside of
// expected range -2147483648 to 2147483647 - <usage>".
bool Int32(void *L, int arg, const char *usage, int32_t &out, bool optional = false,
           Error *error = nullptr);

// A uint32 argument (FUN_140A6E2D0): a number from 0 to 4294967295, truncated.
// Otherwise "outside of expected range 0 to 4294967295 - <usage>".
bool UInt32(void *L, int arg, const char *usage, uint32_t &out, bool optional = false,
            Error *error = nullptr);

// A UnitToken argument (FUN_140B296B0): a string is resolved to its GUID
// (Unit::GuidForToken; an unknown token is 0, not an error), a number is a
// token that names no unit (0), and any other type is the usage error. `guid`
// is 0 for a missing optional one.
bool UnitToken(void *L, int arg, const char *usage, uint64_t &guid, bool optional = false,
               Error *error = nullptr);

// A float argument (FUN_140A6DF60): a finite number within +-FLT_MAX. Else
// "must be a finite number" or "outside of expected range -3.402823e+38 to
// 3.402823e+38".
bool FiniteFloat(void *L, int arg, const char *usage, float &out, bool optional = false, Error *error = nullptr);

// A luaIndex argument (FUN_140A6BF10): a number from 0 to 4294967295, else
// "outside of expected range 0 to 4294967295" (also for a non-number). `out`
// is the zero-based index, cvttsd2si32(v - 1), so 0 gives 0xFFFFFFFF and 1.9
// gives 0.
bool Index(void *L, int arg, const char *usage, uint32_t &out, Error *error = nullptr);

// The x64 client's lua_tointeger of a number: a truncating cast to int64, and
// 0x8000000000000000 out of range (NaN included). Readers keep its low bits.
inline int64_t ToInteger64(double value) {
    return value > -9223372036854775808.0 && value < 9223372036854775808.0 ? static_cast<int64_t>(value) : INT64_MIN;
}

// An 8-bit enum argument (ItemQuality FUN_140B33C90, InventoryType
// FUN_140C39D60): anything lua_isnumber takes, truncated as x64 lua_tointeger
// does and then cut to its low byte, that is at most `maxValue`, so 256 reads
// as 0. Anything else is the usage error, with no `what`.
bool Enum8(void *L, int arg, const char *usage, uint8_t maxValue, uint8_t &out, Error *error = nullptr);

// A 32-bit enum argument (PlayerInteractionType FUN_140D7C120): as Enum8, but
// cut to the low 32 bits, so a negative number is out of range.
bool Enum32(void *L, int arg, const char *usage, uint32_t maxValue, uint32_t &out, Error *error = nullptr);

// A bool argument (FUN_140A6CB40): lua_toboolean of any value present, so
// every value but false counts as true.
bool Bool(void *L, int arg, const char *usage, bool &out, bool optional = false, Error *error = nullptr);

// The readers for field `key` of the table at stack `table`, pushed to the
// top for the read and popped after (lua_gettable, so __index runs), so an
// error names that slot. `path` is what Current Field names, `key` itself
// when null; 3.80.2 joins a nested field's path with "," and no space
// (0x140A604E0), as in "breakpointData,significandDivisor".
bool FieldString(void *L, int table, const char *key, const char *usage, const char *&out, bool optional = false,
                 Error *error = nullptr, const char *path = nullptr);
bool FieldFiniteNumber(void *L, int table, const char *key, const char *usage, double &out, bool optional = false,
                       Error *error = nullptr, const char *path = nullptr);
bool FieldBool(void *L, int table, const char *key, const char *usage, bool &out, bool optional = false,
               Error *error = nullptr, const char *path = nullptr);
bool FieldFiniteFloat(void *L, int table, const char *key, const char *usage, float &out, bool optional = false,
                      Error *error = nullptr, const char *path = nullptr);

} // namespace Game::Lua::Arg
