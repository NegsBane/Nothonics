#pragma once

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/String.h>

namespace nt::asset {

// Names an asset by the hash of its path, which is relative to the asset folder ("Textures/Rock.png").
// It stays the same from run to run and on every platform, so saved data can hold it.
struct AssetId {
    u64 value = 0;

    constexpr bool valid() const { return value != 0; }
    friend constexpr bool operator==(AssetId, AssetId) = default;
};

// The one spelling of an asset's path: '/' between folders, without "." and "..". Capitals count.
// Empty if the path is absolute or leads out of the asset folder.
String assetPath(StringView path);
AssetId assetId(StringView path); // invalid if assetPath is empty

} // namespace nt::asset

namespace nt {

template <>
struct Hasher<asset::AssetId> {
    constexpr u64 operator()(asset::AssetId id) const { return hashMix(id.value); }
};

} // namespace nt
