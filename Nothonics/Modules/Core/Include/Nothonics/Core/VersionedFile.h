#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>

// Files that the engine itself writes: cooked models, clips, shapes. Each begins with what it is, in which version, and a
// checksum. When a format changes, its version goes up, and a function that turns the older content into the newer one keeps
// the files that players and teams already have readable: they are upgraded step by step while they are read.
//
//   bool addWind(Span<const u8> older, Array<u8>& newer);     // from version 1 to 2
//   constexpr FileUpgrade kUpgrades[] = {&addWind};
//   constexpr FileFormat kTreeFile{fileType("TREE"), 2, 1, kUpgrades};
//
//   writeVersionedFile(kTreeFile, writer.bytes(), file);
//   VersionedFile tree;
//   if (tree.open(kTreeFile, file, &error)) BinaryReader reader(tree.content());

namespace nt {

using FileUpgrade = bool (*)(Span<const u8> older, Array<u8>& newer);

constexpr u32 fileType(const char (&name)[5]) {
    return static_cast<u32>(name[0]) | static_cast<u32>(name[1]) << 8 | static_cast<u32>(name[2]) << 16 | static_cast<u32>(name[3]) << 24;
}

struct FileFormat {
    u32 type = 0;                     // from fileType()
    u32 version = 1;                  // of the files that are written now
    u32 oldest = 1;                   // the first version that can still be read
    Span<const FileUpgrade> upgrades; // from `oldest` on, each to the next version
};

void writeVersionedFile(const FileFormat& format, Span<const u8> content, Array<u8>& out);

// Whether a file is of this format, in any version. Only looks at its beginning.
bool isVersionedFile(const FileFormat& format, Span<const u8> file);
u32 versionOfFile(Span<const u8> file); // 0: not such a file

class VersionedFile {
public:
    // False if the file is damaged, of another format, or of a version that is too old or not known yet. The file must stay
    // while content() is used.
    bool open(const FileFormat& format, Span<const u8> file, String* error = nullptr);
    Span<const u8> content() const { return m_content; } // as the current version has it

private:
    Span<const u8> m_content;
    Array<u8> m_upgraded;
};

} // namespace nt
