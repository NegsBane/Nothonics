#pragma once

#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Vector.h>

// Packing floats into small integer formats for vertex data, G-buffers and network messages.
// Layouts match the GPU formats of the same name: the first component is in the lowest bits.
//   unorm: [0, 1] -> [0, 2^n - 1]        snorm: [-1, 1] -> [-(2^(n-1) - 1), 2^(n-1) - 1]
// Inputs are clamped; rounding is to nearest.
namespace nt {

namespace packing_detail {
inline u32 toUnorm(f32 v, f32 scale) { return static_cast<u32>(roundEven(saturate(v) * scale)); }
inline i32 toSnorm(f32 v, f32 scale) { return static_cast<i32>(roundEven(clamp(v, -1.0f, 1.0f) * scale)); }
inline f32 fromSnorm(i32 v, f32 scale) { return max(static_cast<f32>(v) / scale, -1.0f); }
} // namespace packing_detail

inline u32 packUnorm4x8(Vec4 v) {
    using packing_detail::toUnorm;
    return toUnorm(v.x, 255.0f) | (toUnorm(v.y, 255.0f) << 8) | (toUnorm(v.z, 255.0f) << 16) | (toUnorm(v.w, 255.0f) << 24);
}
inline Vec4 unpackUnorm4x8(u32 p) {
    return Vec4{static_cast<f32>(p & 0xFF), static_cast<f32>((p >> 8) & 0xFF), static_cast<f32>((p >> 16) & 0xFF),
                static_cast<f32>(p >> 24)} /
           255.0f;
}

inline u32 packSnorm4x8(Vec4 v) {
    using packing_detail::toSnorm;
    const auto byte = [](i32 x) { return static_cast<u32>(x) & 0xFFu; };
    return byte(toSnorm(v.x, 127.0f)) | (byte(toSnorm(v.y, 127.0f)) << 8) | (byte(toSnorm(v.z, 127.0f)) << 16) |
           (byte(toSnorm(v.w, 127.0f)) << 24);
}
inline Vec4 unpackSnorm4x8(u32 p) {
    using packing_detail::fromSnorm;
    const auto lane = [p](u32 shift) { return static_cast<i32>(static_cast<i8>(static_cast<u8>(p >> shift))); };
    return {fromSnorm(lane(0), 127.0f), fromSnorm(lane(8), 127.0f), fromSnorm(lane(16), 127.0f), fromSnorm(lane(24), 127.0f)};
}

inline u32 packUnorm2x16(Vec2 v) {
    using packing_detail::toUnorm;
    return toUnorm(v.x, 65535.0f) | (toUnorm(v.y, 65535.0f) << 16);
}
inline Vec2 unpackUnorm2x16(u32 p) { return Vec2{static_cast<f32>(p & 0xFFFF), static_cast<f32>(p >> 16)} / 65535.0f; }

inline u32 packSnorm2x16(Vec2 v) {
    using packing_detail::toSnorm;
    return (static_cast<u32>(toSnorm(v.x, 32767.0f)) & 0xFFFFu) | (static_cast<u32>(toSnorm(v.y, 32767.0f)) << 16);
}
inline Vec2 unpackSnorm2x16(u32 p) {
    using packing_detail::fromSnorm;
    return {fromSnorm(static_cast<i16>(static_cast<u16>(p)), 32767.0f), fromSnorm(static_cast<i16>(static_cast<u16>(p >> 16)), 32767.0f)};
}

inline u32 packHalf2x16(Vec2 v) { return static_cast<u32>(floatToHalf(v.x)) | (static_cast<u32>(floatToHalf(v.y)) << 16); }
inline Vec2 unpackHalf2x16(u32 p) { return {halfToFloat(static_cast<u16>(p)), halfToFloat(static_cast<u16>(p >> 16))}; }

// R10G10B10A2_UNORM: 10 bits each for x, y, z and 2 for w.
inline u32 packUnorm1010102(Vec4 v) {
    using packing_detail::toUnorm;
    return toUnorm(v.x, 1023.0f) | (toUnorm(v.y, 1023.0f) << 10) | (toUnorm(v.z, 1023.0f) << 20) | (toUnorm(v.w, 3.0f) << 30);
}
inline Vec4 unpackUnorm1010102(u32 p) {
    return {static_cast<f32>(p & 0x3FF) / 1023.0f, static_cast<f32>((p >> 10) & 0x3FF) / 1023.0f,
            static_cast<f32>((p >> 20) & 0x3FF) / 1023.0f, static_cast<f32>(p >> 30) / 3.0f};
}

// Octahedral unit-vector encoding (Cigolle et al. 2014): folds the octahedron onto the square
// [-1, 1]^2, which spreads precision almost evenly over the sphere. 2x8 bits give ~1.4 degree
// worst-case error; 2x16 bits ~0.005 degrees.
inline Vec2 encodeOctahedral(Vec3 n) {
    const f32 invL1 = 1.0f / (abs(n.x) + abs(n.y) + abs(n.z));
    Vec2 p{n.x * invL1, n.y * invL1};
    if (n.z < 0.0f) {
        const f32 sx = p.x >= 0.0f ? 1.0f : -1.0f;
        const f32 sy = p.y >= 0.0f ? 1.0f : -1.0f;
        p = {(1.0f - abs(p.y)) * sx, (1.0f - abs(p.x)) * sy};
    }
    return p;
}
inline Vec3 decodeOctahedral(Vec2 e) {
    Vec3 n{e.x, e.y, 1.0f - abs(e.x) - abs(e.y)};
    const f32 t = saturate(-n.z);
    n.x += n.x >= 0.0f ? -t : t;
    n.y += n.y >= 0.0f ? -t : t;
    return normalize(n);
}
inline u16 packOctahedral16(Vec3 n) {
    using packing_detail::toSnorm;
    const Vec2 e = encodeOctahedral(n);
    return static_cast<u16>((static_cast<u32>(toSnorm(e.x, 127.0f)) & 0xFFu) | ((static_cast<u32>(toSnorm(e.y, 127.0f)) & 0xFFu) << 8));
}
inline Vec3 unpackOctahedral16(u16 p) {
    using packing_detail::fromSnorm;
    return decodeOctahedral({fromSnorm(static_cast<i8>(static_cast<u8>(p)), 127.0f), fromSnorm(static_cast<i8>(static_cast<u8>(p >> 8)), 127.0f)});
}
inline u32 packOctahedral32(Vec3 n) { return packSnorm2x16(encodeOctahedral(n)); }
inline Vec3 unpackOctahedral32(u32 p) { return decodeOctahedral(unpackSnorm2x16(p)); }

} // namespace nt
