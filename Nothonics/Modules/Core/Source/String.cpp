#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/String.h>

namespace nt {

String::String(Allocator& allocator) : m_allocator(&allocator) {}

String::String(const char* text, Allocator& allocator) : m_allocator(&allocator) { append(StringView(text)); }

String::String(StringView text, Allocator& allocator) : m_allocator(&allocator) { append(text); }

String::String(const String& other) : m_allocator(other.m_allocator) { append(other.view()); }

String::String(String&& other) noexcept : m_allocator(other.m_allocator) {
    if (other.isInline()) {
        copyMemory(m_inline, other.m_inline, other.m_size + 1);
        m_size = other.m_size;
    } else {
        m_data = other.m_data;
        m_size = other.m_size;
        m_capacity = other.m_capacity;
        other.m_data = other.m_inline;
        other.m_capacity = kInlineCapacity;
    }
    other.m_size = 0;
    other.m_inline[0] = '\0';
}

String& String::operator=(const String& other) {
    if (this != &other) {
        clear();
        append(other.view());
    }
    return *this;
}

String& String::operator=(String&& other) noexcept {
    if (this != &other) {
        releaseHeap();
        m_allocator = other.m_allocator;
        if (other.isInline()) {
            copyMemory(m_inline, other.m_inline, other.m_size + 1);
            m_data = m_inline;
            m_size = other.m_size;
            m_capacity = kInlineCapacity;
        } else {
            m_data = other.m_data;
            m_size = other.m_size;
            m_capacity = other.m_capacity;
            other.m_data = other.m_inline;
            other.m_capacity = kInlineCapacity;
        }
        other.m_size = 0;
        other.m_inline[0] = '\0';
    }
    return *this;
}

String& String::operator=(StringView text) {
    if (text.data() >= m_data && text.data() <= m_data + m_size) {
        String copy(text, *m_allocator); // text aliases this string
        return *this = nt::move(copy);
    }
    clear();
    return append(text);
}

String::~String() { releaseHeap(); }

String String::format(const char* format, ...) {
    String result;
    VaList arguments;
    NT_VA_START(arguments, format);
    result.appendFormatV(format, arguments);
    NT_VA_END(arguments);
    return result;
}

void String::releaseHeap() {
    if (!isInline()) {
        m_allocator->deallocate(m_data, m_capacity + 1, kDefaultAlignment);
        m_data = m_inline;
        m_capacity = kInlineCapacity;
    }
}

void String::reserve(u32 capacity) {
    if (capacity <= m_capacity) {
        return;
    }
    u32 newCapacity = m_capacity * 2;
    if (newCapacity < capacity) {
        newCapacity = capacity;
    }
    char* storage = static_cast<char*>(m_allocator->allocate(newCapacity + 1, kDefaultAlignment));
    NT_VERIFY(storage != nullptr, "String allocation failed");
    copyMemory(storage, m_data, m_size + 1);
    releaseHeap();
    m_data = storage;
    m_capacity = newCapacity;
}

void String::resize(u32 size, char fill) {
    reserve(size);
    for (u32 i = m_size; i < size; ++i) {
        m_data[i] = fill;
    }
    m_size = size;
    m_data[m_size] = '\0';
}

void String::clear() {
    m_size = 0;
    m_data[0] = '\0';
}

String& String::append(StringView text) {
    if (text.empty()) {
        return *this;
    }
    // text may point into this string; remember its offset across a reallocation.
    const bool aliases = text.data() >= m_data && text.data() <= m_data + m_size;
    const usize offset = aliases ? static_cast<usize>(text.data() - m_data) : 0;
    reserve(m_size + static_cast<u32>(text.size()));
    const char* source = aliases ? m_data + offset : text.data();
    moveMemory(m_data + m_size, source, text.size());
    m_size += static_cast<u32>(text.size());
    m_data[m_size] = '\0';
    return *this;
}

String& String::append(char c) {
    reserve(m_size + 1);
    m_data[m_size++] = c;
    m_data[m_size] = '\0';
    return *this;
}

String& String::appendFormat(const char* format, ...) {
    VaList arguments;
    NT_VA_START(arguments, format);
    appendFormatV(format, arguments);
    NT_VA_END(arguments);
    return *this;
}

String& String::appendFormatV(const char* format, VaList arguments) {
    VaList measure;
    NT_VA_COPY(measure, arguments);
    const usize length = formatStringV(nullptr, 0, format, measure);
    NT_VA_END(measure);
    reserve(m_size + static_cast<u32>(length));
    formatStringV(m_data + m_size, m_capacity - m_size + 1, format, arguments);
    m_size += static_cast<u32>(length);
    return *this;
}

} // namespace nt
