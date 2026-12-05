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

// `C_DateAndTime.*` — date math on `CalendarTime` tables, plus the current
// server time and the daily reset.
//
// CalendarTime fields (luaIndex where noted):
//
//   year     full year (e.g. 2026)
//   month    1..12  (luaIndex)
//   monthDay 1..31  (luaIndex)
//   weekday  1..7   (luaIndex; 1 = Sunday)
//   hour     0..23
//   minute   0..59
//   day      always 0
//
// A CalendarTime argument needs every field but `day` as a number, or the
// call raises its usage error. `std::tm` uses other bases (tm_year is years
// since 1900, tm_mon 0..11, tm_wday 0..6); the pack/unpack helpers
// translate. Date math runs in UTC so a DST change never shifts a day.
//
// `GetSecondsUntilWeeklyReset` is omitted: the server sends no weekly reset.

#include "Game.h"
#include "Offsets.h"
#include "Server.h"

#include <cstdint>
#include <ctime>

namespace Time::DateAndTime {

namespace {

constexpr int SECONDS_PER_DAY = 86400;
constexpr int SECONDS_PER_MINUTE = 60;

// Pushes a fresh CalendarTime table.
void PushCalendarTime(void *L, const std::tm &t) {
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldNumber(L, "year",     static_cast<double>(t.tm_year + 1900));
    Game::Lua::SetFieldNumber(L, "month",    static_cast<double>(t.tm_mon + 1));
    Game::Lua::SetFieldNumber(L, "monthDay", static_cast<double>(t.tm_mday));
    Game::Lua::SetFieldNumber(L, "weekday",  static_cast<double>(t.tm_wday + 1));
    Game::Lua::SetFieldNumber(L, "day",      0.0);
    Game::Lua::SetFieldNumber(L, "hour",     static_cast<double>(t.tm_hour));
    Game::Lua::SetFieldNumber(L, "minute",   static_cast<double>(t.tm_min));
}

// A CalendarTime's fields as the table holds them.
struct CalendarTime {
    int year, month, monthDay, weekday, hour, minute;
};

// The numeric field `key` of the table at `idx`; raises `usage` when it's
// missing or not a number.
int RequireField(void *L, int idx, const char *key, const char *usage) {
    Game::Lua::GetField(L, idx, key);
    if (!Game::Lua::IsNumber(L, -1))
        Game::Lua::ArgError(L, idx, usage);
    const int value = static_cast<int>(Game::Lua::ToNumber(L, -1));
    Game::Lua::SetTop(L, -2);
    return value;
}

// The CalendarTime at `idx`; raises `usage` unless it's a table with every
// field.
CalendarTime ReadCalendarTime(void *L, int idx, const char *usage) {
    if (Game::Lua::Type(L, idx) != Game::Lua::TYPE_TABLE)
        Game::Lua::ArgError(L, idx, usage);
    CalendarTime t{};
    t.year = RequireField(L, idx, "year", usage);
    t.month = RequireField(L, idx, "month", usage);
    t.monthDay = RequireField(L, idx, "monthDay", usage);
    t.weekday = RequireField(L, idx, "weekday", usage);
    t.hour = RequireField(L, idx, "hour", usage);
    t.minute = RequireField(L, idx, "minute", usage);
    return t;
}

// `date` + `deltaSec`, through a UTC epoch so month and year rollover land
// right. Pushes the new CalendarTime, or nothing for a date the C runtime
// can't place.
int AdjustAndPush(void *L, const CalendarTime &date, int64_t deltaSec) {
    std::tm in{};
    in.tm_year = date.year - 1900;
    in.tm_mon = date.month - 1;
    in.tm_mday = date.monthDay;
    in.tm_hour = date.hour;
    in.tm_min = date.minute;
    std::time_t epoch = _mkgmtime(&in);
    if (epoch == -1)
        return 0;
    epoch += static_cast<std::time_t>(deltaSec);
    std::tm out{};
    if (gmtime_s(&out, &epoch) != 0)
        return 0;
    PushCalendarTime(L, out);
    return 1;
}

int __cdecl Script_AdjustTimeByDays(void *L) {
    const char *usage = "Usage: local newDate = C_DateAndTime.AdjustTimeByDays(date, days)";
    const CalendarTime date = ReadCalendarTime(L, 1, usage);
    if (!Game::Lua::IsNumber(L, 2))
        return Game::Lua::ArgError(L, 2, usage);
    const int64_t days = static_cast<int64_t>(Game::Lua::ToNumber(L, 2));
    return AdjustAndPush(L, date, days * SECONDS_PER_DAY);
}

int __cdecl Script_AdjustTimeByMinutes(void *L) {
    const char *usage = "Usage: local newDate = C_DateAndTime.AdjustTimeByMinutes(date, minutes)";
    const CalendarTime date = ReadCalendarTime(L, 1, usage);
    if (!Game::Lua::IsNumber(L, 2))
        return Game::Lua::ArgError(L, 2, usage);
    const int64_t minutes = static_cast<int64_t>(Game::Lua::ToNumber(L, 2));
    return AdjustAndPush(L, date, minutes * SECONDS_PER_MINUTE);
}

// `CompareCalendarTime(lhs, rhs)` — 1 when lhs is earlier, -1 when later, 0
// when equal. Field by field from year down to minute, weekday between
// monthDay and hour; a field below its range's start (year before 2000,
// a luaIndex field below 1, a negative hour or minute) on either side is
// skipped.
int __cdecl Script_CompareCalendarTime(void *L) {
    const char *usage =
        "Usage: local comparison = C_DateAndTime.CompareCalendarTime(lhsCalendarTime, rhsCalendarTime)";
    const CalendarTime a = ReadCalendarTime(L, 1, usage);
    const CalendarTime b = ReadCalendarTime(L, 2, usage);
    const int lhs[] = {a.year - 2000, a.month - 1, a.monthDay - 1, a.weekday - 1, a.hour, a.minute};
    const int rhs[] = {b.year - 2000, b.month - 1, b.monthDay - 1, b.weekday - 1, b.hour, b.minute};
    int cmp = 0;
    for (int i = 0; i < 6 && cmp == 0; ++i) {
        if (lhs[i] < 0 || rhs[i] < 0)
            continue;
        if (lhs[i] < rhs[i])
            cmp = 1;
        else if (lhs[i] > rhs[i])
            cmp = -1;
    }
    Game::Lua::PushNumber(L, static_cast<double>(cmp));
    return 1;
}

// `GetCalendarTimeFromEpoch(epoch)` — `epoch` in microseconds since
// 1970-01-01 UTC, as the client's local time.
int __cdecl Script_GetCalendarTimeFromEpoch(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1,
            "Usage: local date = C_DateAndTime.GetCalendarTimeFromEpoch(epoch)");
    std::time_t seconds = static_cast<std::time_t>(Game::Lua::ToNumber(L, 1) / 1000000.0);
    std::tm t{};
    if (localtime_s(&t, &seconds) != 0)
        return 0;
    PushCalendarTime(L, t);
    return 1;
}

int __cdecl Script_GetCurrentCalendarTime(void *L) {
    const int64_t epoch = Time::Server::CurrentEpoch();
    if (epoch <= 0)
        return 0;
    std::time_t e = static_cast<std::time_t>(epoch);
    std::tm t{};
    if (gmtime_s(&t, &e) != 0)
        return 0;
    PushCalendarTime(L, t);
    return 1;
}

// `GetSecondsUntilDailyReset()` — the time left on the client's daily reset
// clock, which the server sets: the same value `GetQuestResetTime` returns.
// 0 before the server has sent it.
int __cdecl Script_GetSecondsUntilDailyReset(void *L) {
    const int32_t nextReset = *reinterpret_cast<const int32_t *>(
        static_cast<uintptr_t>(Offsets::VAR_NEXT_DAILY_RESET_EPOCH));
    int64_t remaining = 0;
    if (nextReset != 0)
        remaining = static_cast<int64_t>(nextReset) - static_cast<int64_t>(std::time(nullptr));
    Game::Lua::PushNumber(L, static_cast<double>(remaining > 0 ? remaining : 0));
    return 1;
}

// `GetServerTimeLocal()` — the server's wall clock read as local time and
// packed as a Unix epoch, so `date(format, GetServerTimeLocal())` prints the
// server's clock.
int __cdecl Script_GetServerTimeLocal(void *L) {
    const int64_t epoch = Time::Server::CurrentEpoch();
    if (epoch <= 0)
        return 0;
    std::time_t e = static_cast<std::time_t>(epoch);
    std::tm t{};
    if (gmtime_s(&t, &e) != 0)
        return 0;
    t.tm_isdst = -1;
    const std::time_t local = std::mktime(&t);
    if (local == -1)
        return 0;
    Game::Lua::PushNumber(L, static_cast<double>(local));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_DateAndTime", "AdjustTimeByDays",
                                     &Script_AdjustTimeByDays);
    Game::Lua::RegisterTableFunction("C_DateAndTime", "AdjustTimeByMinutes",
                                     &Script_AdjustTimeByMinutes);
    Game::Lua::RegisterTableFunction("C_DateAndTime", "CompareCalendarTime",
                                     &Script_CompareCalendarTime);
    Game::Lua::RegisterTableFunction("C_DateAndTime", "GetCalendarTimeFromEpoch",
                                     &Script_GetCalendarTimeFromEpoch);
    Game::Lua::RegisterTableFunction("C_DateAndTime", "GetCurrentCalendarTime",
                                     &Script_GetCurrentCalendarTime);
    Game::Lua::RegisterTableFunction("C_DateAndTime", "GetSecondsUntilDailyReset",
                                     &Script_GetSecondsUntilDailyReset);
    Game::Lua::RegisterTableFunction("C_DateAndTime", "GetServerTimeLocal",
                                     &Script_GetServerTimeLocal);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Time::DateAndTime
