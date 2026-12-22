#pragma once

#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Asset/Image.h>

// Loaders for assets that need nothing but their file.

namespace nt::asset {

// A file as it is: levels, settings, anything a game parses itself.
struct Blob {
    Array<u8> data;

    StringView text() const { return {reinterpret_cast<const char*>(data.data()), data.size()}; }
};

// Registers Blob and Image.
void registerLoaders(AssetManager& assets);

} // namespace nt::asset
