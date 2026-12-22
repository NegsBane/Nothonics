// NtPackage: turns the folder of a finished game into one setup program for players.
#include "Payload.h"

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

#include "Win32Common.h"

using namespace nt;
using namespace nt::setup;

namespace {

using platform::FileError;
using platform::win32::WidePath;

struct Options {
    String folder, output, stub, icon;
    SetupInfo info;
};

bool fail(StringView text) {
    consolePrint(ConsoleStream::Error, "error: %.*s\n", static_cast<int>(text.size()), text.data());
    return false;
}

void put(Array<u8>& out, u32 value, u32 bytes) {
    for (u32 b = 0; b < bytes; ++b) out.push(static_cast<u8>(value >> (8 * b)));
}

void putWide(Array<u8>& out, StringView text) {
    Array<wchar_t> wide;
    wide.resize(static_cast<u32>(text.size()) + 1);
    const int units = text.empty() ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), static_cast<int>(wide.size()));
    for (int i = 0; i < units; ++i) put(out, static_cast<u16>(wide[static_cast<u32>(i)]), 2);
    put(out, 0, 2);
}

// One block of a version resource: its length, the length of the value, whether that is text, the name, then the value
// and other blocks.
class VersionBlock {
public:
    VersionBlock(Array<u8>& out, StringView name, bool text) : m_out(out) {
        align();
        m_start = out.size();
        put(out, 0, 4), put(out, text ? 1 : 0, 2);
        putWide(out, name);
        align();
    }
    ~VersionBlock() { patch(0, m_out.size() - m_start); }
    VersionBlock(const VersionBlock&) = delete;
    VersionBlock& operator=(const VersionBlock&) = delete;
    void valueSize(u32 size) { patch(2, size); }

private:
    void align() {
        while (m_out.size() % 4) m_out.push(0);
    }
    void patch(u32 at, u32 value) {
        m_out[m_start + at] = static_cast<u8>(value);
        m_out[m_start + at + 1] = static_cast<u8>(value >> 8);
    }
    Array<u8>& m_out;
    u32 m_start = 0;
};

void versionResource(const SetupInfo& info, Array<u8>& out) {
    u32 numbers[4] = {};
    u32 n = 0;
    for (const char c : info.version.view()) {
        if (c >= '0' && c <= '9') numbers[n] = min(numbers[n] * 10 + static_cast<u32>(c - '0'), 65535u);
        else if (++n == 4) break;
    }
    VersionBlock root(out, "VS_VERSION_INFO", false);
    root.valueSize(sizeof(VS_FIXEDFILEINFO));
    VS_FIXEDFILEINFO fixed{};
    fixed.dwSignature = 0xFEEF04BD, fixed.dwStrucVersion = 0x10000;
    fixed.dwFileVersionMS = fixed.dwProductVersionMS = numbers[0] << 16 | numbers[1];
    fixed.dwFileVersionLS = fixed.dwProductVersionLS = numbers[2] << 16 | numbers[3];
    fixed.dwFileFlagsMask = VS_FFI_FILEFLAGSMASK, fixed.dwFileOS = VOS_NT_WINDOWS32, fixed.dwFileType = VFT_APP;
    const u8* const bytes = reinterpret_cast<const u8*>(&fixed);
    for (usize i = 0; i < sizeof(fixed); ++i) out.push(bytes[i]);
    {
        VersionBlock strings(out, "StringFileInfo", true);
        VersionBlock table(out, "040904B0", true);
        const String description = info.name + " Setup";
        const StringView names[] = {"CompanyName", "FileDescription", "FileVersion", "ProductName", "ProductVersion"};
        const StringView values[] = {info.company, description, info.version, info.name, info.version};
        for (u32 i = 0; i < 5; ++i) {
            VersionBlock item(out, names[i], true);
            const u32 before = out.size();
            putWide(out, values[i]);
            item.valueSize((out.size() - before) / 2);
        }
    }
    VersionBlock variables(out, "VarFileInfo", true);
    VersionBlock translation(out, "Translation", false);
    translation.valueSize(4);
    put(out, 0x0409, 2), put(out, 1200, 2);
}

