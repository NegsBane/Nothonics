#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/Memory.h>

namespace nt::asset {
namespace {

bool loadBlob(Blob& blob, LoadContext& context) {
    const Span<const u8> data = context.data();
    blob.data.resize(static_cast<u32>(data.size()));
    if (!data.empty()) copyMemory(blob.data.data(), data.data(), data.size());
    return true;
}

bool loadImage(Image& image, LoadContext& context) {
    String error;
    if (!isTextureFile(context.data())) return decodeImage(context.data(), image, &error) || context.fail("%s", error.cStr());
    Texture texture; // images turn into textures when they are cooked
    if (!decodeTexture(context.data(), texture, &error)) return context.fail("%s", error.cStr());
    if (texture.streamedMips > 0) { // the largest level is in a file of its own
        Span<const u8> level;
        const StringView path = context.path();
        const usize slash = path.findLast('/');
        const String name = String::format("%.*s.mip0", static_cast<int>(slash == StringView::kNotFound ? path.size() : path.size() - slash - 1),
                                           slash == StringView::kNotFound ? path.data() : path.data() + slash + 1);
        if (!context.file(name.view(), level)) return false;
        texture.width = texture.fullWidth;
        texture.height = texture.fullHeight;
        texture.mips = 1;
        if (level.size() != textureLevelSize(texture.format, texture.width, texture.height)) return context.fail("its largest level is damaged");
        texture.data.resize(static_cast<u32>(level.size()));
        copyMemory(texture.data.data(), level.data(), level.size());
    }
    return textureImage(texture, 0, 0, image) || context.fail("this texture format cannot be unpacked");
}

} // namespace

void registerLoaders(AssetManager& assets) {
    assets.registerLoader<Blob>({.load = &loadBlob, .finish = nullptr, .unload = nullptr, .memoryUse = [](const Blob& b) -> u64 { return sizeof(Blob) + b.data.size(); }, .user = nullptr});
    assets.registerLoader<Image>({.load = &loadImage, .finish = nullptr, .unload = nullptr, .memoryUse = [](const Image& i) -> u64 { return sizeof(Image) + i.pixels.size(); }, .user = nullptr});
}

} // namespace nt::asset
