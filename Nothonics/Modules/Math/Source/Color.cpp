#include <Nothonics/Math/Color.h>

namespace nt {

Vec3 hsvToRgb(Vec3 hsv) {
    const f32 h = modulo(hsv.x, 360.0f) / 60.0f; // sector [0, 6)
    const f32 s = saturate(hsv.y);
    const f32 v = saturate(hsv.z);
    const f32 chroma = v * s;
    const f32 x = chroma * (1.0f - abs(modulo(h, 2.0f) - 1.0f));
    const f32 m = v - chroma;
    Vec3 rgb;
    switch (static_cast<u32>(h)) {
    case 0: rgb = {chroma, x, 0}; break;
    case 1: rgb = {x, chroma, 0}; break;
    case 2: rgb = {0, chroma, x}; break;
    case 3: rgb = {0, x, chroma}; break;
    case 4: rgb = {x, 0, chroma}; break;
    default: rgb = {chroma, 0, x}; break;
    }
    return rgb + Vec3{m};
}

Vec3 rgbToHsv(Vec3 rgb) {
    const f32 maxValue = max(rgb.x, max(rgb.y, rgb.z));
    const f32 minValue = min(rgb.x, min(rgb.y, rgb.z));
    const f32 delta = maxValue - minValue;
    f32 hue = 0.0f;
    if (delta > 0.0f) {
        if (maxValue == rgb.x) {
            hue = 60.0f * modulo((rgb.y - rgb.z) / delta, 6.0f);
        } else if (maxValue == rgb.y) {
            hue = 60.0f * ((rgb.z - rgb.x) / delta + 2.0f);
        } else {
            hue = 60.0f * ((rgb.x - rgb.y) / delta + 4.0f);
        }
    }
    const f32 saturation = maxValue > 0.0f ? delta / maxValue : 0.0f;
    return {hue, saturation, maxValue};
}

} // namespace nt
