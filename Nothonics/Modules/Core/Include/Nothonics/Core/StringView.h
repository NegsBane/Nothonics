#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Hash.h>

namespace nt {

// A non-owning view of characters (not necessarily null-terminated). UTF-8 by convention.
class StringView {
public:
    static constexpr usize kNotFound = kMaxUSize;

    constexpr StringView() = default;
    constexpr StringView(const char* text) : m_data(text), m_size(text ? lengthOf(text) : 0) {}
    constexpr StringView(const char* data, usize size) : m_data(data), m_size(size) {}

    constexpr const char* data() const { return m_data; }
    constexpr usize size() const { return m_size; }
    constexpr bool empty() const { return m_size == 0; }
    constexpr const char* begin() const { return m_data; }
    constexpr const char* end() const { return m_data + m_size; }

    constexpr char operator[](usize index) const {
        NT_ASSERT(index < m_size, "StringView index out of range");
        return m_data[index];
    }
    constexpr char front() const { return (*this)[0]; }
    constexpr char back() const { return (*this)[m_size - 1]; }

    constexpr StringView substr(usize offset, usize count = kNotFound) const {
        if (offset > m_size) {
            offset = m_size;
        }
        const usize available = m_size - offset;
        return {m_data + offset, count < available ? count : available};
    }
    [[nodiscard]] constexpr StringView removePrefix(usize count) const { return substr(count); }
    [[nodiscard]] constexpr StringView removeSuffix(usize count) const { return substr(0, count < m_size ? m_size - count : 0); }

    constexpr int compare(StringView other) const {
        const usize common = m_size < other.m_size ? m_size : other.m_size;
        for (usize i = 0; i < common; ++i) {
            if (m_data[i] != other.m_data[i]) {
                return static_cast<u8>(m_data[i]) < static_cast<u8>(other.m_data[i]) ? -1 : 1;
            }
        }
        return m_size == other.m_size ? 0 : (m_size < other.m_size ? -1 : 1);
    }

    constexpr bool startsWith(StringView prefix) const {
        return prefix.m_size <= m_size && substr(0, prefix.m_size).compare(prefix) == 0;
    }
    constexpr bool endsWith(StringView suffix) const {
        return suffix.m_size <= m_size && substr(m_size - suffix.m_size).compare(suffix) == 0;
    }

    constexpr usize find(char c, usize from = 0) const {
        for (usize i = from; i < m_size; ++i) {
            if (m_data[i] == c) {
                return i;
            }
        }
        return kNotFound;
    }

    constexpr usize find(StringView needle, usize from = 0) const {
        if (needle.m_size == 0) {
            return from <= m_size ? from : kNotFound;
        }
        for (usize i = from; i + needle.m_size <= m_size; ++i) {
            if (substr(i, needle.m_size).compare(needle) == 0) {
                return i;
            }
        }
        return kNotFound;
    }

    constexpr usize findLast(char c) const {
        for (usize i = m_size; i > 0; --i) {
            if (m_data[i - 1] == c) {
                return i - 1;
            }
        }
        return kNotFound;
    }

    constexpr bool contains(StringView needle) const { return find(needle) != kNotFound; }

    // Without leading and trailing spaces, tabs, carriage returns and newlines.
    constexpr StringView trimmed() const {
        usize first = 0;
        usize last = m_size;
        while (first < last && isSpace(m_data[first])) {
            ++first;
        }
        while (last > first && isSpace(m_data[last - 1])) {
            --last;
        }
        return {m_data + first, last - first};
    }

    // Case-insensitive comparison for ASCII letters.
    constexpr bool equalsIgnoreCase(StringView other) const {
        if (m_size != other.m_size) {
            return false;
        }
        for (usize i = 0; i < m_size; ++i) {
            if (toLower(m_data[i]) != toLower(other.m_data[i])) {
                return false;
            }
        }
        return true;
    }

    friend constexpr bool operator==(StringView a, StringView b) { return a.compare(b) == 0; }
    friend constexpr bool operator!=(StringView a, StringView b) { return a.compare(b) != 0; }
    friend constexpr bool operator<(StringView a, StringView b) { return a.compare(b) < 0; }
    friend constexpr bool operator<=(StringView a, StringView b) { return a.compare(b) <= 0; }
    friend constexpr bool operator>(StringView a, StringView b) { return a.compare(b) > 0; }
    friend constexpr bool operator>=(StringView a, StringView b) { return a.compare(b) >= 0; }

private:
    static constexpr usize lengthOf(const char* text) {
        usize length = 0;
        while (text[length] != '\0') {
            ++length;
        }
        return length;
    }
    static constexpr bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    static constexpr char toLower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

    const char* m_data = nullptr;
    usize m_size = 0;
};

template <>
struct Hasher<StringView> {
    u64 operator()(StringView text) const { return hash64(text.data(), text.size()); }
};

} // namespace nt
