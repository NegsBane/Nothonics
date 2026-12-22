#pragma once

#include <Nothonics/Math/Vector.h>

namespace nt {

// Color in linear space with straight (non-premultiplied) alpha.
struct LinearColor {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 1.0f;

    constexpr Vec3 rgb() const { return {r, g, b}; }
    constexpr bool operator==(const LinearColor&) const = default;
};

inline f32 srgbToLinear(f32 c) { return c <= 0.04045f ? c / 12.92f : pow((c + 0.055f) / 1.055f, 2.4f); }

inline f32 linearToSrgb(f32 c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * pow(c, 1.0f / 2.4f) - 0.055f; }

inline Vec3 srgbToLinear(Vec3 c) { return {srgbToLinear(c.x), srgbToLinear(c.y), srgbToLinear(c.z)}; }
inline Vec3 linearToSrgb(Vec3 c) { return {linearToSrgb(c.x), linearToSrgb(c.y), linearToSrgb(c.z)}; }

// Converts an 8-bit sRGB color (as picked in an image editor) to linear.
inline LinearColor colorFromSrgb8(u8 r, u8 g, u8 b, u8 a = 255) {
    return {srgbToLinear(static_cast<f32>(r) / 255.0f), srgbToLinear(static_cast<f32>(g) / 255.0f),
            srgbToLinear(static_cast<f32>(b) / 255.0f), static_cast<f32>(a) / 255.0f};
}

// 0xRRGGBB in sRGB, as written in CSS or an image editor.
inline LinearColor colorFromHex(u32 rgb) {
    return colorFromSrgb8(static_cast<u8>(rgb >> 16), static_cast<u8>(rgb >> 8), static_cast<u8>(rgb));
}
// 0xRRGGBBAA in sRGB with linear alpha.
inline LinearColor colorFromHexAlpha(u32 rgba) {
    return colorFromSrgb8(static_cast<u8>(rgba >> 24), static_cast<u8>(rgba >> 16), static_cast<u8>(rgba >> 8), static_cast<u8>(rgba));
}

// HSV <-> RGB. Hue in degrees [0, 360), saturation and value in [0, 1]. The conversion is pure
// arithmetic on whatever RGB space it is given; HSV is perceptually meaningful on sRGB-encoded
// values, so colorFromHsv treats its input as sRGB and returns linear.
Vec3 hsvToRgb(Vec3 hsv);
Vec3 rgbToHsv(Vec3 rgb);

inline LinearColor colorFromHsv(f32 hueDegrees, f32 saturation, f32 value, f32 alpha = 1.0f) {
    const Vec3 rgb = srgbToLinear(hsvToRgb({hueDegrees, saturation, value}));
    return {rgb.x, rgb.y, rgb.z, alpha};
}

// Relative luminance (Rec. 709 / sRGB primaries) of a linear color.
constexpr f32 luminance(Vec3 linearRgb) { return 0.2126f * linearRgb.x + 0.7152f * linearRgb.y + 0.0722f * linearRgb.z; }
constexpr f32 luminance(LinearColor c) { return luminance(c.rgb()); }

constexpr LinearColor lerp(LinearColor a, LinearColor b, f32 t) {
    return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), lerp(a.a, b.a, t)};
}
constexpr LinearColor premultiplied(LinearColor c) { return {c.r * c.a, c.g * c.a, c.b * c.a, c.a}; }

} // namespace nt
