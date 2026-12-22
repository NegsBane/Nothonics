#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/TypeTraits.h>

#include "Decimal.h"

namespace nt {
namespace {

int digitValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

// Parses an unsigned magnitude (no sign). Fails on empty input, bad digits or overflow.
bool parseMagnitude(StringView text, u32 base, u64& value) {
    if (base == 16 && text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text = text.substr(2);
    }
    if (text.empty() || base < 2 || base > 36) {
        return false;
    }
    u64 result = 0;
    for (char c : text) {
        const int digit = digitValue(c);
        if (digit >= static_cast<int>(base)) {
            return false;
        }
        if (result > (kMaxU64 - static_cast<u64>(digit)) / base) {
            return false;
        }
        result = result * base + static_cast<u64>(digit);
    }
    value = result;
    return true;
}

// inf / infinity / nan with optional sign.
bool parseSpecial(StringView text, f64& value) {
    bool negative = false;
    if (!text.empty() && (text[0] == '+' || text[0] == '-')) {
        negative = text[0] == '-';
        text = text.substr(1);
    }
    if (text.equalsIgnoreCase("inf") || text.equalsIgnoreCase("infinity")) {
        value = negative ? -__builtin_inf() : __builtin_inf();
        return true;
    }
    if (text.equalsIgnoreCase("nan")) {
        value = __builtin_nan("");
        return true;
    }
    return false;
}

// Formats the digits of a decimal (count digits, point position) JavaScript-style.
usize layoutShortest(const detail::Decimal& d, char* out) {
    usize length = 0;
    if (d.negative) {
        out[length++] = '-';
    }
    const i32 k = d.count;
    const i32 n = d.point;
    if (k == 0) {
        out[length++] = '0';
    } else if (k <= n && n <= 21) {
        for (i32 i = 0; i < k; ++i) out[length++] = d.digits[i];
        for (i32 i = k; i < n; ++i) out[length++] = '0';
    } else if (0 < n && n <= 21) {
        for (i32 i = 0; i < n; ++i) out[length++] = d.digits[i];
        out[length++] = '.';
        for (i32 i = n; i < k; ++i) out[length++] = d.digits[i];
    } else if (-6 < n && n <= 0) {
        out[length++] = '0';
        out[length++] = '.';
        for (i32 i = n; i < 0; ++i) out[length++] = '0';
        for (i32 i = 0; i < k; ++i) out[length++] = d.digits[i];
    } else {
        out[length++] = d.digits[0];
        if (k > 1) {
            out[length++] = '.';
            for (i32 i = 1; i < k; ++i) out[length++] = d.digits[i];
        }
        out[length++] = 'e';
        i32 exponent = n - 1;
        out[length++] = exponent < 0 ? '-' : '+';
        if (exponent < 0) exponent = -exponent;
        char reversed[6];
        i32 r = 0;
        do {
            reversed[r++] = static_cast<char>('0' + exponent % 10);
            exponent /= 10;
        } while (exponent > 0);
        while (r > 0) out[length++] = reversed[--r];
    }
    return length;
}

// Shortest digits that round-trip: the smallest p whose correctly rounded p-digit value parses
// back to `bits`. Round-tripping is monotonic in p, so p is found by binary search.
usize printShortestBits(u64 bits, const detail::FloatFormat& format, i32 maxDigits, char* buffer, usize capacity) {
    const u64 signBit = u64(1) << (format.mantissaBits + format.exponentBits);
    const u64 exponentMask = ((u64(1) << format.exponentBits) - 1) << format.mantissaBits;
    const u64 magnitudeBits = bits & ~signBit;
    char text[kShortestBufferSize];
    usize length = 0;

    if ((bits & exponentMask) == exponentMask) {
        const bool isNan = (bits & ((u64(1) << format.mantissaBits) - 1)) != 0;
        const char* special = isNan ? "nan" : ((bits & signBit) ? "-inf" : "inf");
        while (special[length] != '\0') {
            text[length] = special[length];
            ++length;
        }
    } else {
        detail::Decimal exact;
        exact.assignFloatBits(bits, format);
        detail::Decimal best = exact;
        if (exact.count > 0) {
            i32 low = 1;
            i32 high = maxDigits;
            while (low < high) {
                const i32 middle = (low + high) / 2;
                detail::Decimal candidate = exact;
                candidate.round(middle);
                detail::Decimal check = candidate;
                check.negative = false;
                bool overflow = false;
                if (check.toFloatBits(format, overflow) == magnitudeBits) {
                    high = middle;
                } else {
                    low = middle + 1;
                }
            }
            best.round(low);
        }
        length = layoutShortest(best, text);
    }

    if (capacity > 0) {
        const usize copied = length < capacity ? length : capacity - 1;
        for (usize i = 0; i < copied; ++i) {
            buffer[i] = text[i];
        }
        buffer[copied] = '\0';
    }
    return length;
}

} // namespace

bool parseU64(StringView text, u64& value, u32 base) { return parseMagnitude(text, base, value); }

bool parseI64(StringView text, i64& value, u32 base) {
    bool negative = false;
    if (!text.empty() && (text[0] == '+' || text[0] == '-')) {
        negative = text[0] == '-';
        text = text.substr(1);
    }
    u64 magnitude = 0;
    if (!parseMagnitude(text, base, magnitude)) {
        return false;
    }
    if (negative) {
        if (magnitude > static_cast<u64>(kMaxI64) + 1) {
            return false;
        }
        value = static_cast<i64>(0ull - magnitude);
    } else {
        if (magnitude > static_cast<u64>(kMaxI64)) {
            return false;
        }
        value = static_cast<i64>(magnitude);
    }
    return true;
}

bool parseU32(StringView text, u32& value, u32 base) {
    u64 wide = 0;
    if (!parseU64(text, wide, base) || wide > kMaxU32) {
        return false;
    }
    value = static_cast<u32>(wide);
    return true;
}

bool parseI32(StringView text, i32& value, u32 base) {
    i64 wide = 0;
    if (!parseI64(text, wide, base) || wide > kMaxI32 || wide < kMinI32) {
        return false;
    }
    value = static_cast<i32>(wide);
    return true;
}

bool parseF64(StringView text, f64& value) {
    if (parseSpecial(text, value)) {
        return true;
    }
    detail::Decimal decimal;
    if (!decimal.parse(text)) {
        return false;
    }
    bool overflow = false;
    value = bitCast<f64>(decimal.toFloatBits(detail::kFloat64Format, overflow));
    return true;
}

bool parseF32(StringView text, f32& value) {
    f64 special = 0.0;
    if (parseSpecial(text, special)) {
        value = static_cast<f32>(special);
        return true;
    }
    detail::Decimal decimal;
    if (!decimal.parse(text)) {
        return false;
    }
    bool overflow = false;
    value = bitCast<f32>(static_cast<u32>(decimal.toFloatBits(detail::kFloat32Format, overflow)));
    return true;
}

usize printShortest(f64 value, char* buffer, usize capacity) {
    return printShortestBits(bitCast<u64>(value), detail::kFloat64Format, 17, buffer, capacity);
}

usize printShortest(f32 value, char* buffer, usize capacity) {
    return printShortestBits(bitCast<u32>(value), detail::kFloat32Format, 9, buffer, capacity);
}

} // namespace nt
