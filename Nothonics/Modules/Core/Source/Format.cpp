#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/TypeTraits.h>

#include "Decimal.h"

namespace nt {
namespace {

constexpr i32 kMaxFloatPrecision = 340; // enough for every digit of any double

struct Output {
    char* buffer;
    usize capacity;
    usize length = 0;

    void put(char c) {
        if (length + 1 < capacity) {
            buffer[length] = c;
        }
        ++length;
    }

    void put(const char* text, usize count) {
        for (usize i = 0; i < count; ++i) {
            put(text[i]);
        }
    }

    void fill(char c, i32 count) {
        for (i32 i = 0; i < count; ++i) {
            put(c);
        }
    }
};

struct Spec {
    bool left = false;
    bool plus = false;
    bool space = false;
    bool zero = false;
    bool alternate = false;
    bool upper = false;
    i32 width = 0;
    i32 precision = -1;
};

// Writes prefix (sign, 0x), padding and body according to the width and flags.
void emit(Output& out, const Spec& spec, const char* prefix, usize prefixLength, i32 leadingZeros, const char* body,
          usize bodyLength) {
    const i32 contentLength = static_cast<i32>(prefixLength + bodyLength) + leadingZeros;
    const i32 padding = spec.width > contentLength ? spec.width - contentLength : 0;
    if (!spec.left && !spec.zero) {
        out.fill(' ', padding);
    }
    out.put(prefix, prefixLength);
    if (!spec.left && spec.zero) {
        out.fill('0', padding);
    }
    out.fill('0', leadingZeros);
    out.put(body, bodyLength);
    if (spec.left) {
        out.fill(' ', padding);
    }
}

usize signPrefix(const Spec& spec, bool negative, char* prefix) {
    if (negative) {
        prefix[0] = '-';
        return 1;
    }
    if (spec.plus) {
        prefix[0] = '+';
        return 1;
    }
    if (spec.space) {
        prefix[0] = ' ';
        return 1;
    }
    return 0;
}

void formatInteger(Output& out, Spec spec, u64 magnitude, bool negative, bool isSigned, u32 base) {
    const char* digitsTable = spec.upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char digits[24];
    usize count = 0;
    const bool isZero = magnitude == 0;
    if (!(isZero && spec.precision == 0)) {
        do {
            digits[count++] = digitsTable[magnitude % base];
            magnitude /= base;
        } while (magnitude != 0);
    }
    for (usize i = 0; i < count / 2; ++i) {
        const char t = digits[i];
        digits[i] = digits[count - 1 - i];
        digits[count - 1 - i] = t;
    }

    char prefix[3];
    usize prefixLength = isSigned ? signPrefix(spec, negative, prefix) : 0;
    if (spec.alternate && base == 16 && !isZero) {
        prefix[prefixLength++] = '0';
        prefix[prefixLength++] = spec.upper ? 'X' : 'x';
    }

    i32 leadingZeros = spec.precision > static_cast<i32>(count) ? spec.precision - static_cast<i32>(count) : 0;
    if (spec.alternate && base == 8 && leadingZeros == 0 && (count == 0 || digits[0] != '0')) {
        leadingZeros = 1;
    }
    if (spec.precision >= 0) {
        spec.zero = false; // an explicit precision disables zero padding for integers
    }
    emit(out, spec, prefix, prefixLength, leadingZeros, digits, count);
}

usize writeUnsigned(char* out, u64 value, i32 minimumDigits = 1) {
    char digits[24];
    i32 count = 0;
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count < minimumDigits) {
        digits[count++] = '0';
    }
    for (i32 i = 0; i < count; ++i) {
        out[i] = digits[count - 1 - i];
    }
    return static_cast<usize>(count);
}

// Digit at position `index` of the exact decimal (0 = first significant digit), '0' outside.
char digitAt(const detail::Decimal& d, i32 index) { return (index >= 0 && index < d.count) ? d.digits[index] : '0'; }

// Fixed notation from the exact decimal value, correctly rounded to `precision` decimals.
usize fixedBody(char* out, detail::Decimal& d, i32 precision, bool alternate) {
    d.round(d.point + precision);
    usize length = 0;
    if (d.point <= 0) {
        out[length++] = '0';
    } else {
        for (i32 i = 0; i < d.point; ++i) {
            out[length++] = digitAt(d, i);
        }
    }
    if (precision > 0 || alternate) {
        out[length++] = '.';
    }
    for (i32 i = 0; i < precision; ++i) {
        out[length++] = digitAt(d, d.point + i);
    }
    return length;
}

// Exponential notation from the exact decimal value, correctly rounded to precision + 1 digits.
usize exponentialBody(char* out, detail::Decimal& d, i32 precision, bool alternate, bool upper) {
    d.round(precision + 1);
    const i32 exponent = d.count == 0 ? 0 : d.point - 1;
    usize length = 0;
    out[length++] = digitAt(d, 0);
    if (precision > 0 || alternate) {
        out[length++] = '.';
    }
    for (i32 i = 1; i <= precision; ++i) {
        out[length++] = digitAt(d, i);
    }
    out[length++] = upper ? 'E' : 'e';
    out[length++] = exponent < 0 ? '-' : '+';
    length += writeUnsigned(out + length, static_cast<u64>(exponent < 0 ? -exponent : exponent), 2);
    return length;
}

void stripTrailingZeros(char* body, usize& length) {
    usize dot = length;
    usize exponentStart = length;
    for (usize i = 0; i < length; ++i) {
        if (body[i] == '.') {
            dot = i;
        } else if (body[i] == 'e' || body[i] == 'E') {
            exponentStart = i;
            break;
        }
    }
    if (dot == length) {
        return;
    }
    usize end = exponentStart;
    while (end > dot + 1 && body[end - 1] == '0') {
        --end;
    }
    if (end == dot + 1) {
        end = dot; // drop the bare decimal point
    }
    const usize removed = exponentStart - end;
    for (usize i = exponentStart; i < length; ++i) {
        body[i - removed] = body[i];
    }
    length -= removed;
}

// %f %e %g on the exact decimal expansion of the double, so every digit matches a correctly
// rounding printf (ties round to even on the exact binary value).
void formatFloat(Output& out, Spec spec, f64 value, char conversion) {
    const bool negative = __builtin_signbit(value) != 0;
    char prefix[2];
    const usize prefixLength = signPrefix(spec, negative, prefix);

    if (__builtin_isnan(value) || __builtin_isinf(value)) {
        spec.zero = false;
        const char* text = __builtin_isnan(value) ? (spec.upper ? "NAN" : "nan") : (spec.upper ? "INF" : "inf");
        emit(out, spec, prefix, prefixLength, 0, text, 3);
        return;
    }

    i32 precision = spec.precision < 0 ? 6 : spec.precision;
    if (precision > kMaxFloatPrecision) {
        precision = kMaxFloatPrecision;
    }

    detail::Decimal decimal;
    decimal.assignFloatBits(bitCast<u64>(value), detail::kFloat64Format);

    char body[kMaxFloatPrecision + 330];
    usize length = 0;
    const char kind = static_cast<char>(conversion | 0x20); // lower case
    if (kind == 'f') {
        length = fixedBody(body, decimal, precision, spec.alternate);
    } else if (kind == 'e') {
        length = exponentialBody(body, decimal, precision, spec.alternate, spec.upper);
    } else { // 'g': choose the style from the exponent after rounding to P significant digits
        const i32 significant = precision == 0 ? 1 : precision;
        decimal.round(significant);
        const i32 exponent = decimal.count == 0 ? 0 : decimal.point - 1;
        if (exponent < significant && exponent >= -4) {
            length = fixedBody(body, decimal, significant - 1 - exponent, spec.alternate);
        } else {
            length = exponentialBody(body, decimal, significant - 1, spec.alternate, spec.upper);
        }
        if (!spec.alternate) {
            stripTrailingZeros(body, length);
        }
    }
    emit(out, spec, prefix, prefixLength, 0, body, length);
}

enum class Length : u8 { Default, Char, Short, Long, LongLong, Size, PtrDiff, Max };

} // namespace

