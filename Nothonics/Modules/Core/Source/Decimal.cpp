// After the decimal numbers of Go's strconv, copyright 2009 The Go Authors, under the BSD license: see
// THIRD_PARTY_NOTICES.txt.
#include "Decimal.h"

namespace nt::detail {
namespace {

constexpr u32 kMaxShift = 60; // keeps (digit << shift) + carry within 64 bits

// Bits to shift by to move the decimal point by an index amount.
constexpr i32 kPowerTable[] = {1, 3, 6, 9, 13, 16, 19, 23, 26};

} // namespace

void Decimal::trim() {
    while (count > 0 && digits[count - 1] == '0') {
        --count;
    }
    if (count == 0) {
        point = 0;
    }
}

void Decimal::assign(u64 value) {
    char buffer[24];
    i32 n = 0;
    while (value > 0) {
        const u64 next = value / 10;
        buffer[n++] = static_cast<char>('0' + (value - 10 * next));
        value = next;
    }
    count = 0;
    while (n > 0) {
        digits[count++] = buffer[--n];
    }
    point = count;
    truncated = false;
    trim();
}

void Decimal::leftShift(u32 bits) {
    // Multiply from the least significant digit, writing right-aligned into a scratch buffer.
    constexpr i32 kScratch = kMaxDigits + 24;
    char scratch[kScratch];
    i32 write = kScratch;
    u64 carry = 0;
    for (i32 read = count - 1; read >= 0; --read) {
        const u64 value = (static_cast<u64>(digits[read] - '0') << bits) + carry;
        carry = value / 10;
        scratch[--write] = static_cast<char>('0' + (value - carry * 10));
    }
    while (carry > 0) {
        const u64 next = carry / 10;
        scratch[--write] = static_cast<char>('0' + (carry - next * 10));
        carry = next;
    }
    const i32 produced = kScratch - write;
    point += produced - count;
    const i32 kept = produced > kMaxDigits ? kMaxDigits : produced;
    for (i32 i = 0; i < kept; ++i) {
        digits[i] = scratch[write + i];
    }
    for (i32 i = kept; i < produced; ++i) {
        if (scratch[write + i] != '0') {
            truncated = true;
        }
    }
    count = kept;
    trim();
}

void Decimal::rightShift(u32 bits) {
    i32 read = 0;
    i32 write = 0;
    u64 n = 0;
    // Pick up enough leading digits to cover the first shift.
    for (; (n >> bits) == 0; ++read) {
        if (read >= count) {
            if (n == 0) {
                count = 0;
                return;
            }
            while ((n >> bits) == 0) {
                n *= 10;
                ++read;
            }
            break;
        }
        n = n * 10 + static_cast<u64>(digits[read] - '0');
    }
    point -= read - 1;

    const u64 mask = (u64(1) << bits) - 1;
    for (; read < count; ++read) {
        const u64 digit = n >> bits;
        n &= mask;
        digits[write++] = static_cast<char>('0' + digit);
        n = n * 10 + static_cast<u64>(digits[read] - '0');
    }
    while (n > 0) {
        const u64 digit = n >> bits;
        n &= mask;
        if (write < kMaxDigits) {
            digits[write++] = static_cast<char>('0' + digit);
        } else if (digit > 0) {
            truncated = true;
        }
        n *= 10;
    }
    count = write;
    trim();
}

void Decimal::shift(i32 bits) {
    if (count == 0) {
        return;
    }
    if (bits > 0) {
        while (bits > static_cast<i32>(kMaxShift)) {
            leftShift(kMaxShift);
            bits -= static_cast<i32>(kMaxShift);
        }
        leftShift(static_cast<u32>(bits));
    } else if (bits < 0) {
        while (bits < -static_cast<i32>(kMaxShift)) {
            rightShift(kMaxShift);
            bits += static_cast<i32>(kMaxShift);
        }
        rightShift(static_cast<u32>(-bits));
    }
}

bool Decimal::shouldRoundUp(i32 digitCount) const {
    if (digitCount < 0 || digitCount >= count) {
        return false;
    }
    if (digits[digitCount] == '5' && digitCount + 1 == count) {
        // Exactly halfway: round to even, unless digits were truncated (then it is above halfway).
        if (truncated) {
            return true;
        }
        return digitCount > 0 && (digits[digitCount - 1] - '0') % 2 == 1;
    }
    return digits[digitCount] >= '5';
}

void Decimal::round(i32 digitCount) {
    if (digitCount < 0 || digitCount >= count) {
        return;
    }
    if (shouldRoundUp(digitCount)) {
        roundUp(digitCount);
    } else {
        roundDown(digitCount);
    }
}

void Decimal::roundDown(i32 digitCount) {
    if (digitCount < 0 || digitCount >= count) {
        return;
    }
    count = digitCount;
    trim();
}

void Decimal::roundUp(i32 digitCount) {
    if (digitCount < 0 || digitCount >= count) {
        return;
    }
    for (i32 i = digitCount - 1; i >= 0; --i) {
        if (digits[i] < '9') {
            ++digits[i];
            count = i + 1;
            return;
        }
    }
    // All nines: becomes 1 followed by zeros, one place higher.
    digits[0] = '1';
    count = 1;
    ++point;
}

u64 Decimal::roundedInteger() const {
    if (point > 20) {
        return kMaxU64;
    }
    i32 i = 0;
    u64 n = 0;
    for (; i < point && i < count; ++i) {
        n = n * 10 + static_cast<u64>(digits[i] - '0');
    }
    for (; i < point; ++i) {
        n *= 10;
    }
    if (shouldRoundUp(point)) {
        ++n;
    }
    return n;
}

bool Decimal::parse(StringView text) {
    count = 0;
    point = 0;
    negative = false;
    truncated = false;

    usize i = 0;
    if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
        negative = text[i] == '-';
        ++i;
    }

