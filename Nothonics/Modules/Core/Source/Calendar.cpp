#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/String.h>

namespace nt {

namespace {
constexpr i64 kSecond = 1000000000, kMinute = 60 * kSecond, kDay = 86400 * kSecond;

i64 floorDivide(i64 a, i64 b) { return a / b - (a % b < 0 ? 1 : 0); }

// Exactly `count` digits.
bool digits(StringView text, usize& at, u32 count, u32& value) {
    if (at + count > text.size()) return false;
    value = 0;
    for (u32 i = 0; i < count; ++i) {
        const char c = text[at++];
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<u32>(c - '0');
    }
    return true;
}
bool take(StringView text, usize& at, char c) {
    if (at >= text.size() || text[at] != c) return false;
    ++at;
    return true;
}
} // namespace

DateTime DateTime::at(Timestamp time, i32 offsetMinutes) {
    const i64 days = floorDivide(time.nanoseconds, kDay);
    i64 rest = time.nanoseconds - days * kDay + offsetMinutes * kMinute;
    const i64 carry = floorDivide(rest, kDay);
    rest -= carry * kDay;

    // The inverse of daysFromDate
    const i64 shifted = days + carry + 719468;
    const i64 era = floorDivide(shifted, 146097);
    const i64 dayOfEra = shifted - era * 146097;
    const i64 yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    const i64 dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const i64 month = (5 * dayOfYear + 2) / 153; // from March

    DateTime result;
    result.day = static_cast<u32>(dayOfYear - (153 * month + 2) / 5 + 1);
    result.month = static_cast<u32>(month < 10 ? month + 3 : month - 9);
    result.year = static_cast<i32>(yearOfEra + era * 400 + (result.month <= 2 ? 1 : 0));
    result.hour = static_cast<u32>(rest / (60 * kMinute));
    result.minute = static_cast<u32>(rest / kMinute % 60);
    result.second = static_cast<u32>(rest / kSecond % 60);
    result.nanosecond = static_cast<u32>(rest % kSecond);
    result.offsetMinutes = offsetMinutes;
    return result;
}

Timestamp DateTime::timestamp() const {
    const i64 months = static_cast<i64>(year) * 12 + static_cast<i64>(month) - 1;
    const i64 y = floorDivide(months, 12);
    const i64 days = daysFromDate(static_cast<i32>(y), static_cast<u32>(months - y * 12) + 1, 1) + static_cast<i64>(day) - 1;
    const i64 minutes = static_cast<i64>(hour) * 60 + static_cast<i64>(minute) - offsetMinutes;
    return {days * kDay + minutes * kMinute + static_cast<i64>(second) * kSecond + static_cast<i64>(nanosecond)};
}

u32 DateTime::weekday() const {
    const i64 days = daysFromDate(year, month, day) + 4; // 1970 began on a Thursday
    return static_cast<u32>(days - floorDivide(days, 7) * 7);
}

u32 DateTime::dayOfYear() const { return static_cast<u32>(daysFromDate(year, month, day) - daysFromDate(year, 1, 1)) + 1; }

bool DateTime::parse(StringView text, DateTime& time) {
    DateTime t;
    usize at = 0;
    u32 year = 0;
    if (!digits(text, at, 4, year) || !take(text, at, '-') || !digits(text, at, 2, t.month) || !take(text, at, '-') || !digits(text, at, 2, t.day)) return false;
    t.year = static_cast<i32>(year);
    if (t.month < 1 || t.month > 12 || t.day < 1 || t.day > daysInMonth(t.year, t.month)) return false;
    if (at < text.size()) {
        if (!take(text, at, 'T') && !take(text, at, ' ')) return false;
        if (!digits(text, at, 2, t.hour) || !take(text, at, ':') || !digits(text, at, 2, t.minute)) return false;
        if (take(text, at, ':')) {
            if (!digits(text, at, 2, t.second)) return false;
            if (take(text, at, '.')) {
                u32 unit = 100000000, count = 0;
                for (; at < text.size() && text[at] >= '0' && text[at] <= '9'; ++at, ++count, unit /= 10) t.nanosecond += static_cast<u32>(text[at] - '0') * unit;
                if (count == 0) return false;
            }
        }
        if (t.hour > 23 || t.minute > 59 || t.second > 59) return false;
        if (!take(text, at, 'Z') && at < text.size()) {
            const bool minus = text[at] == '-';
            u32 hours = 0, minutes = 0;
            if (!minus && text[at] != '+') return false;
            ++at;
            if (!digits(text, at, 2, hours)) return false;
            take(text, at, ':');
            if (at < text.size() && !digits(text, at, 2, minutes)) return false;
            if (hours > 23 || minutes > 59) return false;
            t.offsetMinutes = static_cast<i32>(hours * 60 + minutes) * (minus ? -1 : 1);
        }
    }
    if (at != text.size()) return false;
    time = t;
    return true;
}

usize DateTime::print(char (&text)[kTextSize]) const {
    formatString(text, sizeof(text), "%04d-%02u-%02uT%02u:%02u:%02u", year, month, day, hour, minute, second);
    const usize length = stringLength(text);
    const u32 offset = static_cast<u32>(offsetMinutes < 0 ? -offsetMinutes : offsetMinutes);
    if (offset == 0) formatString(text + length, sizeof(text) - length, "Z");
    else formatString(text + length, sizeof(text) - length, "%c%02u:%02u", offsetMinutes < 0 ? '-' : '+', offset / 60, offset % 60);
    return stringLength(text);
}

} // namespace nt
