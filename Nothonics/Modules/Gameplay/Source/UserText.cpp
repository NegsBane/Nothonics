#include <Nothonics/Gameplay/UserText.h>

#include <Nothonics/Core/Array.h>
#include <Nothonics/Platform/FileSystem.h>

namespace nt::gameplay {

namespace {
String pathOf(StringView name) {
    String folder;
    if (platform::knownFolderPath(platform::KnownFolder::UserData, folder) != platform::FileError::None) return {};
    return String::format("%s/%s", folder.cStr(), String(name).cStr());
}
} // namespace

bool saveText(StringView name, StringView text) {
    const String path = pathOf(name);
    return !path.empty() && platform::writeFileAtomic(path.cStr(), text.data(), text.size()) == platform::FileError::None;
}

String loadText(StringView name) {
    const String path = pathOf(name);
    Array<u8> text;
    if (path.empty() || platform::readFile(path.cStr(), text) != platform::FileError::None) return {};
    return String(StringView(reinterpret_cast<const char*>(text.data()), text.size()));
}

} // namespace nt::gameplay
