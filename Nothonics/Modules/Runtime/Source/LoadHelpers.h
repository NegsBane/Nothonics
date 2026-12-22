#pragma once

#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Core/Memory.h>

namespace nt::runtime {

// Files for the functions that make assets from texts (Core/AssetText.h). They fail while a file is still on its way: then
// LoadContext::waiting() is true, and the loader runs again.
struct LoadFiles {
    asset::LoadContext& context;
    bool operator()(StringView path, Array<u8>& out) const {
        Span<const u8> bytes;
        if (!context.file(path, bytes)) return false;
        out.resize(static_cast<u32>(bytes.size()));
        if (!bytes.empty()) copyMemory(out.data(), bytes.data(), bytes.size());
        return true;
    }
};

} // namespace nt::runtime
