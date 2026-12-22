#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/StringView.h>

namespace nt {

// --- Null-terminated string helpers --------------------------------------------------------------

constexpr usize stringLength(const char* text) {
    usize length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

// Negative, zero or positive by byte value.
constexpr int stringCompare(const char* a, const char* b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return static_cast<int>(static_cast<u8>(*a)) - static_cast<int>(static_cast<u8>(*b));
}

constexpr bool stringEqual(const char* a, const char* b) { return stringCompare(a, b) == 0; }

constexpr bool stringStartsWith(const char* text, const char* prefix) {
    while (*prefix != '\0') {
        if (*text++ != *prefix++) {
            return false;
        }
    }
    return true;
}

// --- String -------------------------------------------------------------------------------------

// An owning, growable, null-terminated UTF-8 string. Strings of up to kInlineCapacity bytes are
// stored inside the object; longer ones allocate from the string's allocator.
class String {
public:
    static constexpr u32 kInlineCapacity = 23;

    String() : String(heapAllocator()) {}
    explicit String(Allocator& allocator);
    String(const char* text, Allocator& allocator = heapAllocator());
    explicit String(StringView text, Allocator& allocator = heapAllocator());
    String(const String& other);
    String(String&& other) noexcept;
    String& operator=(const String& other);
    String& operator=(String&& other) noexcept;
    String& operator=(StringView text);
    String& operator=(const char* text) { return *this = StringView(text); }
    ~String();

    // A new string from printf-style arguments (see formatString).
    static String format(const char* format, ...) NT_PRINTF_FORMAT(1, 2);

    const char* cStr() const { return m_data; }
    char* data() { return m_data; }
    u32 size() const { return m_size; }
    u32 capacity() const { return m_capacity; }
    bool empty() const { return m_size == 0; }
    Allocator& allocator() const { return *m_allocator; }

    StringView view() const { return {m_data, m_size}; }
    operator StringView() const { return view(); }

    char operator[](u32 index) const {
        NT_ASSERT(index < m_size, "String index out of range");
        return m_data[index];
    }
    char& operator[](u32 index) {
        NT_ASSERT(index < m_size, "String index out of range");
        return m_data[index];
    }

    void reserve(u32 capacity);
    void resize(u32 size, char fill = '\0');
    void clear();

    String& append(StringView text);
    String& append(char c);
    String& appendFormat(const char* format, ...) NT_PRINTF_FORMAT(2, 3);
    String& appendFormatV(const char* format, VaList arguments);

    String& operator+=(StringView text) { return append(text); }
    String& operator+=(char c) { return append(c); }

    friend bool operator==(const String& a, StringView b) { return a.view() == b; }
    friend bool operator==(const String& a, const String& b) { return a.view() == b.view(); }
    friend bool operator==(const String& a, const char* b) { return a.view() == StringView(b); }
    friend String operator+(const String& a, StringView b) {
        String result(a);
        result.append(b);
        return result;
    }

private:
    bool isInline() const { return m_data == m_inline; }
    void releaseHeap();

    char* m_data = m_inline;
    u32 m_size = 0;
    u32 m_capacity = kInlineCapacity;
    Allocator* m_allocator;
    char m_inline[kInlineCapacity + 1] = {};
};

template <>
struct Hasher<String> : Hasher<StringView> {};

} // namespace nt
