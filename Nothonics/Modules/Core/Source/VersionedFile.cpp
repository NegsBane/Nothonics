#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/VersionedFile.h>

namespace nt {
namespace {

struct Header {
    u32 magic;
    u32 type;
    u32 version;
    u32 size;
    u64 hash;
};
constexpr u32 kMagic = fileType("NTF1");

bool readHeader(Span<const u8> file, Header& out) {
    if (file.size() < sizeof(Header)) return false;
    copyMemory(&out, file.data(), sizeof(Header));
    return out.magic == kMagic;
}

} // namespace

void writeVersionedFile(const FileFormat& format, Span<const u8> content, Array<u8>& out) {
    const Header header{kMagic, format.type, format.version, static_cast<u32>(content.size()), hash64(content.data(), content.size())};
    out.clear();
    out.resize(static_cast<u32>(sizeof(header) + content.size()));
    copyMemory(out.data(), &header, sizeof(header));
    if (!content.empty()) copyMemory(out.data() + sizeof(header), content.data(), content.size());
}

bool isVersionedFile(const FileFormat& format, Span<const u8> file) {
    Header header;
    return readHeader(file, header) && header.type == format.type;
}

u32 versionOfFile(Span<const u8> file) {
    Header header;
    return readHeader(file, header) ? header.version : 0;
}

bool VersionedFile::open(const FileFormat& format, Span<const u8> file, String* error) {
    NT_ASSERT(format.upgrades.size() == format.version - format.oldest, "One upgrade from each older version");
    m_content = {};
    m_upgraded.clear();
    const auto fail = [&](String message) {
        if (error) *error = move(message);
        return false;
    };
    Header header;
    if (!readHeader(file, header) || header.type != format.type) return fail("not a file of this kind");
    if (header.version > format.version) return fail(String::format("made by a newer version (%u; this one reads up to %u)", header.version, format.version));
    if (header.version < format.oldest) return fail(String::format("too old (version %u; the oldest that can be read is %u)", header.version, format.oldest));
    if (header.size != file.size() - sizeof(header)) return fail("cut off");
    m_content = file.subspan(sizeof(header));
    if (hash64(m_content.data(), m_content.size()) != header.hash) {
        m_content = {};
        return fail("damaged");
    }
    for (u32 version = header.version; version < format.version; ++version) {
        Array<u8> newer;
        if (!format.upgrades[version - format.oldest](m_content, newer)) {
            m_content = {};
            return fail(String::format("cannot be brought from version %u to %u", version, version + 1));
        }
        m_upgraded = move(newer);
        m_content = m_upgraded.span();
    }
    return true;
}

} // namespace nt
