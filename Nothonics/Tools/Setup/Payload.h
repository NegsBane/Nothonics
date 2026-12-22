#pragma once

#include <Nothonics/Asset/Package.h>

// What a setup program carries: an asset package behind the program itself, then a footer that says where it starts.
// "Setup.json" in the package describes the game; its files are "<number>/<part>".
namespace nt::setup {

inline constexpr const char* kUninstaller = "Uninstall.exe";
inline constexpr const char* kRecord = "Uninstall.json"; // next to the game: what was installed
inline constexpr u32 kPartSize = 32u << 20;

struct SetupFile {
    String path; // relative, with '/'
    u64 size = 0;
};

struct SetupInfo {
    String id; // names the game to Windows, never shown
    String name;
    String version;
    String company;
    String program; // which of the files to start
    Array<SetupFile> files;
    bool registered = false; // in a record: Windows knows the game, and it has shortcuts

    u64 bytes() const;
    const SetupFile* find(StringView path) const; // as Windows compares names
};

void writeInfo(const SetupInfo& info, String& text);
// False for a file that would lie outside the game's folder.
bool readInfo(StringView text, SetupInfo& info);

struct Payload {
    asset::Package package;
    SetupInfo info;
    u64 programSize = 0; // of the setup program without the package
};
// `present`: whether the program carries anything at all.
bool openPayload(const char* program, Payload& payload, bool& present);
bool appendPayload(const char* program, const char* package);
// One part of a file.
bool readPart(const Payload& payload, u32 file, u32 part, Array<u8>& data);
String partName(u32 file, u32 part);

} // namespace nt::setup
