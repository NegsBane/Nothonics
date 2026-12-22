#include "Payload.h"

#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::setup {
namespace {

struct Footer {
    u64 magic;
    u64 offset;
    u64 size;
};
constexpr u64 kFooterMagic = 0x317075746553544Eull; // "NTSetup1"

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

bool sameName(StringView a, StringView b) {
    if (a.size() != b.size()) return false;
    for (usize i = 0; i < a.size(); ++i) {
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}

// Relative, inside the folder, and no name that Windows treats in a special way.
bool safePath(StringView path) {
    if (path.empty() || path.size() > 1000) return false;
    usize start = 0;
    for (usize i = 0; i <= path.size(); ++i) {
        if (i < path.size() && path[i] != '/') {
            const char c = path[i];
            if (static_cast<u8>(c) < 32 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
            continue;
        }
        if (i == start) return false;
        const char last = path[i - 1];
        if (last == '.' || last == ' ') return false; // also "." and ".."
        start = i + 1;
    }
    return !sameName(path, kUninstaller) && !sameName(path, kRecord);
}

} // namespace

u64 SetupInfo::bytes() const {
    u64 sum = 0;
    for (const SetupFile& f : files) sum += f.size;
    return sum;
}

const SetupFile* SetupInfo::find(StringView path) const {
    for (const SetupFile& f : files) {
        if (sameName(f.path, path)) return &f;
    }
    return nullptr;
}

void writeInfo(const SetupInfo& info, String& text) {
    JsonWriter json(text, true);
    json.beginObject();
    json.key("id").string(info.id).key("name").string(info.name).key("version").string(info.version);
    json.key("company").string(info.company).key("program").string(info.program).key("registered").boolean(info.registered);
    json.key("files").beginArray();
    for (const SetupFile& f : info.files) json.beginObject().key("path").string(f.path).key("size").integer(static_cast<i64>(f.size)).endObject();
    json.endArray().endObject();
}

bool readInfo(StringView text, SetupInfo& info) {
    JsonDocument document;
    if (!document.parse(text)) return false;
    const JsonValue& root = document.root();
    info.id = root["id"].asString();
    info.name = root["name"].asString();
    info.version = root["version"].asString();
    info.company = root["company"].asString();
    info.program = root["program"].asString();
    info.registered = root["registered"].asBool();
    info.files.clear();
    for (const JsonValue& item : root["files"].items()) {
        SetupFile file{String(item["path"].asString()), static_cast<u64>(max<i64>(item["size"].asInt(), 0))};
        if (!safePath(file.path)) return false;
        info.files.push(move(file));
    }
    // The id becomes a part of a registry key.
    if (info.id.empty() || info.name.empty()) return false;
    for (const char c : info.id.view()) {
        if (c == '\\' || c == '/' || static_cast<u8>(c) < 32) return false;
    }
    return info.program.empty() || info.find(info.program) != nullptr;
}

String partName(u32 file, u32 part) { return String::format("%u/%u", file, part); }

bool openPayload(const char* program, Payload& payload, bool& present) {
    present = false;
    platform::File file;
    if (file.open(program, platform::FileAccess::Read) != platform::FileError::None) return false;
    const u64 size = file.size();
    payload.programSize = size;
    Footer footer{};
    if (size < sizeof(footer) || file.readAt(&footer, sizeof(footer), size - sizeof(footer)) != sizeof(footer)) return false;
    if (footer.magic != kFooterMagic) return true;
    present = true;
    if (footer.offset > size || footer.size != size - sizeof(footer) - footer.offset) return false;
    payload.programSize = footer.offset;
    file.close();
    Array<u8> text;
    return payload.package.open(program, footer.offset, footer.size) && payload.package.read(payload.package.find(asset::assetId("Setup.json")), text) &&
           readInfo({reinterpret_cast<const char*>(text.data()), text.size()}, payload.info);
}

bool appendPayload(const char* program, const char* package) {
    platform::MappedFile from;
    platform::File to;
    if (from.open(package) != platform::FileError::None || to.open(program, platform::FileAccess::ReadWrite) != platform::FileError::None) return false;
    const u64 padding = (4096 - to.size() % 4096) % 4096;
    const u8 zeros[4096] = {};
    const Footer footer{kFooterMagic, to.size() + padding, from.size()};
    return to.seek(0, platform::SeekOrigin::End) && to.write(zeros, padding) == padding && to.write(from.data(), from.size()) == from.size() &&
           to.write(&footer, sizeof(footer)) == sizeof(footer);
}

bool readPart(const Payload& payload, u32 file, u32 part, Array<u8>& data) {
    const u64 size = payload.info.files[file].size, start = static_cast<u64>(part) * kPartSize;
    return start <= size && payload.package.read(payload.package.find(asset::assetId(partName(file, part))), data) && data.size() == min<u64>(size - start, kPartSize);
}

} // namespace nt::setup
