#include <Nothonics/Cook/Cook.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>

using namespace nt;

int main(int argc, char** argv) {
    const CommandLine arguments(argc, argv);
    const StringView target = arguments.valueOr("target", "windows"), quality = arguments.valueOr("quality", "normal"), textures = arguments.valueOr("textures", "");
    if (arguments.positional().size() == 2 && (arguments.has("head") || arguments.has("icon"))) {
        Array<u8> file, picture;
        String problem;
        const String from(arguments.positional()[0]);
        bool ok = false;
        if (arguments.has("head")) ok = cook::cookHeadData(from.cStr(), file, problem);
        else if (platform::readFile(from.cStr(), picture) == platform::FileError::None) ok = cook::cookIcon(picture, file, problem);
        else problem = from + " cannot be read";
        if (!ok) {
            consolePrint(ConsoleStream::Error, "error: %s\n", problem.cStr());
            return 1;
        }
        const String to(arguments.positional()[1]);
        if (platform::writeFile(to.cStr(), file.data(), file.size()) != platform::FileError::None) {
            consolePrint(ConsoleStream::Error, "error: %s cannot be written\n", to.cStr());
            return 1;
        }
        return 0;
    }
    const bool known = (target == "windows" || target == "web") && (quality == "fast" || quality == "normal" || quality == "high") &&
                       (textures.empty() || textures == "images" || textures == "bc" || textures == "astc" || textures == "etc2");
    if (arguments.positional().size() != 2 || !known) {
        consolePrint(ConsoleStream::Output, "NtCook <asset folder> <package> [--target=windows|web] [--quality=fast|normal|high] [--cache=<folder>] [--max-texture=<pixels>]\n"
                      "       [--stream=<pixels>] (levels larger than this load when they are needed; 0: textures stay whole)\n"
                      "       [--parts=<megabytes>] (a package in parts that load when they are needed, for the Web)\n"
                      "       [--textures=images|bc|astc|etc2] (bc for computers, astc or etc2 for phones; without it images for the Web, else bc)\n"
                      "       [--slangc=<compiler>] [--shaders=<folder of the engine's shaders>] (for .shader files; found by themselves on this computer)\n"
                      "       [--graph=<file.json>] (writes what each asset is, how large, and what it needs)\n"
                      "       [--unused] (lists what no other asset refers to: levels, what the program loads by name, and what can go)\n"
                      "Converts the assets for the target and packs them into one file.\n\n"
                      "NtCook --head <folder of measurements> <file>\n"
                      "Makes head data for headphones from responses named like H-10e045a.wav.\n\n"
                      "NtCook --icon <picture> <file.ico>\n"
                      "Makes a Windows icon in all usual sizes.\n");
        return 2;
    }
    cook::CookSettings settings;
    settings.source = arguments.positional()[0];
    settings.package = arguments.positional()[1];
    settings.cache = arguments.valueOr("cache", "");
    settings.target = target == "web" ? cook::CookTarget::Web : cook::CookTarget::Windows;
    settings.quality = quality == "fast" ? asset::BlockQuality::Fast : quality == "high" ? asset::BlockQuality::High : asset::BlockQuality::Normal;
    settings.textures = textures == "images" ? cook::CookTextures::Images : textures == "bc" ? cook::CookTextures::BC : textures == "astc" ? cook::CookTextures::ASTC
                        : textures == "etc2" ? cook::CookTextures::ETC2 : cook::CookTextures::ByTarget;
    arguments.getU32("max-texture", settings.maxTextureSize);
    arguments.getU32("stream", settings.streamedTextureSize);
    settings.shaderCompiler = arguments.valueOr("slangc", "");
    settings.shaderInclude = arguments.valueOr("shaders", "");
    f64 partMegabytes = 0.0;
    arguments.getF64("parts", partMegabytes);
    settings.partSize = static_cast<u32>(clamp(static_cast<f32>(partMegabytes), 0.0f, 1024.0f) * 1048576.0f);
    if (settings.maxTextureSize == 0) settings.maxTextureSize = 1;

    jobs::initialize();
    const Stopwatch time;
    cook::CookReport report;
    const bool ok = cook::cookAssets(settings, report);
    jobs::shutdown();
    for (const String& problem : report.problems) consolePrint(ConsoleStream::Error, "error: %s\n", problem.cStr());
    if (!ok) {
        consolePrint(ConsoleStream::Output, "%u problems; no package written.\n", report.problems.size());
        return 1;
    }
    if (arguments.has("unused")) {
        for (const cook::CookedAsset& asset : report.assets) {
            if (asset.usedBy == 0 && asset.packed) consolePrint(ConsoleStream::Output, "nothing refers to %s (%.1f KB)\n", asset.path.cStr(), static_cast<f64>(asset.packedBytes) / 1e3);
        }
    }
    if (const String graph(arguments.valueOr("graph", "")); !graph.empty()) {
        String text;
        JsonWriter json(text, true);
        json.beginArray();
        for (const cook::CookedAsset& asset : report.assets) {
            json.beginObject();
            json.key("path").string(asset.path.view());
            json.key("kind").string(cook::cookedKindName(asset.kind));
            json.key("packed").boolean(asset.packed);
            json.key("sourceBytes").integer(static_cast<i64>(asset.sourceBytes));
            json.key("packedBytes").integer(static_cast<i64>(asset.packedBytes));
            json.key("usedBy").integer(asset.usedBy);
            json.key("uses").beginArray();
            for (const u32 use : asset.uses) json.string(report.assets[use].path.view());
            json.endArray();
            json.endObject();
        }
        json.endArray();
        if (platform::writeFile(graph.cStr(), text.data(), text.size()) != platform::FileError::None) consolePrint(ConsoleStream::Error, "error: %s cannot be written\n", graph.cStr());
    }
    consolePrint(ConsoleStream::Output, "%u files, %u converted (%u from the cache): %.1f MB to %.1f MB in %.1f s\n", report.files, report.converted, report.cached,
                  static_cast<f64>(report.sourceBytes) / 1e6, static_cast<f64>(report.packageBytes) / 1e6, time.elapsed().seconds());
    return 0;
}
