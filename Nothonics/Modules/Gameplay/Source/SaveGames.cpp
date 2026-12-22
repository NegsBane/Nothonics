#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Gameplay/SaveGames.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>

namespace nt::gameplay {
namespace {

constexpr FileFormat kSaveFile{fileType("SAVE"), 1, 1, {}};
constexpr usize kLargest = usize{1} << 30;

} // namespace

SaveGames::SaveGames(StringView folder) : m_folder(folder) {
    if (m_folder.empty() && platform::knownFolderPath(platform::KnownFolder::UserData, m_folder) == platform::FileError::None) m_folder = platform::pathJoin(m_folder, "Saves");
}

SaveGames::~SaveGames() {
    // The operations are in here: they have to end first.
    while (m_loading.pending() || m_saving.pending()) {
        platform::pollAsyncIo();
#if NT_PLATFORM_WEB
        break; // nothing goes on while this waits
#endif
    }
}

bool SaveGames::ready() {
    if (!m_started) m_started = platform::beginPersistentLoad(m_loading);
    return !m_loading.pending();
}

void SaveGames::keep() {
    if (m_saving.pending()) m_again = true;
    else platform::beginPersistentSave(m_saving);
}

bool SaveGames::busy() {
    if (!m_saving.pending() && m_again) {
        m_again = false;
        platform::beginPersistentSave(m_saving);
    }
    return m_saving.pending();
}

bool SaveGames::isSlotName(StringView slot) {
    if (slot.empty() || slot.size() > 64 || slot[0] == ' ' || slot[slot.size() - 1] == ' ') return false;
    for (const char c : slot) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_')) return false;
    }
    return true;
}

String SaveGames::pathOf(StringView slot, bool before) const { return platform::pathJoin(m_folder, String(slot) + (before ? ".before" : ".save")); }

bool SaveGames::save(StringView slot, const SaveInfo& info, Span<const u8> content, String* error) {
    const auto fail = [&](String message) {
        if (error) *error = move(message);
        return false;
    };
    if (!isSlotName(slot)) return fail("this is no name for a saved game");
    if (platform::createDirectory(m_folder.cStr()) != platform::FileError::None) return fail("the folder for saved games cannot be made");
    BinaryWriter writer;
    writer.writeString(info.title);
    writer.write(info.playTime);
    writer.write(Timestamp::now().nanoseconds / 1'000'000);
    writer.write(info.gameVersion);
    writer.writeVarU64(info.picture.size());
    writer.writeBytes(info.picture.data(), info.picture.size());
    Array<u8> packed;
    deflate(content, packed);
    writer.writeVarU64(content.size());
    writer.writeVarU64(packed.size());
    writer.writeBytes(packed.data(), packed.size());
    Array<u8> file;
    writeVersionedFile(kSaveFile, writer.bytes(), file);
    // The last one stays as the one before, if it is whole: a damaged one must not push out a good one.
    const String path = pathOf(slot);
    SaveInfo last;
    if (platform::fileExists(path.cStr()) && read(slot, last, nullptr, nullptr) && !last.restored) platform::moveFile(path.cStr(), pathOf(slot, true).cStr());
    if (const platform::FileError problem = platform::writeFileAtomic(path.cStr(), file.data(), file.size()); problem != platform::FileError::None) {
        return fail(String::format("the file cannot be written (%s)", platform::fileErrorName(problem)));
    }
    keep();
    return true;
}

bool SaveGames::read(StringView slot, SaveInfo& info, Array<u8>* content, String* error) {
    if (!isSlotName(slot)) {
        if (error) *error = "this is no name for a saved game";
        return false;
    }
    String problem = "there is no such saved game";
    for (u32 attempt = 0; attempt < 2; ++attempt) {
        Array<u8> bytes;
        if (platform::readFile(pathOf(slot, attempt == 1).cStr(), bytes) != platform::FileError::None) continue;
        VersionedFile file;
        String why;
        if (!file.open(kSaveFile, bytes.span(), &why)) {
            if (attempt == 0) problem = move(why);
            continue;
        }
        BinaryReader reader(file.content());
        SaveInfo found;
        found.slot = slot;
        found.title = reader.readString();
        found.playTime = reader.read<f64>();
        found.savedAt = reader.read<i64>();
        found.gameVersion = reader.read<u32>();
        const StringView picture = reader.readString();
        found.picture.resize(static_cast<u32>(picture.size()));
        for (u32 i = 0; i < found.picture.size(); ++i) found.picture[i] = static_cast<u8>(picture[i]);
        const u64 size = reader.readVarU64();
        const StringView packed = reader.readString();
        if (reader.failed() || size > kLargest) continue;
        if (content && (!inflate({reinterpret_cast<const u8*>(packed.data()), packed.size()}, *content, static_cast<usize>(size)) || content->size() != size)) continue;
        found.restored = attempt == 1;
        info = move(found);
        return true;
    }
    if (error) *error = move(problem);
    return false;
}

bool SaveGames::load(StringView slot, SaveInfo& info, Array<u8>& content, String* error) { return read(slot, info, &content, error); }
bool SaveGames::loadInfo(StringView slot, SaveInfo& info, String* error) { return read(slot, info, nullptr, error); }

bool SaveGames::exists(StringView slot) const {
    return isSlotName(slot) && (platform::fileExists(pathOf(slot).cStr()) || platform::fileExists(pathOf(slot, true).cStr()));
}

bool SaveGames::remove(StringView slot) {
    if (!exists(slot)) return false;
    const bool one = platform::deleteFile(pathOf(slot).cStr()) == platform::FileError::None;
    const bool two = platform::deleteFile(pathOf(slot, true).cStr()) == platform::FileError::None;
    keep();
    return one || two;
}

void SaveGames::list(Array<SaveInfo>& out) {
    out.clear();
    Array<String> slots;
    platform::DirectoryIterator files;
    if (files.open(m_folder.cStr()) != platform::FileError::None) return;
    platform::DirectoryEntry entry;
    while (files.next(entry)) {
        const StringView extension = platform::pathExtension(entry.name);
        if (entry.isDirectory || (extension != ".save" && extension != ".before")) continue;
        const String slot(platform::pathStem(entry.name));
        bool known = !isSlotName(slot);
        for (const String& other : slots) known = known || other == slot;
        if (!known) slots.push(slot);
    }
    for (const String& slot : slots) {
        SaveInfo info;
        if (read(slot, info, nullptr, nullptr)) out.push(move(info));
    }
    sort(out.span(), [](const SaveInfo& a, const SaveInfo& b) { return a.savedAt != b.savedAt ? a.savedAt > b.savedAt : a.slot.view() < b.slot.view(); });
}

String SaveGames::nextOf(StringView name, u32 count) {
    String best;
    i64 oldest = 0;
    for (u32 i = 1; i <= max(count, 1u); ++i) {
        String slot = String::format("%s %u", String(name).cStr(), i);
        SaveInfo info;
        if (!read(slot, info, nullptr, nullptr)) return slot;
        if (best.empty() || info.savedAt < oldest) best = move(slot), oldest = info.savedAt;
    }
    return best;
}

} // namespace nt::gameplay
