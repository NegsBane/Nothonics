#include <Nothonics/Render/ArtStyle.h>

namespace nt::render {

namespace {

constexpr const char* kNames[kArtStyles] = {"Realistic", "Anime", "PixelArt"};

} // namespace

const char* artStyleName(ArtStyle style) { return kNames[static_cast<u32>(style) < kArtStyles ? static_cast<u32>(style) : 0]; }

bool findArtStyle(StringView name, ArtStyle& out) {
    for (u32 i = 0; i < kArtStyles; ++i) {
        if (!name.equalsIgnoreCase(kNames[i])) continue;
        out = static_cast<ArtStyle>(i);
        return true;
    }
    return false;
}

} // namespace nt::render
