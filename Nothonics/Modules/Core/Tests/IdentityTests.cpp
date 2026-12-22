#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

NT_TEST(Guid, CreatePrintParse) {
    HashMap<Guid, u32> seen;
    char text[Guid::kTextSize + 1];
    for (u32 i = 0; i < 1000; ++i) {
        const Guid guid = Guid::create();
        NT_EXPECT(!guid.isNull() && !seen.contains(guid));
        seen.insert(guid, i);
        guid.print(text);
        NT_EXPECT(text[14] == '4' && (text[19] == '8' || text[19] == '9' || text[19] == 'a' || text[19] == 'b'));
        Guid back;
        NT_EXPECT(Guid::parse(text, back) && back == guid);
    }
    Guid guid;
    NT_EXPECT(Guid::parse("{6BA7B810-9dad-11d1-80b4-00c04fd430c8}", guid));
    NT_EXPECT(guid.high == 0x6ba7b8109dad11d1ull && guid.low == 0x80b400c04fd430c8ull);
    NT_EXPECT(Guid::parse("6ba7b8109dad11d180b400c04fd430c8", guid) && guid.high == 0x6ba7b8109dad11d1ull);
    const char* const bad[] = {"", "6ba7b810-9dad-11d1-80b4-00c04fd430c", "6ba7b810x9dad-11d1-80b4-00c04fd430c8", "6ba7b810-9dad-11d1-80b4-00c04fd430cg", "{6ba7b810-9dad-11d1-80b4-00c04fd430c8"};
    for (const char* b : bad) NT_EXPECT(!Guid::parse(b, guid));
}

NT_TEST(Guid, FromName) {
    const Guid a = Guid::fromName("Textures/Brick.png");
    NT_EXPECT(a == Guid::fromName("Textures/Brick.png") && a != Guid::fromName("Textures/brick.png"));
    NT_EXPECT(Guid::fromName("x", a) != Guid::fromName("x"));
    NT_EXPECT_EQ((a.high >> 12) & 15, 8u);
}

NT_TEST(Guid, SecureRandomBytes) {
    Array<u8> bytes;
    bytes.resize(200000); // more than a browser gives at once
    secureRandomBytes(bytes.data(), bytes.size());
    u32 ones = 0;
    for (const u8 b : bytes) ones += static_cast<u32>(__builtin_popcount(b));
    NT_EXPECT(ones > 795000 && ones < 805000);
}

NT_TEST(Calendar, KnownDates) {
    const DateTime epoch = DateTime::utc({0});
    NT_EXPECT(epoch == DateTime{});
    NT_EXPECT_EQ(epoch.weekday(), 4u); // Thursday
    const DateTime leap = DateTime::utc({951782400ll * 1000000000ll}); // 2000-02-29
    NT_EXPECT(leap.year == 2000 && leap.month == 2 && leap.day == 29 && leap.dayOfYear() == 60 && leap.weekday() == 2);
    const DateTime before = DateTime::utc({-1});
    NT_EXPECT(before.year == 1969 && before.month == 12 && before.day == 31 && before.hour == 23 && before.second == 59 && before.nanosecond == 999999999);
    NT_EXPECT(isLeapYear(2024) && isLeapYear(2000) && !isLeapYear(1900) && !isLeapYear(2026));
}

NT_TEST(Calendar, EveryDayRoundTrips) {
    i32 year = 1700;
    u32 month = 1, day = 1;
    for (i64 days = daysFromDate(1700, 1, 1); year < 2250; ++days) {
        const DateTime t = DateTime::utc({days * 86400000000000ll + 12345});
        NT_REQUIRE(t.year == year && t.month == month && t.day == day);
        NT_REQUIRE(t.timestamp().nanoseconds == days * 86400000000000ll + 12345);
        if (++day > daysInMonth(year, month)) {
            day = 1;
            if (++month > 12) {
                month = 1;
                ++year;
            }
        }
    }
}

NT_TEST(Calendar, OffsetsAndCarry) {
    const DateTime utc{2026, 12, 31, 23, 30, 0, 0, 0};
    const DateTime there = DateTime::at(utc.timestamp(), 90);
    NT_EXPECT(there.year == 2027 && there.month == 1 && there.day == 1 && there.hour == 1 && there.minute == 0);
    NT_EXPECT(there.timestamp() == utc.timestamp());
    NT_EXPECT(DateTime::utc(DateTime{2026, 1, 32}.timestamp()) == (DateTime{2026, 2, 1}));
    NT_EXPECT(DateTime::utc(DateTime{2026, 14, 1}.timestamp()) == (DateTime{2027, 2, 1}));
}

NT_TEST(Calendar, Text) {
    DateTime t;
    char text[DateTime::kTextSize];
    NT_EXPECT(DateTime::parse("2026-12-22T09:34:05.250+01:00", t));
    NT_EXPECT(t.nanosecond == 250000000 && t.offsetMinutes == 60);
    NT_EXPECT_EQ(t.print(text), 25u);
    NT_EXPECT(StringView(text) == "2026-12-22T09:34:05+01:00");
    DateTime::utc(t.timestamp()).print(text);
    NT_EXPECT(StringView(text) == "2026-12-22T08:34:05Z");
    NT_EXPECT(DateTime::parse("2024-02-29", t) && t.day == 29);
    NT_EXPECT(DateTime::parse("2024-02-29 10:20-0330", t) && t.offsetMinutes == -210);
    const char* const bad[] = {"", "2026-02-29", "2026-13-01", "2026-1-1", "2026-01-01T", "2026-01-01T24:00Z", "2026-01-01T10:00Zx", "2026-01-01T10:00:00.Z", "2026-01-01T10:00+1"};
    for (const char* b : bad) NT_EXPECT(!DateTime::parse(b, t));
}

NT_TEST(Calendar, Now) {
    const Timestamp now = Timestamp::now();
    const DateTime utc = DateTime::utc(now), local = DateTime::local(now);
    NT_EXPECT(utc.year >= 2026 && utc.year < 2100);
    NT_EXPECT(local.timestamp() == now && local.offsetMinutes >= -12 * 60 && local.offsetMinutes <= 14 * 60);
    NT_EXPECT((Timestamp::now() - now).seconds() < 5.0);
}
