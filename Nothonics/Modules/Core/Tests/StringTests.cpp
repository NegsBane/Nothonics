#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Test/Test.h>

#if !NT_PLATFORM_WEB
    // Native only: the C runtime serves as an independent reference for the number conversions.
    #include <cstdio>
    #include <cstdlib>
#endif

using namespace nt;

namespace {

bool shortest(f64 value, const char* expected) {
    char buffer[kShortestBufferSize];
    printShortest(value, buffer, sizeof(buffer));
    return StringView(buffer) == StringView(expected);
}

bool formats(const char* expected, const char* format, ...) NT_PRINTF_FORMAT(2, 3);
bool formats(const char* expected, const char* format, ...) {
    char buffer[512];
    VaList arguments;
    NT_VA_START(arguments, format);
    formatStringV(buffer, sizeof(buffer), format, arguments);
    NT_VA_END(arguments);
    return StringView(buffer) == StringView(expected);
}

u64 nextRandom(u64& state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

// Random finite doubles across the whole exponent range, including subnormals.
f64 randomDouble(u64& state) {
    for (;;) {
        const f64 value = bitCast<f64>(nextRandom(state));
        if (!__builtin_isnan(value) && !__builtin_isinf(value)) {
            return value;
        }
    }
}

} // namespace

NT_TEST(StringView, Operations) {
    const StringView text = "  hello world  ";
    NT_EXPECT(text.trimmed() == "hello world");
    NT_EXPECT_EQ(text.find("world"), 8u);
    NT_EXPECT_EQ(text.find('z'), StringView::kNotFound);
    NT_EXPECT(text.trimmed().startsWith("hell"));
    NT_EXPECT(text.trimmed().endsWith("rld"));
    NT_EXPECT(StringView("abc").substr(1) == "bc");
    NT_EXPECT(StringView("abc") < StringView("abd"));
    NT_EXPECT(StringView("Hello").equalsIgnoreCase("hELLO"));
    NT_EXPECT_EQ(StringView("a/b/c").findLast('/'), 3u);
}

NT_TEST(String, OwnershipAndGrowth) {
    String small = "short";
    NT_EXPECT_EQ(small.size(), 5u);
    NT_EXPECT(small == "short");
    String grown = small;
    for (int i = 0; i < 10; ++i) {
        grown += "-more";
    }
    NT_EXPECT_EQ(grown.size(), 55u);
    NT_EXPECT(grown.view().endsWith("-more"));
    NT_EXPECT_EQ(grown.cStr()[grown.size()], '\0');

    String moved = nt::move(grown);
    NT_EXPECT(grown.empty());
    NT_EXPECT_EQ(moved.size(), 55u);

    String formatted = String::format("%s=%d", "x", 42);
    NT_EXPECT(formatted == "x=42");
    formatted.appendFormat(" and %.2f", 3.14159);
    NT_EXPECT(formatted == "x=42 and 3.14");

    String self = "abc";
    self.append(self.view()); // appending a view of itself
    NT_EXPECT(self == "abcabc");
    self = self.view().substr(2, 2);
    NT_EXPECT(self == "ca");
}

NT_TEST(Utf, Transcoding) {
    const char* text = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"; // A é € 😀
    NT_EXPECT(isValidUtf8(text));
    NT_EXPECT_EQ(codePointCount(text), 4u);

    char16_t utf16[16];
    NT_EXPECT_EQ(utf8ToUtf16(text, utf16, 16), 5u); // the emoji is a surrogate pair
    NT_EXPECT_EQ(static_cast<u32>(utf16[3]), 0xD83Du);
    NT_EXPECT_EQ(static_cast<u32>(utf16[4]), 0xDE00u);

    char back[32];
    NT_EXPECT_EQ(utf16ToUtf8(utf16, 5, back, sizeof(back)), 10u);
    NT_EXPECT(StringView(back) == text);

    char32_t utf32[8];
    NT_EXPECT_EQ(utf8ToUtf32(text, utf32, 8), 4u);
    NT_EXPECT_EQ(static_cast<u32>(utf32[3]), 0x1F600u);
    NT_EXPECT_EQ(utf32ToUtf8(utf32, 4, back, sizeof(back)), 10u);

    // Malformed input: overlong '/', encoded surrogate, truncated sequence, stray continuation.
    NT_EXPECT(!isValidUtf8("\xC0\xAF"));
    NT_EXPECT(!isValidUtf8("\xED\xA0\x80"));
    NT_EXPECT(!isValidUtf8("\xE2\x82"));
    NT_EXPECT(!isValidUtf8("\x80"));
    NT_EXPECT(isValidUtf8("\xEF\xBF\xBD")); // U+FFFD itself is valid
    usize index = 0;
    NT_EXPECT_EQ(static_cast<u32>(decodeUtf8("\xC0\xAF", index)), 0xFFFDu);
    NT_EXPECT_EQ(index, 1u);
    // Unpaired UTF-16 surrogate becomes U+FFFD.
    const char16_t lone[] = {0xD800, u'x'};
    NT_EXPECT_EQ(utf16ToUtf8(lone, 2, back, sizeof(back)), 4u);
}

NT_TEST(Name, Interning) {
    const Name a("physics.gravity");
    const Name b(String("physics.") + StringView("gravity"));
    const Name c("render.scale");
    NT_EXPECT(a == b);
    NT_EXPECT(!(a == c));
    NT_EXPECT(a.view() == "physics.gravity");
    NT_EXPECT_EQ(a.cStr()[a.view().size()], '\0');
    NT_EXPECT(Name().isEmpty());
    NT_EXPECT(Name("").isEmpty());
    NT_EXPECT(Name::count() >= 2u);
}

NT_TEST(Number, ParseIntegers) {
    i64 i = 0;
    u64 u = 0;
    NT_EXPECT(parseI64("-9223372036854775808", i) && i == kMinI64);
    NT_EXPECT(!parseI64("9223372036854775808", i));
    NT_EXPECT(parseU64("18446744073709551615", u) && u == kMaxU64);
    NT_EXPECT(!parseU64("18446744073709551616", u));
    NT_EXPECT(parseU64("0xFF", u, 16) && u == 255);
    NT_EXPECT(parseI64("+42", i) && i == 42);
    NT_EXPECT(!parseI64("", i));
    NT_EXPECT(!parseI64("12 ", i));
    NT_EXPECT(!parseU64("-1", u));
    i32 small = 0;
    u32 unsignedSmall = 0;
    NT_EXPECT(!parseI32("2147483648", small));
    NT_EXPECT(parseU32("4294967295", unsignedSmall) && unsignedSmall == kMaxU32);
}

NT_TEST(Number, ParseFloats) {
    f64 value = 0.0;
    NT_EXPECT(parseF64("0.1", value) && value == 0.1);
    NT_EXPECT(parseF64("-1.5e3", value) && value == -1500.0);
    NT_EXPECT(parseF64("1e-320", value) && value == 1e-320); // subnormal
    NT_EXPECT(parseF64("2.2250738585072011e-308", value) && value == 2.2250738585072011e-308);
    NT_EXPECT(parseF64("1.7976931348623157e308", value) && value == 1.7976931348623157e308);
    NT_EXPECT(parseF64("1e400", value) && __builtin_isinf(value));
    NT_EXPECT(parseF64("1e-400", value) && value == 0.0);
    NT_EXPECT(parseF64("Infinity", value) && __builtin_isinf(value));
    NT_EXPECT(parseF64("nan", value) && __builtin_isnan(value));
    NT_EXPECT(parseF64(".5", value) && value == 0.5);
    NT_EXPECT(parseF64("5.", value) && value == 5.0);
    NT_EXPECT(!parseF64("", value));
    NT_EXPECT(!parseF64("1.2.3", value));
    NT_EXPECT(!parseF64("e5", value));
    NT_EXPECT(!parseF64("1e", value));
    // Exactly halfway between 1 and the next double: ties to even -> 1.
    NT_EXPECT(parseF64("1.00000000000000011102230246251565404236316680908203125", value) && value == 1.0);
    f32 single = 0.0f;
    NT_EXPECT(parseF32("0.1", single) && single == 0.1f);
    NT_EXPECT(parseF32("3.4028235e38", single) && single == 3.4028235e38f);
}

NT_TEST(Number, PrintShortest) {
    NT_EXPECT(shortest(0.1, "0.1"));
    NT_EXPECT(shortest(0.1 + 0.2, "0.30000000000000004"));
    NT_EXPECT(shortest(100.0, "100"));
    NT_EXPECT(shortest(1e21, "1e+21"));
    NT_EXPECT(shortest(1e20, "100000000000000000000"));
    NT_EXPECT(shortest(1.5e-7, "1.5e-7"));
    NT_EXPECT(shortest(0.000001, "0.000001"));
    NT_EXPECT(shortest(-2.5, "-2.5"));
    NT_EXPECT(shortest(0.0, "0"));
    NT_EXPECT(shortest(-0.0, "-0"));
    NT_EXPECT(shortest(5e-324, "5e-324"));
    NT_EXPECT(shortest(1.7976931348623157e308, "1.7976931348623157e+308"));
    NT_EXPECT(shortest(9.80665, "9.80665"));
    NT_EXPECT(shortest(__builtin_inf(), "inf"));
    char buffer[kShortestBufferSize];
    printShortest(0.1f, buffer, sizeof(buffer));
    NT_EXPECT(StringView(buffer) == "0.1");
    printShortest(16777217.0f, buffer, sizeof(buffer)); // rounds to 16777216
    NT_EXPECT(StringView(buffer) == "16777216");
}

NT_TEST(Number, RoundTripRandomDoubles) {
    u64 state = 0x9E3779B97F4A7C15ull;
    for (int i = 0; i < 20000; ++i) {
        const f64 value = randomDouble(state);
        char buffer[kShortestBufferSize];
        printShortest(value, buffer, sizeof(buffer));
        f64 parsed = 0.0;
        if (!parseF64(buffer, parsed) || bitCast<u64>(parsed) != bitCast<u64>(value)) {
            NT_EXPECT(false);
            return;
        }
    }
}

NT_TEST(Format, ExactFloats) {
    NT_EXPECT(formats("0.12", "%.2f", 0.125));  // exact tie rounds to even
    NT_EXPECT(formats("0.38", "%.2f", 0.375));  // 0.375 is exact: tie to even
    NT_EXPECT(formats("2", "%.0f", 2.5));
    NT_EXPECT(formats("4", "%.0f", 3.5));
    NT_EXPECT(formats("0.10000000000000001", "%.17g", 0.1));
    NT_EXPECT(formats("0.1000000000000000055511151231257827", "%.34f", 0.1));
    NT_EXPECT(formats("1e+300", "%g", 1e300));
    NT_EXPECT(formats("4.9406564584124654e-324", "%.17g", 5e-324));
    NT_EXPECT(formats("179769313486231570814527423731704356798070567525844996598917476803157260780028538760589558632766878171540458953514382464234321326889464182768467546703537516986049910576551282076245490090389328944075868508455133942304583236903222948165808559332123348274797826204144723168738177180919299881250404026184124858368.000000",
                      "%f", 1.7976931348623157e308));
}

#if !NT_PLATFORM_WEB
NT_TEST(Number, MatchesCRuntimeReference) {
    u64 state = 12345;
    char ours[512];
    char reference[512];
    for (int i = 0; i < 20000; ++i) {
        const f64 value = randomDouble(state);
        // Parsing: our parser vs strtod on the same %.17g text.
        std::snprintf(reference, sizeof(reference), "%.17g", value);
        f64 parsed = 0.0;
        if (!parseF64(reference, parsed) || bitCast<u64>(parsed) != bitCast<u64>(std::strtod(reference, nullptr))) {
            consolePrint(ConsoleStream::Output, "    parse mismatch for %s\n", reference);
            NT_EXPECT(false);
            return;
        }
        // Formatting: our %.17g and %.3e vs the C runtime's.
        const char* formatsToCheck[] = {"%.17g", "%.3e", "%.10f"};
        for (const char* format : formatsToCheck) {
            formatString(ours, sizeof(ours), format, value);
            std::snprintf(reference, sizeof(reference), format, value);
            if (StringView(ours) != StringView(reference)) {
                consolePrint(ConsoleStream::Output, "    format %s mismatch: ours %s, C runtime %s\n", format, ours, reference);
                NT_EXPECT(false);
                return;
            }
        }
    }
}
#endif

NT_TEST(Format, PrecisionLimitsHowFarTextIsRead) {
    // "%.*s" is used on text that is not null-terminated: nothing past the precision may be read.
    char* text = static_cast<char*>(heapAllocator().allocate(3, 1));
    text[0] = 'a';
    text[1] = 'b';
    text[2] = 'c';
    char out[16];
    formatString(out, sizeof(out), "[%.*s]", 3, text);
    NT_EXPECT(StringView(out) == StringView("[abc]"));
    heapAllocator().deallocate(text, 3, 1);
}
