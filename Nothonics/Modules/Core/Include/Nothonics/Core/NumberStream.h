#pragma once

#include <Nothonics/Core/BinaryStream.h>

// Many numbers of one kind, such as heights or indices, in a file. Each is stored as the difference to the one before, and
// first all lowest bytes, then all second ones: this makes long runs of equal bytes, which the compression of packages turns
// into almost nothing.

namespace nt {

inline constexpr u32 zigzag(u32 difference) { return difference << 1 ^ (0u - (difference >> 31)); }
inline constexpr u32 unzigzag(u32 value) { return value >> 1 ^ (0u - (value & 1)); }

// `at(i)` gives number i, a u32; for negative ones and floats, their bits.
template <typename At>
void writeNumbers(BinaryWriter& out, u32 count, const At& at) {
    Array<u32> values;
    values.resize(count);
    u32 previous = 0, all = 0;
    for (u32 i = 0; i < count; ++i) {
        const u32 value = at(i);
        values[i] = zigzag(value - previous);
        all |= values[i];
        previous = value;
    }
    const u8 bytes = all == 0 ? 0 : static_cast<u8>((39 - __builtin_clz(all)) / 8);
    out.write(bytes);
    Array<u8> plane;
    plane.resize(count);
    for (u32 b = 0; b < bytes; ++b) {
        for (u32 i = 0; i < count; ++i) plane[i] = static_cast<u8>(values[i] >> (b * 8));
        out.writeBytes(plane.data(), count);
    }
}

// Calls set(i, number) for each. False if the data ends before; no memory is taken for numbers that are not there, except
// that equal ones take almost no space: check the count.
template <typename Set>
bool readNumbers(BinaryReader& in, u32 count, const Set& set) {
    const u8 bytes = in.read<u8>();
    if (in.failed() || bytes > 4 || static_cast<u64>(bytes) * count > in.remaining()) return false;
    Array<u32> values;
    values.resize(count);
    for (u32& v : values) v = 0;
    Array<u8> plane;
    plane.resize(count);
    for (u32 b = 0; b < bytes; ++b) {
        in.readBytes(plane.data(), count);
        for (u32 i = 0; i < count; ++i) values[i] |= static_cast<u32>(plane[i]) << (b * 8);
    }
    u32 previous = 0;
    for (u32 i = 0; i < count; ++i) set(i, previous += unzigzag(values[i]));
    return true;
}

} // namespace nt
