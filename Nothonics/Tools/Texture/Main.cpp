// Pictures and textures on the command line. Games do not need it: NtCook converts their assets. It is for looking into files,
// for textures of other programs, and for scripts.

#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

using namespace nt;
using namespace nt::asset;

namespace {

constexpr const char* kFormats[] = {"R8", "RG8", "RGBA8", "RGBA16F", "BC1", "BC3", "BC4", "BC5", "BC6H", "BC7", "ETC2", "ETC2A", "EACR", "EACRG", "ASTC4x4"};
constexpr const char* kKinds[] = {"?", "PNG", "JPEG", "TGA", "BMP", "HDR"};

bool failed(StringView file, StringView problem) {
    consolePrint(ConsoleStream::Error, "%.*s: error: %.*s\n", static_cast<int>(file.size()), file.data(), static_cast<int>(problem.size()), problem.data());
    return false;
}
bool same(StringView a, StringView b) {
    if (a.size() != b.size()) return false;
    for (usize i = 0; i < a.size(); ++i) {
        if ((a[i] | 32) != (b[i] | 32)) return false;
    }
    return true;
}

// A file is one of both
struct Source {
    bool isTexture = false;
    Image image;
    Texture texture;
    ImageFormat kind = ImageFormat::Unknown;
    u64 bytes = 0;
};
bool load(StringView path, Source& out) {
    Array<u8> file;
    String problem;
    if (platform::readFile(String(path).cStr(), file) != platform::FileError::None) return failed(path, "cannot be read");
    out.bytes = file.size();
    out.isTexture = isTextureFile(file);
    out.kind = imageFormat(file);
    const bool good = out.isTexture ? decodeTexture(file, out.texture, &problem) : decodeImage(file, out.image, &problem);
    return good || failed(path, problem.empty() ? StringView("this is no picture or texture that the engine reads") : problem.view());
}
// One level as a picture
bool flat(StringView path, Source& source, u32 layer, u32 mip) {
    if (!source.isTexture) return true;
    if (textureImage(source.texture, layer, mip, source.image)) return true;
    return failed(path, source.texture.format == TextureFormat::BC6H ? "BC6H can only be read by GPUs" : "it has no such level");
}
void toBytes(Image& image) {
    if (image.type == SampleType::F32) { // light: what is brighter than white becomes white
        for (u32 y = 0; y < image.height; ++y) {
            for (u32 x = 0; x < image.width; ++x) {
                f32* sample = reinterpret_cast<f32*>(image.at(x, y));
                for (u32 c = 0; c < min(image.channels, 3u); ++c) {
                    const f32 v = clamp(sample[c], 0.0f, 1.0f);
                    sample[c] = v <= 0.0031308f ? v * 12.92f : 1.055f * pow(v, 1.0f / 2.4f) - 0.055f;
                }
            }
        }
    }
    if (image.type != SampleType::U8) convertImage(image, image.channels);
}

void describe(StringView path, const Source& source) {
    const f64 file = static_cast<f64>(source.bytes) / 1024.0;
    if (source.isTexture) {
        const Texture& t = source.texture;
        consolePrint(ConsoleStream::Output, "%.*s: %u x %u %s%s, %u mip levels, %u %s, %.1f KB on the GPU, file %.1f KB\n", static_cast<int>(path.size()), path.data(), t.width, t.height,
                      kFormats[static_cast<u32>(t.format)], t.srgb ? " sRGB" : "", t.mips, t.cube ? t.layers / 6 : t.layers, t.cube ? "cubes" : "layers", static_cast<f64>(t.data.size()) / 1024.0, file);
        return;
    }
    const Image& i = source.image;
    // How much of it is transparent decides about formats
    u64 clear = 0;
    if (i.channels == 2 || i.channels == 4) {
        for (u32 y = 0; y < i.height; ++y) {
            for (u32 x = 0; x < i.width; ++x) clear += i.sample(x, y, i.channels - 1) < 1.0f;
        }
    }
    constexpr const char* kChannels[] = {"", "gray", "gray and alpha", "RGB", "RGBA"};
    consolePrint(ConsoleStream::Output, "%.*s: %u x %u %s, %u bits, %s, %.1f %% not opaque, file %.1f KB\n", static_cast<int>(path.size()), path.data(), i.width, i.height, kChannels[i.channels],
                  i.sampleSize() * 8, kKinds[static_cast<u32>(source.kind)], 100.0 * static_cast<f64>(clear) / static_cast<f64>(max(static_cast<u64>(i.width) * i.height, u64{1})), file);
}

bool write(const String& path, const Array<u8>& data) {
    return platform::writeFile(path.cStr(), data.data(), data.size()) == platform::FileError::None || failed(path, "cannot be written");
}
bool isPng(StringView path) { return same(platform::pathExtension(path), ".png") || same(platform::pathExtension(path), "png"); }
bool isDds(StringView path) { return same(platform::pathExtension(path), ".dds") || same(platform::pathExtension(path), "dds"); }

template <typename T, u32 N>
bool choose(const CommandLine& arguments, StringView name, const StringView (&words)[N], T& out) {
    const StringView given = arguments.valueOr(name, "");
    if (!arguments.has(name)) return true;
    for (u32 i = 0; i < N; ++i) {
        if (given == words[i]) {
            out = static_cast<T>(i);
            return true;
        }
    }
    String problem("unknown: --");
    problem.append(name);
    problem.append('=');
    problem.append(given);
    consolePrint(ConsoleStream::Error, "error: %s\n", problem.cStr());
    return false;
}

bool convert(const CommandLine& arguments) {
    const Span<const StringView> files = arguments.positional();
    const String to(files[files.size() - 1]);
    const u32 count = files.size() - 1;
    u32 layer = 0, mip = 0, size = 0, panorama = 0;
    arguments.getU32("layer", layer);
    arguments.getU32("mip", mip);
    arguments.getU32("max-size", size);
    arguments.getU32("panorama", panorama);
    f64 heights = 0.0;
    arguments.getF64("normals", heights);
    TextureSettings settings;
    constexpr StringView kUses[] = {"color", "data", "normal", "light"}, kFamilies[] = {"bc", "astc", "etc2"}, kQualities[] = {"fast", "normal", "high"};
    if (!choose(arguments, "use", kUses, settings.use) || !choose(arguments, "family", kFamilies, settings.family) || !choose(arguments, "quality", kQualities, settings.quality)) return false;
    settings.compress = !arguments.has("no-compression");
    settings.mips = !arguments.has("no-mips");
    if (!isPng(to) && !isDds(to)) return failed(to, "only .png and .dds are written");
    if (panorama > 4096) return failed(to, "faces can have up to 4096 pixels");

    Array<Image> images;
    for (u32 i = 0; i < count; ++i) {
        Source source;
        if (!load(files[i], source)) return false;
        // Into another file for textures, as it is
        if (source.isTexture && isDds(to) && count == 1 && !arguments.has("use") && !arguments.has("family") && !arguments.has("no-compression") && size == 0 && heights == 0.0) {
            Array<u8> data;
            encodeDds(source.texture, data);
            return write(to, data);
        }
        if (!flat(files[i], source, layer, mip)) return false;
        Image& image = source.image;
        if (size > 0 && max(image.width, image.height) > size) {
            if (image.type != SampleType::U8) convertImage(image, image.channels);
            const f32 scale = static_cast<f32>(size) / static_cast<f32>(max(image.width, image.height));
            Image smaller;
            resizeImage(image, max(1u, static_cast<u32>(static_cast<f32>(image.width) * scale + 0.5f)), max(1u, static_cast<u32>(static_cast<f32>(image.height) * scale + 0.5f)), settings.use == TextureUse::Color, smaller);
            image = move(smaller);
        }
        if (heights != 0.0) {
            Image normals;
            normalsFromHeights(image, static_cast<f32>(heights), normals);
            image = move(normals);
            settings.use = TextureUse::Normal;
        }
        if (!images.empty() && (image.width != images[0].width || image.height != images[0].height)) return failed(files[i], "has another size than the first one");
        images.push(move(image));
    }
    Array<u8> data;
    if (isPng(to)) {
        if (count != 1) return failed(to, "one picture at a time");
        toBytes(images[0]);
        encodePng(images[0], data, CompressionLevel::Default);
        return write(to, data);
    }
    bool cube = arguments.has("cube");
    if (panorama > 0) {
        if (count != 1 || images[0].width != images[0].height * 2) return failed(files[0], "a panorama is one picture, twice as wide as high");
        convertImage(images[0], 3, SampleType::F32);
        Image faces[6];
        cubeFromPanorama(images[0], panorama, faces);
        images.clear();
        for (Image& face : faces) images.push(move(face));
        settings.use = TextureUse::Light;
        cube = true;
    }
    if (cube && (images.size() % 6 != 0 || images[0].width != images[0].height)) return failed(to, "a cube needs six square pictures: +x -x +y -y +z -z");
    for (Image& image : images) {
        if (settings.use == TextureUse::Light) convertImage(image, 3, SampleType::F32);
        else if (image.type != SampleType::U8) convertImage(image, image.channels);
    }
    Texture texture;
    buildTexture(images, cube, settings, texture);
    encodeDds(texture, data);
    if (!write(to, data)) return false;
    Source result;
    result.isTexture = true;
    result.texture = move(texture);
    result.bytes = data.size();
    describe(to, result);
    return true;
}

// 0: they look the same; 1: they do not; 2: they cannot be compared
int compare(const CommandLine& arguments) {
    Source sources[2];
    for (u32 i = 0; i < 2; ++i) {
        if (!load(arguments.positional()[i], sources[i]) || !flat(arguments.positional()[i], sources[i], 0, 0)) return 2;
        toBytes(sources[i].image);
        convertImage(sources[i].image, 4);
    }
    const Image &a = sources[0].image, &b = sources[1].image;
    if (a.width != b.width || a.height != b.height) {
        consolePrint(ConsoleStream::Output, "%u x %u against %u x %u\n", a.width, a.height, b.width, b.height);
        return 1;
    }
    f64 squares = 0.0, alphas = 0.0;
    for (usize i = 0; i < a.pixels.size(); ++i) {
        const f64 d = static_cast<f64>(a.pixels[static_cast<u32>(i)]) - static_cast<f64>(b.pixels[static_cast<u32>(i)]);
        (i % 4 == 3 ? alphas : squares) += d * d;
    }
    const f64 pixels = static_cast<f64>(max(a.pixels.size() / 4, 1u));
    const auto decibels = [](f64 mean) { return mean <= 0.0 ? 99.0 : 10.0 * log2(255.0 * 255.0 / mean) / log2(10.0); };
    f64 allowed = 0.1; // percent
    u32 tolerance = 24;
    arguments.getF64("allow", allowed);
    arguments.getU32("tolerance", tolerance);
    const StringView marked = arguments.valueOr("marked", "");
    Image picture;
    const ImageDifference difference = compareImages(a, b, tolerance, marked.empty() ? nullptr : &picture);
    consolePrint(ConsoleStream::Output, "color %.1f dB, alpha %.1f dB, %.3f %% of the pixels look different\n", decibels(squares / pixels / 3.0), decibels(alphas / pixels), static_cast<f64>(difference.changed) * 100.0);
    if (!marked.empty()) {
        Array<u8> data;
        encodePng(picture, data);
        if (!write(String(marked), data)) return 2;
    }
    return static_cast<f64>(difference.changed) * 100.0 > allowed ? 1 : 0;
}

int run(int argc, const char* const* argv);

int selfTest() {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsTextureTest");
    platform::createDirectory(folder.cStr());
    const auto at = [&](const char* name) { return platform::pathJoin(folder, name); };
    Image image;
    image.width = image.height = 64;
    image.pixels.resize(64 * 64 * 4);
    for (u32 y = 0; y < 64; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            const u8 color[4] = {static_cast<u8>(x * 4), static_cast<u8>(y * 4), static_cast<u8>(255 - x * 2 - y * 2), 255};
            for (u32 c = 0; c < 4; ++c) image.at(x, y)[c] = color[c];
        }
    }
    Array<u8> data;
    encodePng(image, data);
    const String a = at("a.png"), dds = at("a.dds"), astc = at("astc.dds"), back = at("back.png"), small = at("small.png"), cube = at("cube.dds"), marked = at("marked.png"), normals = at("normals.dds");
    if (!write(a, data)) return 1;
    const String markedOption = String::format("--marked=%s", marked.cStr());
    u32 failures = 0;
    const auto expect = [&](int wanted, const char* const (&arguments)[8]) {
        int count = 0;
        const char* list[9] = {"NtTexture"};
        while (count < 8 && arguments[count]) list[count + 1] = arguments[count], ++count;
        const int result = run(count + 1, list);
        if (result == wanted) return;
        ++failures;
        consolePrint(ConsoleStream::Error, "failed: %s %s %s gave %d\n", list[1], count > 1 ? list[2] : "", count > 2 ? list[3] : "", result);
    };
    expect(0, {a.cStr()});
    expect(0, {a.cStr(), dds.cStr()});
    expect(0, {dds.cStr(), back.cStr()});
    expect(0, {"--compare", a.cStr(), back.cStr()});
    expect(0, {a.cStr(), astc.cStr(), "--family=astc", "--quality=fast"});
    expect(0, {"--compare", a.cStr(), astc.cStr()});
    expect(0, {dds.cStr(), small.cStr(), "--mip=2"});
    expect(1, {"--compare", a.cStr(), small.cStr()});
    expect(0, {a.cStr(), a.cStr(), a.cStr(), a.cStr(), a.cStr(), a.cStr(), cube.cStr(), "--cube"});
    expect(0, {a.cStr(), normals.cStr(), "--normals=4"});
    expect(1, {"--compare", a.cStr(), normals.cStr(), markedOption.cStr()});
    expect(1, {a.cStr(), dds.cStr(), "--use=colour"});
    expect(1, {a.cStr(), "a.gif"});
    expect(1, {at("missing.png").cStr()});
    Source result;
    if (!load(small, result) || result.image.width != 16 || !platform::fileExists(marked.cStr())) ++failures;
    Source sides;
    if (!load(cube, sides) || !sides.texture.cube || sides.texture.layers != 6 || sides.texture.mips != 7) ++failures;
    platform::deleteDirectory(folder.cStr(), true);
    consolePrint(ConsoleStream::Output, failures == 0 ? "The tool works.\n" : "The tool does not work.\n");
    return failures == 0 ? 0 : 1;
}

