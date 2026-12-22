#include <Nothonics/Core/Utf.h>

namespace nt {
namespace {

bool isContinuation(u8 byte) { return (byte & 0xC0) == 0x80; }

bool isValidCodePoint(char32_t c) { return c <= 0x10FFFF && (c < 0xD800 || c > 0xDFFF); }

template <typename Unit>
void put(Unit* out, usize capacity, usize& length, Unit unit) {
    if (length < capacity) {
        out[length] = unit;
    }
    ++length;
}

template <typename Unit>
void terminate(Unit* out, usize capacity, usize length) {
    if (length < capacity) {
        out[length] = 0;
    }
}

// Decodes one code point; alid is false for malformed input (which yields U+FFFD).
char32_t decode(StringView text, usize& index, bool& valid) {
    valid = false;
    const u8 b0 = static_cast<u8>(text[index]);
    if (b0 < 0x80) {
        ++index;
        valid = true;
        return b0;
    }

    u32 continuationCount = 0;
    char32_t codePoint = 0;
    u8 low = 0x80;  // allowed range for the second byte (excludes overlongs and surrogates)
    u8 high = 0xBF;
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        continuationCount = 1;
        codePoint = b0 & 0x1F;
    } else if (b0 >= 0xE0 && b0 <= 0xEF) {
        continuationCount = 2;
        codePoint = b0 & 0x0F;
        if (b0 == 0xE0) low = 0xA0;
        if (b0 == 0xED) high = 0x9F;
    } else if (b0 >= 0xF0 && b0 <= 0xF4) {
        continuationCount = 3;
        codePoint = b0 & 0x07;
        if (b0 == 0xF0) low = 0x90;
        if (b0 == 0xF4) high = 0x8F;
    } else {
        ++index;
        return kReplacementCharacter;
    }

    if (index + continuationCount >= text.size()) { // truncated sequence
        ++index;
        return kReplacementCharacter;
    }
    const u8 b1 = static_cast<u8>(text[index + 1]);
    if (b1 < low || b1 > high) {
        ++index;
        return kReplacementCharacter;
    }
    codePoint = (codePoint << 6) | (b1 & 0x3F);
    for (u32 i = 2; i <= continuationCount; ++i) {
        const u8 b = static_cast<u8>(text[index + i]);
        if (!isContinuation(b)) {
            ++index;
            return kReplacementCharacter;
        }
        codePoint = (codePoint << 6) | (b & 0x3F);
    }
    index += continuationCount + 1;
    valid = true;
    return codePoint;
}

} // namespace

char32_t decodeUtf8(StringView text, usize& index) {
    bool valid = false;
    return decode(text, index, valid);
}

u32 encodeUtf8(char32_t codePoint, char out[4]) {
    if (!isValidCodePoint(codePoint)) {
        codePoint = kReplacementCharacter;
    }
    if (codePoint < 0x80) {
        out[0] = static_cast<char>(codePoint);
        return 1;
    }
    if (codePoint < 0x800) {
        out[0] = static_cast<char>(0xC0 | (codePoint >> 6));
        out[1] = static_cast<char>(0x80 | (codePoint & 0x3F));
        return 2;
    }
    if (codePoint < 0x10000) {
        out[0] = static_cast<char>(0xE0 | (codePoint >> 12));
        out[1] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out[2] = static_cast<char>(0x80 | (codePoint & 0x3F));
        return 3;
    }
    out[0] = static_cast<char>(0xF0 | (codePoint >> 18));
    out[1] = static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
    out[2] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
    out[3] = static_cast<char>(0x80 | (codePoint & 0x3F));
    return 4;
}

bool isValidUtf8(StringView text) {
    usize index = 0;
    while (index < text.size()) {
        bool valid = false;
        decode(text, index, valid);
        if (!valid) {
            return false;
        }
    }
    return true;
}

usize codePointCount(StringView text) {
    usize count = 0;
    usize index = 0;
    while (index < text.size()) {
        decodeUtf8(text, index);
        ++count;
    }
    return count;
}

usize utf8ToUtf16(StringView text, char16_t* out, usize capacity) {
    usize length = 0;
    usize index = 0;
    while (index < text.size()) {
        const char32_t c = decodeUtf8(text, index);
        if (c >= 0x10000) {
            const char32_t v = c - 0x10000;
            put(out, capacity, length, static_cast<char16_t>(0xD800 + (v >> 10)));
            put(out, capacity, length, static_cast<char16_t>(0xDC00 + (v & 0x3FF)));
        } else {
            put(out, capacity, length, static_cast<char16_t>(c));
        }
    }
    terminate(out, capacity, length);
    return length;
}

usize utf16ToUtf8(const char16_t* text, usize count, char* out, usize capacity) {
    usize length = 0;
    for (usize i = 0; i < count; ++i) {
        char32_t c = text[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < count && text[i + 1] >= 0xDC00 && text[i + 1] <= 0xDFFF) {
            c = 0x10000 + ((c - 0xD800) << 10) + (text[i + 1] - 0xDC00);
            ++i;
        } else if (c >= 0xD800 && c <= 0xDFFF) {
            c = kReplacementCharacter; // unpaired surrogate
        }
        char bytes[4];
        const u32 n = encodeUtf8(c, bytes);
        for (u32 b = 0; b < n; ++b) {
            put(out, capacity, length, bytes[b]);
        }
    }
    terminate(out, capacity, length);
    return length;
}

usize utf8ToUtf32(StringView text, char32_t* out, usize capacity) {
    usize length = 0;
    usize index = 0;
    while (index < text.size()) {
        put(out, capacity, length, decodeUtf8(text, index));
    }
    terminate(out, capacity, length);
    return length;
}

usize utf32ToUtf8(const char32_t* text, usize count, char* out, usize capacity) {
    usize length = 0;
    for (usize i = 0; i < count; ++i) {
        char bytes[4];
        const u32 n = encodeUtf8(text[i], bytes);
        for (u32 b = 0; b < n; ++b) {
            put(out, capacity, length, bytes[b]);
        }
    }
    terminate(out, capacity, length);
    return length;
}

} // namespace nt
