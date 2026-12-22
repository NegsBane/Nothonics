#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/StringView.h>

// Compact little-endian binary serialization.
namespace nt {

class BinaryWriter {
public:
    BinaryWriter() : BinaryWriter(heapAllocator()) {}
    explicit BinaryWriter(Allocator& allocator) : m_buffer(allocator) {}

    void writeBytes(const void* data, usize size) {
        const u32 offset = m_buffer.size();
        m_buffer.resize(offset + static_cast<u32>(size));
        copyMemory(m_buffer.data() + offset, data, size);
    }

    // Any trivially copyable value, as its in-memory (little-endian) bytes.
    template <typename T>
        requires(kIsTriviallyCopyable<T>)
    void write(const T& value) {
        writeBytes(&value, sizeof(T));
    }

    // Unsigned LEB128: 1 byte for values below 128, up to 10 bytes.
    void writeVarU64(u64 value) {
        while (value >= 0x80) {
            write(static_cast<u8>(value | 0x80));
            value >>= 7;
        }
        write(static_cast<u8>(value));
    }

    // Zigzag-encoded so small negative numbers stay small.
    void writeVarI64(i64 value) { writeVarU64((static_cast<u64>(value) << 1) ^ static_cast<u64>(value >> 63)); }

    // Length-prefixed bytes.
    void writeString(StringView text) {
        writeVarU64(text.size());
        writeBytes(text.data(), text.size());
    }

    Span<const u8> bytes() const { return m_buffer.span(); }
    usize size() const { return m_buffer.size(); }
    void clear() { m_buffer.clear(); }

private:
    Array<u8> m_buffer;
};

// Reads what BinaryWriter wrote. Reading past the end sets failed() and yields zeros; check
// failed() once after reading a whole structure.
class BinaryReader {
public:
    explicit BinaryReader(Span<const u8> data) : m_data(data) {}

    bool readBytes(void* out, usize size) {
        if (m_failed || size > m_data.size() - m_position) {
            m_failed = true;
            zeroMemory(out, size);
            return false;
        }
        copyMemory(out, m_data.data() + m_position, size);
        m_position += size;
        return true;
    }

    template <typename T>
        requires(kIsTriviallyCopyable<T>)
    T read() {
        T value;
        readBytes(&value, sizeof(T));
        return value;
    }

    u64 readVarU64() {
        u64 value = 0;
        for (u32 shift = 0; shift < 64; shift += 7) {
            const u8 byte = read<u8>();
            if (m_failed) {
                return 0;
            }
            value |= static_cast<u64>(byte & 0x7F) << shift;
            if ((byte & 0x80) == 0) {
                return value;
            }
        }
        m_failed = true; // too many continuation bytes
        return 0;
    }

    i64 readVarI64() {
        const u64 zigzag = readVarU64();
        return static_cast<i64>((zigzag >> 1) ^ (0ull - (zigzag & 1)));
    }

    // A view into the source data.
    StringView readString() {
        const u64 length = readVarU64();
        if (m_failed || length > m_data.size() - m_position) {
            m_failed = true;
            return {};
        }
        const StringView text(reinterpret_cast<const char*>(m_data.data() + m_position), static_cast<usize>(length));
        m_position += static_cast<usize>(length);
        return text;
    }

    bool failed() const { return m_failed; }
    void fail() { m_failed = true; } // what was read makes no sense: all that follows is zeros
    usize position() const { return m_position; }
    usize remaining() const { return m_data.size() - m_position; }
    bool atEnd() const { return m_position == m_data.size(); }

private:
    Span<const u8> m_data;
    usize m_position = 0;
    bool m_failed = false;
};

} // namespace nt