int run(int argc, const char* const* argv) {
    const CommandLine arguments(argc, argv);
    const u32 count = arguments.positional().size();
    bool good = count > 0;
    constexpr StringView kKnown[] = {"compare", "allow", "tolerance", "marked", "use", "family", "quality", "no-compression", "no-mips", "max-size", "normals", "panorama", "cube", "layer", "mip", "info"};
    for (const CommandLine::Option& option : arguments.options()) {
        bool known = false;
        for (const StringView name : kKnown) known |= option.name == name;
        good &= known;
    }
    if (good && arguments.has("compare") && count == 2) return compare(arguments);
    if (good && !arguments.has("compare")) {
        if (count > 1 && !arguments.has("info")) return convert(arguments) ? 0 : 1;
        for (const StringView path : arguments.positional()) {
            Source source;
            if (!load(path, source)) return 1;
            describe(path, source);
        }
        return 0;
    }
    consolePrint(ConsoleStream::Output, "NtTexture <file>, or --info <files>\n"
                  "Says what is in pictures (.png .jpg .tga .bmp .hdr) and textures (.dds .ktx2).\n\n"
                  "NtTexture <from>... <to.dds> [--use=color|data|normal|light] [--family=bc|astc|etc2] [--quality=fast|normal|high]\n"
                  "       [--no-compression] [--no-mips] [--max-size=<pixels>]\n"
                  "       [--normals=<strength>] (from heights; the strength is the height of white in pixels)\n"
                  "       [--panorama=<pixels>] (a cube with faces of this size, from a picture of all directions)\n"
                  "       [--cube] (from six pictures: +x -x +y -y +z -z; other numbers without it make layers)\n"
                  "NtTexture <from> <to.png> [--layer=<n>] [--mip=<n>] [--max-size=<pixels>]\n"
                  "Converts. A texture that becomes another one without options stays as it is.\n\n"
                  "NtTexture --compare <a> <b> [--allow=<percent, 0.1>] [--tolerance=<0-255, 24>] [--marked=<file.png>]\n"
                  "Fails if more pixels look different, and marks them in a picture.\n");
    return 2;
}

} // namespace

int main(int argc, char** argv) {
    jobs::initialize();
    const bool test = argc == 2 && StringView(argv[1]) == "--self-test";
    const int result = test ? selfTest() : run(argc, argv);
    jobs::shutdown();
    return result;
}
