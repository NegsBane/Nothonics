#pragma once

#include <Nothonics/Core/StringView.h>
#include <Nothonics/Core/Time.h>

// Dates and times of day: for saves, logs, file names and daily events. To measure how long something takes, use
// Instant, which does not jump when the clock is set.
namespace nt {

// A moment on the wall clock: nanoseconds since 1970-01-01 00:00 UTC, as file times are. Covers 1678 to 2262.
struct Timestamp {
    i64 nanoseconds = 0;

    static Timestamp now();

    constexpr Duration operator-(Timestamp other) const { return {nanoseconds - other.nanoseconds}; }
    constexpr Timestamp operator+(Duration duration) const { return {nanoseconds + duration.nanoseconds}; }
    constexpr Timestamp operator-(Duration duration) const { return {nanoseconds - duration.nanoseconds}; }
    friend constexpr bool operator==(Timestamp, Timestamp) = default;
    friend constexpr bool operator<(Timestamp a, Timestamp b) { return a.nanoseconds < b.nanoseconds; }
};

// A date and time of day as a calendar and clock at some place show it (Gregorian).
struct DateTime {
    i32 year = 1970;
    u32 month = 1; // 1..12
    u32 day = 1;   // 1..31
    u32 hour = 0, minute = 0, second = 0, nanosecond = 0;
    i32 offsetMinutes = 0; // from UTC: +60 for Central Europe in winter

    static DateTime utc(Timestamp time) { return at(time, 0); }
    // In the time zone of the computer or browser, with daylight saving time.
    static DateTime local(Timestamp time) { return at(time, localOffsetMinutes(time)); }
    static DateTime at(Timestamp time, i32 offsetMinutes);
    static i32 localOffsetMinutes(Timestamp time);

    // Overflowing parts carry over: day 32 of January is the first of February.
    Timestamp timestamp() const;
    u32 weekday() const;   // 0: Sunday
    u32 dayOfYear() const; // 1..366

    // ISO 8601: "2026-12-22T08:34:05Z", "2026-12-22T09:34:05.250+01:00", or only the date.
    static bool parse(StringView text, DateTime& time);
    static constexpr usize kTextSize = 40;
    // Without fractions of a second. Returns the length.
    usize print(char (&text)[kTextSize]) const;

    friend constexpr bool operator==(const DateTime&, const DateTime&) = default;
};

constexpr bool isLeapYear(i32 year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }
constexpr u32 daysInMonth(i32 year, u32 month) {
    return month == 2 ? (isLeapYear(year) ? 29u : 28u) : month == 4 || month == 6 || month == 9 || month == 11 ? 30u : 31u;
}
// Days since 1970-01-01.
constexpr i64 daysFromDate(i32 year, u32 month, u32 day) {
    // Years starting in March put the leap day at the end; eras of 400 years repeat.
    const i64 y = static_cast<i64>(year) - (month <= 2 ? 1 : 0);
    const i64 era = (y >= 0 ? y : y - 399) / 400;
    const i64 yearOfEra = y - era * 400;
    const i64 dayOfYear = (153 * (static_cast<i64>(month) + (month > 2 ? -3 : 9)) + 2) / 5 + static_cast<i64>(day) - 1;
    return era * 146097 + yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear - 719468;
}

} // namespace nt
