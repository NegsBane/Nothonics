#pragma once

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Test/Test.h>

// Golden images: pictures of what tests drew when somebody last looked at them and found them right. Later runs have
// to look the same, on any GPU, with Vulkan and with WebGPU.
//
//   NT_EXPECT_GOLDEN(image, "forward");   // Tests/Golden/forward.png of the module
//
// When a picture is meant to change, run the test program with the environment variable NT_UPDATE_GOLDEN=1, look at the
// new files, and commit them. When a comparison fails, RenderTestOutput has the picture and its difference;
// on the Web, the output has a link to the picture, for the address bar of a browser.
// For modules that use Asset; a header, so that the others need not.

// Defined by the build for modules with a folder Tests/Golden: on the desktop its path, on the Web what it has.
#if NT_PLATFORM_WEB
namespace nt::test {
struct GoldenFile {
    const char* name;
    const unsigned char* data;
    u32 size;
};
Span<const GoldenFile> goldenFiles();
} // namespace nt::test
#elif !defined(NT_GOLDEN_FOLDER)
#error "The module needs a folder Tests/Golden"
#endif

namespace nt::test {

// Pictures are kept no wider than this. Making both small also averages noise away.
inline constexpr u32 kGoldenWidth = 320;

struct GoldenTolerance {
    f32 mean = 0.012f;    // three steps of 255 for every pixel
    f32 changed = 0.004f; // one pixel of 250
};

#if NT_PLATFORM_WEB
inline void printPicture(const asset::Image& picture) {
    Array<u8> png;
    asset::encodePng(picture, png, CompressionLevel::Best);
    const char* const digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    String link = "    data:image/png;base64,";
    for (u32 i = 0; i < png.size(); i += 3) {
        const u32 left = png.size() - i;
        const u32 bits = static_cast<u32>(png[i]) << 16 | (left > 1 ? static_cast<u32>(png[i + 1]) << 8 : 0) | (left > 2 ? static_cast<u32>(png[i + 2]) : 0);
        link += digits[bits >> 18];
        link += digits[bits >> 12 & 63];
        link += left > 1 ? digits[bits >> 6 & 63] : '=';
        link += left > 2 ? digits[bits & 63] : '=';
    }
    link += "\n";
    consoleWrite(ConsoleStream::Output, link.cStr(), link.size());
}
#endif

inline bool expectGolden(Context& context, const asset::Image& picture, const char* name, const char* file, int line, GoldenTolerance allowed = {}) {
    using asset::Image;
    Image actual = picture, golden;
    if (actual.width == 0 || actual.type != asset::SampleType::U8) return context.check(false, name, file, line);
    asset::convertImage(actual, 3);
    if (actual.width > kGoldenWidth) {
        Image small;
        asset::resizeImage(actual, kGoldenWidth, max(actual.height * kGoldenWidth / actual.width, 1u), true, small);
        actual = move(small);
    }
#if NT_PLATFORM_WEB
    Span<const u8> bytes;
    for (const GoldenFile& f : goldenFiles()) {
        if (stringEqual(f.name, name)) bytes = {f.data, f.size};
    }
    const char* const where = name;
#else
    Array<u8> bytes;
    const String path = String::format("%s/%s.png", NT_GOLDEN_FOLDER, name);
    const char* const where = path.cStr();
    String update;
    if (platform::environmentVariable("NT_UPDATE_GOLDEN", update) && update == "1") {
        asset::encodePng(actual, bytes, CompressionLevel::Best);
        consolePrint(ConsoleStream::Output, "    New golden image: %s\n", where);
        return context.check(platform::writeFile(where, bytes.data(), bytes.size()) == platform::FileError::None, "golden image saved", file, line);
    }
    platform::readFile(where, bytes);
#endif
    if (bytes.empty() || !asset::decodePng(bytes, golden)) {
        return context.check(false, String::format("golden image %s (missing: run once with NT_UPDATE_GOLDEN=1)", where).cStr(), file, line);
    }
    asset::convertImage(golden, 3);
    Image marked;
    const asset::ImageDifference d = asset::compareImages(actual, golden, 24, &marked);
    consolePrint(ConsoleStream::Output, "    Golden image %s: %.4f different, %.4f changed\n", name, static_cast<f64>(d.mean), static_cast<f64>(d.changed));
    if (d.mean <= allowed.mean && d.changed <= allowed.changed) return true;
#if NT_PLATFORM_WEB
    printPicture(actual);
#else
    platform::createDirectory("RenderTestOutput");
    asset::encodePng(actual, bytes);
    platform::writeFile(String::format("RenderTestOutput/%s.actual.png", name).cStr(), bytes.data(), bytes.size());
    if (!marked.pixels.empty()) {
        asset::encodePng(marked, bytes);
        platform::writeFile(String::format("RenderTestOutput/%s.changed.png", name).cStr(), bytes.data(), bytes.size());
    }
#endif
    return context.check(false, String::format("looks like the golden image %s", where).cStr(), file, line);
}

} // namespace nt::test

#define NT_EXPECT_GOLDEN(image, name, ...) ::nt::test::expectGolden(ntTestContext, image, name, __FILE__, __LINE__ __VA_OPT__(, ) __VA_ARGS__)