constexpr WORD kLanguage = MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);

bool update(HANDLE resources, const wchar_t* type, u32 id, const Array<u8>& data) {
    return UpdateResourceW(resources, type, MAKEINTRESOURCEW(static_cast<WORD>(id)), kLanguage, const_cast<u8*>(data.data()), data.size()) != 0;
}

// Gives the copy of NtSetup the icon and the name of the game.
bool dress(const Options& options) {
    Array<u8> manifest, icon;
    const HMODULE stub = LoadLibraryExW(WidePath(options.stub.cStr()).get(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    if (const HRSRC found = stub ? FindResourceW(stub, MAKEINTRESOURCEW(1), RT_MANIFEST) : nullptr) {
        const HGLOBAL loaded = LoadResource(stub, found);
        manifest.resize(SizeofResource(stub, found));
        copyMemory(manifest.data(), LockResource(loaded), manifest.size());
    }
    if (stub) FreeLibrary(stub);
    if (manifest.empty()) return fail(options.stub + " is not NtSetup");
    if (platform::readFile(options.icon.cStr(), icon) != FileError::None || icon.size() < 6 || icon[2] != 1) return fail(options.icon + " is not an icon");

    const HANDLE resources = BeginUpdateResourceW(WidePath(options.output.cStr()).get(), TRUE);
    if (!resources) return fail(options.output + " cannot be changed");
    bool ok = update(resources, RT_MANIFEST, 1, manifest);
    const u32 count = icon[4];
    Array<u8> group;
    for (u32 i = 0; i < 6; ++i) group.push(icon[i]);
    for (u32 i = 0; i < count && ok; ++i) {
        const u32 entry = 6 + 16 * i;
        if (entry + 16 > icon.size()) return EndUpdateResourceW(resources, TRUE), fail(options.icon + " is damaged");
        u32 size = 0, offset = 0;
        copyMemory(&size, icon.data() + entry + 8, 4), copyMemory(&offset, icon.data() + entry + 12, 4);
        if (offset > icon.size() || size > icon.size() - offset) return EndUpdateResourceW(resources, TRUE), fail(options.icon + " is damaged");
        for (u32 b = 0; b < 12; ++b) group.push(icon[entry + b]);
        put(group, i + 1, 2);
        Array<u8> picture;
        for (u32 b = 0; b < size; ++b) picture.push(icon[offset + b]);
        ok = update(resources, RT_ICON, i + 1, picture);
    }
    Array<u8> version;
    versionResource(options.info, version);
    ok = ok && update(resources, RT_GROUP_ICON, 1, group) && update(resources, RT_VERSION, 1, version);
    return (EndUpdateResourceW(resources, !ok) && ok) || fail("the icon and version of " + options.output + " cannot be set");
}

bool makeSetup(Options& options) {
    options.info.files.clear();
    const FileError walked = platform::walkDirectory(options.folder.cStr(), true, [](const char* path, const platform::DirectoryEntry& entry, void* user) {
        if (!entry.isDirectory) static_cast<SetupInfo*>(user)->files.push({path, entry.size});
        return true;
    }, &options.info);
    if (walked != FileError::None || options.info.files.empty()) return fail("there are no files in " + options.folder);

    const String temporary = options.output + ".files";
    asset::PackageWriter writer;
    if (!writer.open(temporary.cStr())) return fail(temporary + " cannot be written");
    Array<u8> data;
    for (u32 i = 0; i < options.info.files.size(); ++i) {
        SetupFile& f = options.info.files[i];
        const String path = platform::pathJoin(options.folder, f.path);
        platform::File file;
        if (file.open(path.cStr(), platform::FileAccess::Read) != FileError::None) return fail(path + " cannot be read");
        f.size = file.size();
        for (u32 part = 0; static_cast<u64>(part) * kPartSize < f.size; ++part) {
            data.resize(static_cast<u32>(min<u64>(f.size - static_cast<u64>(part) * kPartSize, kPartSize)));
            if (file.read(data.data(), data.size()) != data.size()) return fail(path + " cannot be read");
            if (!writer.add(partName(i, part), data)) return fail(temporary + " cannot be written");
        }
    }
    String text;
    writeInfo(options.info, text);
    SetupInfo check;
    if (!readInfo(text, check)) return fail("a file has a name that Windows does not allow, or the program is not in the folder");
    if (!writer.add("Setup.json", {reinterpret_cast<const u8*>(text.data()), text.size()}) || !writer.finish()) return fail(temporary + " cannot be written");

    const bool ok = (platform::copyFile(options.stub.cStr(), options.output.cStr()) == FileError::None || fail(options.output + " cannot be written")) && dress(options) &&
                    (appendPayload(options.output.cStr(), temporary.cStr()) || fail(options.output + " cannot be written"));
    platform::deleteFile(temporary.cStr());
    if (!ok) platform::deleteFile(options.output.cStr());
    return ok;
}

// ---------------------------------------------------------------------------------------------

bool check(bool ok, const char* what) {
    consolePrint(ConsoleStream::Output, "%s %s\n", ok ? "ok  " : "FAIL", what);
    return ok;
}

bool writeText(StringView folder, StringView name, StringView text) {
    const String path = platform::pathJoin(folder, name);
    return platform::createDirectory(String(platform::pathParent(path)).cStr()) == FileError::None && platform::writeFile(path.cStr(), text.data(), text.size()) == FileError::None;
}

String readText(StringView folder, StringView name) {
    String text;
    platform::readTextFile(platform::pathJoin(folder, name).cStr(), text);
    return text;
}

// Two versions of a small game: install, update, reject and remove. Nothing outside a temporary folder changes.
bool selfTest(StringView stub, StringView icon) {
    String root;
    platform::knownFolderPath(platform::KnownFolder::Temp, root);
    root = platform::pathJoin(root, "NtSetupTest");
    platform::deleteDirectory(root.cStr(), true);
    const String game = platform::pathJoin(root, "Game \xC3\xBC"), target = platform::pathJoin(root, "Installed \xC3\xA9/Here");
    bool ok = true;

    Options options;
    options.folder = game, options.stub = stub, options.icon = icon;
    options.info.id = "NtSetupTest", options.info.name = "Test \xE2\x82\xAC", options.info.company = "Nobody", options.info.program = "Game.exe";
    options.info.version = "1.0.2";
    String large;
    large.resize(kPartSize + 12345, 'x');
    large[kPartSize + 5] = 'y';
    ok &= check(writeText(game, "Game.exe", "one") && writeText(game, "Data/Old.txt", "old") && writeText(game, "Data/Deep/Same.txt", "same") && writeText(game, "Empty.txt", "") &&
                    writeText(game, "Large.bin", large), "write a game");
    options.output = platform::pathJoin(root, "Setup1.exe");
    ok &= check(makeSetup(options), "pack version 1");
    const String first = options.output;

    const String folder = "--folder=" + target;
    const StringView silent[] = {"--silent", "--no-registration", folder};
    ok &= check(platform::runProcess(first, silent) == 0, "install version 1");
    ok &= check(readText(target, "Game.exe") == "one" && readText(target, "Data/Old.txt") == "old" && platform::fileExists(platform::pathJoin(target, "Empty.txt").cStr()) &&
                    readText(target, "Large.bin") == large.view(), "its files are there");

    platform::deleteFile(platform::pathJoin(game, "Data/Old.txt").cStr());
    ok &= check(writeText(game, "Game.exe", "two") && writeText(game, "New/New.txt", "new") && writeText(target, "Data/Mine.txt", "mine"), "change the game");
    options.info.version = "2.0";
    options.output = platform::pathJoin(root, "Setup2.exe");
    ok &= check(makeSetup(options), "pack version 2");
    ok &= check(platform::runProcess(options.output, silent) == 0, "update to version 2");
    ok &= check(readText(target, "Game.exe") == "two" && readText(target, "New/New.txt") == "new" && !platform::fileExists(platform::pathJoin(target, "Data/Old.txt").cStr()) &&
                    readText(target, "Data/Mine.txt") == "mine", "new files, no old ones, and the player's own");

    ok &= check(writeText(root, "Other/Photo.txt", "photo"), "a folder with something else");
    const String other = "--folder=" + platform::pathJoin(root, "Other");
    const StringView wrong[] = {"--silent", "--no-registration", other};
    ok &= check(platform::runProcess(options.output, wrong) == 1 && !platform::fileExists(platform::pathJoin(root, "Other/Game.exe").cStr()), "is not used");

    const String damaged = platform::pathJoin(root, "Damaged.exe");
    Array<u8> bytes;
    platform::readFile(options.output.cStr(), bytes);
    bytes.resize(bytes.size() - 100);
    platform::writeFile(damaged.cStr(), bytes.data(), bytes.size());
    const String nowhere = "--folder=" + platform::pathJoin(root, "Nowhere");
    const StringView cut[] = {"--silent", "--no-registration", nowhere};
    ok &= check(platform::runProcess(damaged, cut) == 1 && !platform::directoryExists(platform::pathJoin(root, "Nowhere").cStr()), "a setup that is cut off does nothing");

    DWORD unused = 0;
    const WidePath wide(options.output.cStr());
    Array<u8> version;
    version.resize(GetFileVersionInfoSizeW(wide.get(), &unused));
    void* text = nullptr;
    UINT length = 0;
    ok &= check(version.size() > 0 && GetFileVersionInfoW(wide.get(), 0, version.size(), version.data()) &&
                    VerQueryValueW(version.data(), L"\\StringFileInfo\\040904B0\\FileDescription", &text, &length) && lstrcmpW(static_cast<const wchar_t*>(text), L"Test \x20AC Setup") == 0,
                "the setup program carries the game's name");

    const StringView remove[] = {"--uninstall", "--silent"};
    ok &= check(platform::runProcess(platform::pathJoin(target, kUninstaller), remove) == 0, "remove");
    for (u32 i = 0; i < 200 && platform::fileExists(platform::pathJoin(target, kRecord).cStr()); ++i) Sleep(100);
    ok &= check(!platform::fileExists(platform::pathJoin(target, "Game.exe").cStr()) && !platform::fileExists(platform::pathJoin(target, kUninstaller).cStr()) &&
                    !platform::directoryExists(platform::pathJoin(target, "New").cStr()) && readText(target, "Data/Mine.txt") == "mine", "only the player's own files are left");
    if (ok) platform::deleteDirectory(root.cStr(), true);
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    const CommandLine arguments(argc, argv);
    const String here(platform::pathParent(platform::executablePath()));
    const String stub(arguments.valueOr("setup", platform::pathJoin(here, "NtSetup.exe")));
    const String icon(arguments.valueOr("icon", platform::pathJoin(platform::pathParent(stub), "NtSetup.ico")));
    if (arguments.has("self-test")) return selfTest(stub, icon) ? 0 : 1;
    if (arguments.positional().size() != 2) {
        consolePrint(ConsoleStream::Output, "NtPackage <folder of the game> <setup.exe> --name=<title> --program=<file.exe> [--id=<name>] [--version=<1.2.3>] [--company=<name>] [--icon=<file.ico>]\n"
                      "Makes a setup program that installs the folder's files for one player, without administrator rights.\n");
        return 2;
    }
    Options options;
    options.folder = arguments.positional()[0], options.output = arguments.positional()[1];
    options.stub = stub, options.icon = icon;
    options.info.name = arguments.valueOr("name", platform::pathFileName(options.folder));
    options.info.id = arguments.valueOr("id", options.info.name);
    options.info.version = arguments.valueOr("version", "1.0.0");
    options.info.company = arguments.valueOr("company", "");
    options.info.program = arguments.valueOr("program", "");
    if (!makeSetup(options)) return 1;
    platform::FileInfo made;
    platform::fileInfo(options.output.cStr(), made);
    consolePrint(ConsoleStream::Output, "%s: %u files, %.1f MB from %.1f MB\n", options.output.cStr(), options.info.files.size(), static_cast<f64>(made.size) / 1e6, static_cast<f64>(options.info.bytes()) / 1e6);
    return 0;
}