usize formatStringV(char* buffer, usize capacity, const char* format, VaList arguments) {
    Output out{buffer, capacity};

    for (const char* p = format; *p != '\0'; ++p) {
        if (*p != '%') {
            out.put(*p);
            continue;
        }
        ++p;

        Spec spec;
        for (;; ++p) {
            if (*p == '-') spec.left = true;
            else if (*p == '+') spec.plus = true;
            else if (*p == ' ') spec.space = true;
            else if (*p == '0') spec.zero = true;
            else if (*p == '#') spec.alternate = true;
            else break;
        }

        if (*p == '*') {
            spec.width = NT_VA_ARG(arguments, int);
            if (spec.width < 0) {
                spec.left = true;
                spec.width = -spec.width;
            }
            ++p;
        } else {
            while (*p >= '0' && *p <= '9') {
                spec.width = spec.width * 10 + (*p++ - '0');
            }
        }

        if (*p == '.') {
            ++p;
            spec.precision = 0;
            if (*p == '*') {
                spec.precision = NT_VA_ARG(arguments, int);
                if (spec.precision < 0) {
                    spec.precision = -1;
                }
                ++p;
            } else {
                while (*p >= '0' && *p <= '9') {
                    spec.precision = spec.precision * 10 + (*p++ - '0');
                }
            }
        }
        if (spec.left) {
            spec.zero = false;
        }

        Length length = Length::Default;
        switch (*p) {
        case 'h':
            length = p[1] == 'h' ? Length::Char : Length::Short;
            p += p[1] == 'h' ? 2 : 1;
            break;
        case 'l':
            length = p[1] == 'l' ? Length::LongLong : Length::Long;
            p += p[1] == 'l' ? 2 : 1;
            break;
        case 'z': length = Length::Size; ++p; break;
        case 't': length = Length::PtrDiff; ++p; break;
        case 'j': length = Length::Max; ++p; break;
        case 'L': ++p; break; // long double is printed as double
        default: break;
        }

        const char conversion = *p;
        switch (conversion) {
        case 'd':
        case 'i': {
            i64 value = 0;
            switch (length) { // NOLINT(bugprone-branch-clone): some lengths are the same type on some platforms
            case Length::Char: value = static_cast<signed char>(NT_VA_ARG(arguments, int)); break; // NOLINT(bugprone-signed-char-misuse)
            case Length::Short: value = static_cast<short>(NT_VA_ARG(arguments, int)); break;
            case Length::Long: value = NT_VA_ARG(arguments, long); break;
            case Length::LongLong:
            case Length::Max: value = NT_VA_ARG(arguments, long long); break;
            case Length::Size:
            case Length::PtrDiff: value = NT_VA_ARG(arguments, isize); break;
            case Length::Default: value = NT_VA_ARG(arguments, int); break;
            }
            const bool negative = value < 0;
            const u64 magnitude = negative ? 0ull - static_cast<u64>(value) : static_cast<u64>(value);
            formatInteger(out, spec, magnitude, negative, true, 10);
            break;
        }
        case 'u':
        case 'x':
        case 'X':
        case 'o': {
            u64 value = 0;
            switch (length) { // NOLINT(bugprone-branch-clone): some lengths are the same type on some platforms
            case Length::Char: value = static_cast<unsigned char>(NT_VA_ARG(arguments, unsigned)); break;
            case Length::Short: value = static_cast<unsigned short>(NT_VA_ARG(arguments, unsigned)); break;
            case Length::Long: value = NT_VA_ARG(arguments, unsigned long); break;
            case Length::LongLong:
            case Length::Max: value = NT_VA_ARG(arguments, unsigned long long); break;
            case Length::Size:
            case Length::PtrDiff: value = NT_VA_ARG(arguments, usize); break;
            case Length::Default: value = NT_VA_ARG(arguments, unsigned); break;
            }
            spec.upper = conversion == 'X';
            formatInteger(out, spec, value, false, false, conversion == 'u' ? 10 : (conversion == 'o' ? 8 : 16));
            break;
        }
        case 'p': {
            const uptr value = reinterpret_cast<uptr>(NT_VA_ARG(arguments, void*));
            spec.alternate = true;
            formatInteger(out, spec, value, false, false, 16);
            break;
        }
        case 'c': {
            const char c = static_cast<char>(NT_VA_ARG(arguments, int));
            spec.zero = false;
            emit(out, spec, nullptr, 0, 0, &c, 1);
            break;
        }
        case 's': {
            const char* text = NT_VA_ARG(arguments, const char*);
            if (!text) {
                text = "(null)";
            }
            usize textLength = 0;
            while ((spec.precision < 0 || textLength < static_cast<usize>(spec.precision)) && text[textLength] != '\0') {
                ++textLength;
            }
            spec.zero = false;
            emit(out, spec, nullptr, 0, 0, text, textLength);
            break;
        }
        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
        case 'a':
        case 'A':
            spec.upper = conversion == 'F' || conversion == 'E' || conversion == 'G' || conversion == 'A';
            formatFloat(out, spec, NT_VA_ARG(arguments, f64), (conversion == 'a' || conversion == 'A') ? 'g' : conversion);
            break;
        case '%':
            out.put('%');
            break;
        case '\0':
            --p; // format ended after '%'; let the loop terminate
            break;
        default: // unknown conversion: print it verbatim
            out.put('%');
            out.put(conversion);
            break;
        }
    }

    if (capacity > 0) {
        buffer[out.length < capacity ? out.length : capacity - 1] = '\0';
    }
    return out.length;
}

usize formatString(char* buffer, usize capacity, const char* format, ...) {
    VaList arguments;
    NT_VA_START(arguments, format);
    const usize length = formatStringV(buffer, capacity, format, arguments);
    NT_VA_END(arguments);
    return length;
}

} // namespace nt
