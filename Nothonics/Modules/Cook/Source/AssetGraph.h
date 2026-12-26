#pragma once

#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Cook/Cook.h>
#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Core/HashMap.h>

namespace nt::cook {

struct SourceFile {
    String path; // from the asset folder
    CookedKind kind = CookedKind::Other;
    // Of textures
    bool used = false; // by a model or material, for `use`
    asset::TextureUse use = asset::TextureUse::Color;
    bool whole = false;     // is not streamed
    bool keepImage = false; // stays a picture without losses
    bool atlas = false;     // many pictures in one: may be twice as large as others ("_atlas": true in its material)

    struct Use {
        u32 file;
        bool builtIn; // its content becomes part of this one; otherwise the game loads it too
    };
    Array<Use> uses;
    u32 usedBy = 0;
    bool packed = true; // false: only there to make others
    u64 key = 0;        // of the content, with that of what is built in
    u64 sourceBytes = 0, packedBytes = 0;

    // The results
    Array<u8> result;
    Array<Array<u8>> levels; // files of their own: ".mip0"...
    bool cached = false;
    bool plain = false; // packed as it is
    String problem;
};

// All files of the asset folder in a fixed order, with what they need, and what is wrong with that.
class AssetGraph {
public:
    explicit AssetGraph(const CookSettings& settings) : m_settings(settings) {}
    void find();                                // the files
    void connect(Array<String>& problems);      // reads those that use others
    Array<SourceFile>& files() { return m_files; }
    SourceFile* at(StringView path); // null: there is none
    bool read(StringView path, Array<u8>& data) const;
    // Hashes of the contents, for the cache.
    void computeKeys();

    // For the functions that make assets: "@path", or relative to the file.
    struct Files {
        const AssetGraph& graph;
        String folder;
        bool operator()(StringView path, Array<u8>& data) const;
    };
    Files filesFor(const SourceFile& file) const;

private:
    void connectText(u32 index, Array<String>& problems);
    void connectScript(u32 index, Array<String>& problems);
    void connectModel(u32 index, Array<String>& problems);
    // -1, with a problem, if it is not there.
    i32 use(u32 user, StringView path, bool builtIn, Array<String>& problems);
    void noteTextures(const JsonValue& value, bool sprites);
    void note(StringView path, asset::TextureUse use);
    void findCycles(Array<String>& problems) const;
    u64 keyOf(u32 index, Array<u8>& state);

    const CookSettings& m_settings;
    Array<SourceFile> m_files;
    HashMap<u64, u32> m_byPath;
};

String lowercase(StringView text);
CookTextures texturesOf(const CookSettings& settings);

} // namespace nt::cook
