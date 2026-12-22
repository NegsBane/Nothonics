#include <Nothonics/Asset/Package.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Platform/Path.h>

// Layout: the header, the files' data, the index (entries by id) and the names. The index comes last, so
// that a package can be written without holding it in memory. Of a package in parts, version 2, the file has no data, and
// a list of the parts after the names.

namespace nt::asset {
namespace {

constexpr u32 kMagic = 0x4B50544Eu; // "NTPK"
constexpr u32 kVersion = 1, kVersionParts = 2;
constexpr const char* kPartEnding = ".ntpart";
constexpr u64 kDataAlignment = 16;

struct Header {
    u32 magic;
    u32 version;
    u32 count;
    u32 namesSize;
    u64 indexOffset;
    u64 indexHash; // of the index and the names (and parts)
};

String partFile(StringView package, u64 hash) {
    const StringView stem = platform::pathStem(package);
    return String::format("%.*s.parts/%016llx%s", static_cast<int>(stem.size()), stem.data(), static_cast<unsigned long long>(hash), kPartEnding);
}

bool fail(String* error, const char* message) {
    if (error) *error = message;
    return false;
}

} // namespace

String assetPath(StringView path) {
    String normal = platform::pathNormalize(path);
    const StringView view = normal.view();
    if (platform::pathIsAbsolute(view) || platform::pathRootLength(view) > 0 || view == "." || view == ".." || view.startsWith("../")) return String();
    return normal;
}

AssetId assetId(StringView path) {
    const String normal = assetPath(path);
    if (normal.empty()) return {};
    const u64 hash = fnv1a64(normal.view().data(), normal.size());
    return {hash ? hash : 1};
}

// --- Writing ---------------------------------------------------------------------------------------

bool PackageWriter::open(const char* path, u32 partSize) {
    cancel();
    m_path = path;
    m_partSize = partSize;
    if (partSize > 0) {
        const StringView stem = platform::pathStem(m_path);
        const String folder = platform::pathJoin(platform::pathParent(m_path), String::format("%.*s.parts", static_cast<int>(stem.size()), stem.data()));
        if (platform::createDirectory(folder.cStr()) != platform::FileError::None && !platform::directoryExists(folder.cStr())) return false;
    }
    m_temporary = m_path;
    m_temporary.append(".tmp");
    if (m_file.open(m_temporary.cStr(), platform::FileAccess::Write, platform::FileOpen::CreateOrTruncate) != platform::FileError::None) return false;
    const Header header{}; // the real one is written last
    return write(&header, sizeof(header));
}

bool PackageWriter::write(const void* data, usize size) {
    if (m_failed || !m_file.isOpen()) return false;
    if (m_partSize > 0 && m_offset >= sizeof(Header)) { // the header is in the file already
        const u32 at = m_part.size();
        m_part.resize(at + static_cast<u32>(size));
        if (size) copyMemory(m_part.data() + at, data, size);
        return true;
    }
    if (size && m_file.write(data, size) != size) m_failed = true;
    m_offset += size;
    return !m_failed;
}

bool PackageWriter::finishPart() {
    if (m_part.empty()) return true;
    const Part part{hash64(m_part.data(), m_part.size()), m_part.size(), 0};
    const String path = platform::pathJoin(platform::pathParent(m_path), partFile(m_path.view(), part.hash));
    platform::FileInfo info;
    const bool there = platform::fileInfo(path.cStr(), info) == platform::FileError::None && info.size == part.size; // from the last time
    if (!there && platform::writeFileAtomic(path.cStr(), m_part.data(), m_part.size()) != platform::FileError::None) m_failed = true;
    m_parts.push(part);
    m_part.clear();
    return !m_failed;
}

// Those of an older version of the package.
void PackageWriter::removeOldParts() {
    const StringView stem = platform::pathStem(m_path);
    const String folder = platform::pathJoin(platform::pathParent(m_path), String::format("%.*s.parts", static_cast<int>(stem.size()), stem.data()));
    struct Search {
        const Array<Part>& parts;
        Array<String> old;
    } search{m_parts, {}};
    platform::walkDirectory(folder.cStr(), false, [](const char* name, const platform::DirectoryEntry& entry, void* user) {
        Search& s = *static_cast<Search*>(user);
        const StringView view(name);
        if (entry.isDirectory || !view.endsWith(kPartEnding)) return true;
        for (const Part& part : s.parts) {
            if (view == String::format("%016llx%s", static_cast<unsigned long long>(part.hash), kPartEnding).view()) return true;
        }
        s.old.push(String(name));
        return true;
    }, &search);
    for (const String& name : search.old) platform::deleteFile(platform::pathJoin(folder, name).cStr());
}

bool PackageWriter::add(StringView name, Span<const u8> data, CompressionLevel level) {
    const String path = assetPath(name);
    const AssetId id = assetId(name);
    if (!id.valid() || m_byId.contains(id.value) || data.size() > kMaxU32 / 2) return false;
    Entry entry{};
    entry.id = id.value;
    entry.hash = hash64(data.data(), data.size());
    entry.size = static_cast<u32>(data.size());
    entry.nameOffset = m_names.size();
    entry.nameLength = static_cast<u32>(path.size());

    // A second hash with another seed: together they do not collide by accident.
    const u64 content = hashCombine(entry.hash, hash64(data.data(), data.size(), 0x4E544Bu) + data.size());
    if (const u32* same = m_byContent.find(content)) {
        entry.offset = m_entries[*same].offset;
        entry.storedSize = m_entries[*same].storedSize;
    } else {
        const u8 padding[kDataAlignment] = {};
        Array<u8> packed;
        if (level != CompressionLevel::Store) lzCompress(data, packed, level);
        const bool smaller = level != CompressionLevel::Store && packed.size() < data.size();
        entry.storedSize = smaller ? packed.size() : entry.size;
        if (m_partSize > 0) {
            // Where a part ends depends mostly on the names around it: so one changed file does not move the ends of all
            // the parts after it.
            const u32 most = m_partSize / 2 * 3;
            const bool chosen = m_part.size() >= m_partSize / 2 && hashMix(entry.id) % 8 == 0;
            if (!m_part.empty() && (chosen || m_part.size() + entry.storedSize > most) && !finishPart()) return false;
        }
        const u64 at = m_partSize > 0 ? m_part.size() : m_offset;
        if (!write(padding, static_cast<usize>((kDataAlignment - at % kDataAlignment) % kDataAlignment))) return false;
        entry.offset = m_partSize > 0 ? static_cast<u64>(m_parts.size()) << 32 | m_part.size() : m_offset;
        if (!write(smaller ? packed.data() : data.data(), entry.storedSize)) return false;
        m_byContent.set(content, m_entries.size());
    }
    m_byId.set(id.value, m_entries.size());
    for (const char c : path.view()) m_names.push(c);
    m_entries.push(entry);
    return true;
}

bool PackageWriter::finish() {
    const u8 padding[kDataAlignment] = {};
    const bool parts = m_partSize > 0;
    if (parts) {
        finishPart();
        m_partSize = 0; // the rest goes into the file
    }
    write(padding, static_cast<usize>((kDataAlignment - m_offset % kDataAlignment) % kDataAlignment));
    sort(m_entries.span(), [](const Entry& a, const Entry& b) { return a.id < b.id; });
    Header header{kMagic, parts ? kVersionParts : kVersion, m_entries.size(), m_names.size(), m_offset, 0};
    header.indexHash = hash64(m_names.data(), m_names.size(), hash64(m_entries.data(), static_cast<usize>(m_entries.size()) * sizeof(Entry)));
    write(m_entries.data(), static_cast<usize>(m_entries.size()) * sizeof(Entry));
    write(m_names.data(), m_names.size());
    if (parts) {
        header.indexHash = hash64(m_parts.data(), static_cast<usize>(m_parts.size()) * sizeof(Part), header.indexHash);
        write(m_parts.data(), static_cast<usize>(m_parts.size()) * sizeof(Part));
    }
    const bool ok = !m_failed && m_file.isOpen() && m_file.writeAt(&header, sizeof(header), 0) == sizeof(header);
    m_file.close();
    if (!ok || platform::moveFile(m_temporary.cStr(), m_path.cStr(), true) != platform::FileError::None) {
        cancel();
        return false;
    }
    m_temporary.clear();
    if (parts) removeOldParts();
    cancel();
    return true;
}

void PackageWriter::cancel() {
    m_file.close();
    if (!m_temporary.empty()) platform::deleteFile(m_temporary.cStr());
    m_temporary.clear();
    m_path.clear();
    m_offset = 0;
    m_failed = false;
    m_entries.clear();
    m_names.clear();
    m_partSize = 0;
    m_part = Array<u8>();
    m_parts.clear();
    m_byId.clear();
    m_byContent.clear();
}

// --- Reading ---------------------------------------------------------------------------------------

bool Package::open(const char* path, String* error) {
    close();
    if (m_file.open(path) != platform::FileError::None) return fail(error, "the package cannot be opened");
    m_data = {m_file.data(), static_cast<usize>(m_file.size())};
    m_path = path;
    return readIndex(error);
}

bool Package::open(const char* path, u64 offset, u64 size, String* error) {
    close();
    if (m_file.open(path) != platform::FileError::None) return fail(error, "the package cannot be opened");
    if (offset > m_file.size() || size > m_file.size() - offset) {
        close();
        return fail(error, "the package is cut off");
    }
    m_data = {m_file.data() + offset, static_cast<usize>(size)};
    return readIndex(error);
}

bool Package::open(Array<u8>&& data, String* error, StringView path) {
    close();
    m_path = String(path);
    m_memory = static_cast<Array<u8>&&>(data);
    m_data = m_memory.span();
    return readIndex(error);
}

void Package::close() {
    m_file.close();
    m_memory = Array<u8>();
    m_data = {};
    m_entries.clear();
    m_names = {};
    m_parts.clear();
    m_path.clear();
}

bool Package::readIndex(String* error) {
    const auto reject = [&](const char* message) {
        close();
        return fail(error, message);
    };
    Header header;
    if (m_data.size() < sizeof(header)) return reject("not a package");
    copyMemory(&header, m_data.data(), sizeof(header));
    if (header.magic != kMagic) return reject("not a package");
    if (header.version != kVersion && header.version != kVersionParts) return reject("a package of another version");
    const bool parts = header.version == kVersionParts;
    const u64 entryBytes = static_cast<u64>(header.count) * sizeof(PackageWriter::Entry);
    const u64 size = m_data.size();
    if (header.indexOffset < sizeof(header) || header.indexOffset > size || entryBytes + header.namesSize > size - header.indexOffset) return reject("the package is cut off");
    const u64 rest = size - header.indexOffset - entryBytes - header.namesSize;
    if (rest % sizeof(PackageWriter::Part) != 0 || (rest != 0) > parts) return reject("the package is cut off");
    const u8* const index = m_data.data() + header.indexOffset;
    m_names = {index + entryBytes, header.namesSize};
    u64 hash = hash64(m_names.data(), m_names.size(), hash64(index, static_cast<usize>(entryBytes)));
    if (parts) hash = hash64(m_names.data() + m_names.size(), static_cast<usize>(rest), hash);
    if (hash != header.indexHash) return reject("the package's index is damaged");
    m_parts.resize(static_cast<u32>(rest / sizeof(PackageWriter::Part)));
    if (rest) copyMemory(m_parts.data(), m_names.data() + m_names.size(), static_cast<usize>(rest));
    m_entries.resize(header.count);
    if (header.count) copyMemory(m_entries.data(), index, static_cast<usize>(entryBytes));
    for (u32 i = 0; i < header.count; ++i) {
        const PackageWriter::Entry& e = m_entries[i];
        const u32 part = static_cast<u32>(e.offset >> 32);
        if (parts && part >= m_parts.size()) return reject("the package's index is damaged");
        const u64 end = parts ? m_parts[part].size : header.indexOffset, offset = parts ? e.offset & 0xFFFFFFFFu : e.offset;
        if (offset > end || e.storedSize > end - offset || e.nameOffset > header.namesSize ||
            e.nameLength > header.namesSize - e.nameOffset || e.storedSize > e.size || e.size / 256 > e.storedSize || (i > 0 && m_entries[i - 1].id >= e.id)) {
            return reject("the package's index is damaged");
        }
    }
    return true;
}

u32 Package::find(AssetId id) const {
    u32 low = 0, high = m_entries.size();
    while (low < high) {
        const u32 middle = low + (high - low) / 2;
        if (m_entries[middle].id < id.value) low = middle + 1;
        else high = middle;
    }
    return low < m_entries.size() && m_entries[low].id == id.value ? low : kNotFound;
}

StringView Package::name(u32 index) const {
    const PackageWriter::Entry& e = m_entries[index];
    return {reinterpret_cast<const char*>(m_names.data()) + e.nameOffset, e.nameLength};
}

String Package::partPath(u32 part) const { return partFile(m_path.view(), m_parts[part].hash); }

bool Package::partValid(u32 part, Span<const u8> data) const {
    return data.size() == m_parts[part].size && hash64(data.data(), data.size()) == m_parts[part].hash;
}

bool Package::read(u32 index, Array<u8>& out) const {
    if (index >= m_entries.size()) return false;
    if (m_parts.empty()) return read(index, m_data, out);
    platform::MappedFile part;
    const String path = platform::pathJoin(platform::pathParent(m_path), partPath(partOf(index)));
    return part.open(path.cStr()) == platform::FileError::None && read(index, Span<const u8>(part.data(), static_cast<usize>(part.size())), out);
}

bool Package::read(u32 index, Span<const u8> part, Array<u8>& out) const {
    if (index >= m_entries.size()) return false;
    const PackageWriter::Entry& e = m_entries[index];
    const u64 offset = m_parts.empty() ? e.offset : e.offset & 0xFFFFFFFFu;
    if (offset > part.size() || e.storedSize > part.size() - offset) return false; // checked for the whole file, not for parts
    const Span<const u8> stored(part.data() + offset, e.storedSize);
    out.clear();
    out.resize(e.size);
    if (e.storedSize == e.size) {
        if (e.size) copyMemory(out.data(), stored.data(), e.size);
    } else if (!lzDecompress(stored, out.span())) {
        return false;
    }
    return hash64(out.data(), out.size()) == e.hash;
}

} // namespace nt::asset