    bool sawDot = false;
    bool sawDigits = false;
    for (; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '.') {
            if (sawDot) {
                return false;
            }
            sawDot = true;
            point = count;
            continue;
        }
        if (c < '0' || c > '9') {
            break;
        }
        sawDigits = true;
        if (c == '0' && count == 0) { // leading zero
            --point;
            continue;
        }
        if (count < kMaxDigits) {
            digits[count++] = c;
        } else if (c != '0') {
            truncated = true;
        }
    }
    if (!sawDigits) {
        return false;
    }
    if (!sawDot) {
        point = count;
    }

    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        i32 sign = 1;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
            sign = text[i] == '-' ? -1 : 1;
            ++i;
        }
        if (i >= text.size() || text[i] < '0' || text[i] > '9') {
            return false;
        }
        i32 exponent = 0;
        for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i) {
            if (exponent < 10000) {
                exponent = exponent * 10 + (text[i] - '0');
            }
        }
        point += exponent * sign;
    }
    if (i != text.size()) {
        return false;
    }
    trim();
    return true;
}

u64 Decimal::toFloatBits(const FloatFormat& format, bool& overflow) {
    overflow = false;
    const i32 maxExponentField = (1 << format.exponentBits) - 1;
    i32 exponent = 0;
    u64 mantissa = 0;

    if (count == 0) {
        exponent = format.bias;
    } else if (point > 310) {
        overflow = true;
    } else if (point < -330) {
        exponent = format.bias; // underflows to zero
    } else {
        // Scale by powers of two until the value is in [0.5, 1).
        while (point > 0) {
            const i32 n = point >= 9 ? 27 : kPowerTable[point];
            shift(-n);
            exponent += n;
        }
        while (point < 0 || (point == 0 && digits[0] < '5')) {
            const i32 n = -point >= 9 ? 27 : kPowerTable[-point];
            shift(n);
            exponent -= n;
        }
        --exponent; // [0.5, 1) -> [1, 2)

        // Below the minimum exponent: denormalize.
        if (exponent < format.bias + 1) {
            const i32 n = format.bias + 1 - exponent;
            shift(-n);
            exponent += n;
        }
        if (exponent - format.bias >= maxExponentField) {
            overflow = true;
        } else {
            shift(static_cast<i32>(1 + format.mantissaBits));
            mantissa = roundedInteger();
            if (mantissa == (u64(2) << format.mantissaBits)) { // rounding carried into a new bit
                mantissa >>= 1;
                ++exponent;
                if (exponent - format.bias >= maxExponentField) {
                    overflow = true;
                }
            }
            if (!overflow && (mantissa & (u64(1) << format.mantissaBits)) == 0) {
                exponent = format.bias; // subnormal
            }
        }
    }

    if (overflow) {
        mantissa = 0;
        exponent = maxExponentField + format.bias;
    }
    u64 bits = mantissa & ((u64(1) << format.mantissaBits) - 1);
    bits |= static_cast<u64>((exponent - format.bias) & maxExponentField) << format.mantissaBits;
    if (negative) {
        bits |= u64(1) << (format.mantissaBits + format.exponentBits);
    }
    return bits;
}

void Decimal::assignFloatBits(u64 bits, const FloatFormat& format) {
    const i32 exponentField = static_cast<i32>((bits >> format.mantissaBits) & ((u64(1) << format.exponentBits) - 1));
    u64 mantissa = bits & ((u64(1) << format.mantissaBits) - 1);
    i32 exponent = exponentField;
    if (exponentField == 0) {
        ++exponent; // subnormal
    } else {
        mantissa |= u64(1) << format.mantissaBits;
    }
    exponent += format.bias;

    assign(mantissa);
    shift(exponent - static_cast<i32>(format.mantissaBits));
    negative = ((bits >> (format.mantissaBits + format.exponentBits)) & 1) != 0;
}

} // namespace nt::detail
