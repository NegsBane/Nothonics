#pragma once

#include <Nothonics/Core/StringView.h>

// Unicode transcoding between UTF-8, UTF-16 and UTF-32. Malformed input (overlong forms,
// surrogates encoded in UTF-8, unpaired UTF-16 surrogates, values above U+10FFFF) decodes to
// U+FFFD REPLACEMENT CHARACTER.
//
// The conversion functions write at most `capacity` code units, null-terminate when there is
// room, and return the number of units the full result needs (excluding the terminator).
namespace nt {

inline constexpr char32_t kReplacementCharacter = 0xFFFD;

// Decodes the code point at text[index] and advances index (by 1 on malformed input).
char32_t decodeUtf8(StringView text, usize& index);

// Encodes a code point (invalid ones as U+FFFD). Returns the byte count, 1 to 4.
u32 encodeUtf8(char32_t codePoint, char out[4]);

bool isValidUtf8(StringView text);

// Number of code points (malformed bytes count as one each).
usize codePointCount(StringView text);

usize utf8ToUtf16(StringView text, char16_t* out, usize capacity);
usize utf16ToUtf8(const char16_t* text, usize length, char* out, usize capacity);
usize utf8ToUtf32(StringView text, char32_t* out, usize capacity);
usize utf32ToUtf8(const char32_t* text, usize length, char* out, usize capacity);

} // namespace nt
