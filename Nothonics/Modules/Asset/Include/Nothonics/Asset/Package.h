#pragma once

#include <Nothonics/Asset/AssetId.h>
#include <Nothonics/Core/Compression.h>
#include <Nothonics/Platform/FileSystem.h>

// Packages: many asset files in one, each compressed on its own, for shipping a game.
//
//   PackageWriter writer;
//   writer.open("Game.ntpak");
//   writer.add("Textures/Rock.png", bytes);
//   writer.finish();
//
//   Package package;
//   package.open("Game.ntpak");
//   Array<u8> data;
//   package.read(package.find(assetId("Textures/Rock.png")), data);
//
// For the Web, a package can be in parts of some megabytes, so that a game starts before all of it has arrived: the file
// itself is then only the index, and the parts are in the folder "Game.parts" beside it. AssetManager loads them when
// something in them is wanted. They are named by their contents: browsers keep them without asking again, and a new
// version of the game only downloads the parts that have changed. (A server can send them with "Cache-Control:
// max-age=31536000, immutable".)

namespace nt::asset {

class PackageWriter {
public:
    PackageWriter() = default;
    ~PackageWriter() { cancel(); }
    PackageWriter(const PackageWriter&) = delete;
    PackageWriter& operator=(const PackageWriter&) = delete;

    // Writes next to `path`, and puts the file in place in finish(): a package is never half written.
    // partSize: about how large each part is, 0: all in one file. Files that are added one after the other share a part.
    bool open(const char* path, u32 partSize = 0);
    // Data that does not get smaller is stored as it is. The same data under two names is stored once.
    // False for a name that is taken or leads out of the package, and if the disk is full.
    bool add(StringView name, Span<const u8> data, CompressionLevel level = CompressionLevel::Default);
    bool finish();
    void cancel(); // leaves an older package at the path alone

    u32 count() const { return m_entries.size(); }

private:
    friend class Package;
    struct Entry {
        u64 id;
        u64 offset; // with parts: the upper half is the number of the part
        u64 hash; // of the original data
        u32 size;
        u32 storedSize; // the same as size: not compressed
        u32 nameOffset;
        u32 nameLength;
    };
    struct Part {
        u64 hash;
        u32 size;
        u32 padding;
    };
    bool write(const void* data, usize size);
    bool finishPart();
    void removeOldParts();

    platform::File m_file;
    String m_path;
    String m_temporary;
    u64 m_offset = 0;
    bool m_failed = false;
    Array<Entry> m_entries;
    Array<char> m_names;
    u32 m_partSize = 0;
    Array<u8> m_part; // the one being filled
    Array<Part> m_parts;
    HashMap<u64, u32> m_byId;
    HashMap<u64, u32> m_byContent;
};

class Package {
public:
    static constexpr u32 kNotFound = 0xFFFFFFFFu;

    // Maps the file into memory; parts load when they are read. Any number of threads can read.
    bool open(const char* path, String* error = nullptr);
    // One that is a part of a larger file
    bool open(const char* path, u64 offset, u64 size, String* error = nullptr);
    // A package that is already in memory, such as a download. `path`: where it came from, to find its parts.
    bool open(Array<u8>&& data, String* error = nullptr, StringView path = {});
    void close();
    bool isOpen() const { return m_data.data() != nullptr; }

    u32 count() const { return m_entries.size(); }
    u32 find(AssetId id) const; // kNotFound if it is not there
    StringView name(u32 index) const;
    AssetId id(u32 index) const { return {m_entries[index].id}; }
    u32 size(u32 index) const { return m_entries[index].size; }
    // False if the data is damaged. With parts, reads the file from the disk.
    bool read(u32 index, Array<u8>& out) const;

    u32 partCount() const { return m_parts.size(); } // 0: all in one file
    u32 partOf(u32 index) const { return static_cast<u32>(m_entries[index].offset >> 32); }
    u32 partSize(u32 part) const { return m_parts[part].size; }
    String partPath(u32 part) const; // relative to the folder of the package
    bool partValid(u32 part, Span<const u8> data) const;
    // From a part that is in memory
    bool read(u32 index, Span<const u8> part, Array<u8>& out) const;

private:
    bool readIndex(String* error);

    String m_path; // for the parts; empty: from memory
    Array<PackageWriter::Part> m_parts;
    platform::MappedFile m_file;
    Array<u8> m_memory;
    Span<const u8> m_data;
    Array<PackageWriter::Entry> m_entries; // by id
    Span<const u8> m_names;
};

} // namespace nt::asset
