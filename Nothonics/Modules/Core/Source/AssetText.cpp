#include <Nothonics/Core/AssetText.h>

namespace nt {

bool isAssetText(Span<const u8> file) {
    usize i = file.size() >= 3 && file[0] == 0xEF && file[1] == 0xBB && file[2] == 0xBF ? 3 : 0;
    while (i < file.size() && (file[i] == ' ' || file[i] == '\t' || file[i] == '\r' || file[i] == '\n')) ++i;
    return i < file.size() && file[i] == '{';
}

bool parseAssetText(Span<const u8> file, JsonDocument& out, String* error) {
    StringView text(reinterpret_cast<const char*>(file.data()), file.size());
    if (text.startsWith("\xEF\xBB\xBF")) text = text.removePrefix(3);
    if (out.parse(text) && out.root().isObject()) return true;
    if (error) *error = out.error().message ? String::format("line %u: %s", out.error().line, out.error().message) : String("not a JSON object");
    return false;
}

StringView assetReference(const JsonValue& value) {
    const StringView text = value.asString();
    return text.size() > 1 && text[0] == '@' ? text.removePrefix(1) : StringView();
}

void findAssetReferences(const JsonValue& value, Array<String>& out) {
    if (const StringView path = assetReference(value); !path.empty()) {
        for (const String& known : out) {
            if (known == path) return;
        }
        out.push(String(path));
    }
    for (const JsonValue& item : value.items()) findAssetReferences(item, out);
    for (const JsonMember& member : value.members()) findAssetReferences(member.value, out);
}

} // namespace nt
