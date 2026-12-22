#include <Nothonics/Asset/Image.h>
#include <Nothonics/Cook/Cook.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::cook {

bool cookIcon(Span<const u8> picture, Array<u8>& file, String& problem) {
    asset::Image image;
    if (!asset::decodeImage(picture, image, &problem)) return false;
    asset::convertImage(image, 4);
    if (image.width != image.height) { // a clear border around the longer side
        const u32 side = max(image.width, image.height), left = (side - image.width) / 2, top = (side - image.height) / 2;
        asset::Image square;
        square.width = square.height = side;
        square.pixels.resize(side * side * 4);
        zeroMemory(square.pixels.data(), square.pixels.size());
        for (u32 y = 0; y < image.height; ++y) copyMemory(square.at(left, top + y), image.at(0, y), static_cast<usize>(image.width) * 4);
        image = move(square);
    }
    constexpr u32 kSizes[] = {16, 20, 24, 32, 40, 48, 64, 128, 256};
    constexpr u32 kCount = sizeof(kSizes) / sizeof(kSizes[0]);
    Array<u8> pictures[kCount];
    for (u32 i = 0; i < kCount; ++i) {
        asset::Image small;
        asset::resizeImage(image, kSizes[i], kSizes[i], true, small);
        asset::encodePng(small, pictures[i], CompressionLevel::Default);
    }
    file.clear();
    const auto put = [&](u32 value, u32 bytes) {
        for (u32 b = 0; b < bytes; ++b) file.push(static_cast<u8>(value >> (8 * b)));
    };
    put(0, 2), put(1, 2), put(kCount, 2);
    u32 offset = 6 + 16 * kCount;
    for (u32 i = 0; i < kCount; ++i) {
        put(kSizes[i] % 256, 1), put(kSizes[i] % 256, 1), put(0, 2), put(1, 2), put(32, 2), put(pictures[i].size(), 4), put(offset, 4);
        offset += pictures[i].size();
    }
    for (const Array<u8>& p : pictures) {
        for (const u8 b : p) file.push(b);
    }
    return true;
}

} // namespace nt::cook
