#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>

// Images in main memory, and the file formats they come from.

namespace nt::asset {

enum class SampleType : u8 {
    U8,
    U16, // native byte order
    F32,
};

struct Image {
    u32 width = 0;
    u32 height = 0;
    u32 channels = 4; // 1: gray, 2: gray and alpha, 3: RGB, 4: RGBA
    SampleType type = SampleType::U8;
    Array<u8> pixels; // rows top to bottom, tightly packed

    u32 sampleSize() const { return type == SampleType::U8 ? 1 : type == SampleType::U16 ? 2 : 4; }
    u32 pixelSize() const { return channels * sampleSize(); }
    const u8* at(u32 x, u32 y) const { return pixels.data() + (static_cast<usize>(y) * width + x) * pixelSize(); }
    u8* at(u32 x, u32 y) { return pixels.data() + (static_cast<usize>(y) * width + x) * pixelSize(); }
    // A sample as a float: [0, 1] for the integer types.
    f32 sample(u32 x, u32 y, u32 channel) const;
};

// Changes the channel count and sample type. Gray spreads to RGB, a new alpha channel is opaque, and
// RGB turns to gray by luminance.
void convertImage(Image& image, u32 channels, SampleType type = SampleType::U8);

// The next mip level: half the size, each pixel the average of 2 x 2. `srgb`: color channels hold sRGB
// values, and are averaged as linear light. U8 images.
void halveImage(const Image& image, bool srgb, Image& out);
// Bilinear scaling; shrinking to less than half averages first. U8 images.
void resizeImage(const Image& image, u32 width, u32 height, bool srgb, Image& out);

// How different two pictures of the same size look; by color only, without alpha. U8 images.
struct ImageDifference {
    f32 mean = 1.0f;    // of all samples: 1 is black against white
    f32 changed = 1.0f; // the share of pixels with nothing like them at the same place, or next to it, in the other picture
};
// `tolerance`: how far apart samples of pixels that are alike can be. `marked`, if given, becomes a picture of the
// first one in gray with its changed pixels in red.
ImageDifference compareImages(const Image& a, const Image& b, u32 tolerance = 24, Image* marked = nullptr);

// Any PNG file: every color type and bit depth, palettes, transparency and interlacing. Samples of less
// than 8 bits become U8, and palettes become RGB or RGBA.
bool decodePng(Span<const u8> data, Image& out, String* error = nullptr);
// U8 or U16 images.
void encodePng(const Image& image, Array<u8>& out, CompressionLevel level = CompressionLevel::Fast);

// JPEG with 8 bits per sample: baseline and progressive, any subsampling. Gray files give one channel, all
// others RGB (CMYK is converted without a color profile). An orientation stored by a camera is not applied.
bool decodeJpeg(Span<const u8> data, Image& out, String* error = nullptr);
// U8 images: gray ones stay gray, alpha is left out. quality: 1 to 100, as everywhere. halfColor: colors at half the size,
// which is not seen in pictures, but spoils normals and other numbers.
void encodeJpeg(const Image& image, u32 quality, bool halfColor, Array<u8>& out);
// TGA: palettes, 15 to 32 bit color and gray, with and without run-length compression.
bool decodeTga(Span<const u8> data, Image& out, String* error = nullptr);
// BMP: 1 to 32 bits per pixel, bit masks and run-length compression.
bool decodeBmp(Span<const u8> data, Image& out, String* error = nullptr);
// Radiance HDR (.hdr, RGBE): F32 RGB, linear.
bool decodeHdr(Span<const u8> data, Image& out, String* error = nullptr);

enum class ImageFormat : u8 { Unknown, Png, Jpeg, Tga, Bmp, Hdr };
ImageFormat imageFormat(Span<const u8> data); // by content, not by name
bool decodeImage(Span<const u8> data, Image& out, String* error = nullptr); // any of the above

// The largest image a decoder accepts, in pixels.
inline constexpr u64 kMaxImagePixels = 1u << 28;

} // namespace nt::asset
