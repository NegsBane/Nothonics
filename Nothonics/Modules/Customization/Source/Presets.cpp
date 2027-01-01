#include <Nothonics/Customization/Presets.h>

#include <Nothonics/Customization/Chance.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::custom {

namespace {

struct Given {
    const Feature* feature;
    Value value;
};
Array<Given> given(const Preset& preset, const Catalog& catalog, const Sheet& sheet) {
    Array<Given> all;
    for (const JsonMember& member : preset.set->members()) {
        const u32 place = catalog.find(Name(member.key));
        Value value;
        if (place != kNoFeature && sheet.features[place].available && readGiven(member.value, sheet.features[place], value)) all.push(Given{&sheet.features[place], move(value)});
    }
    return all;
}
bool held(const Config& config, const Given& one) {
    const Value* const chosen = config.find(one.feature->id);
    return same(chosen ? *chosen : usual(*one.feature), one.value);
}

} // namespace

Array<const Preset*> presetsFor(const Catalog& catalog, Name species, Name sex, Name kind) {
    Array<const Preset*> all;
    const Sheet* const sheet = catalog.sheet(species, sex);
    if (!sheet) return all;
    for (const Preset& one : catalog.presets()) {
        if ((kind.isEmpty() || one.kind == kind) && suits(one.only, one.sex, *sheet)) all.push(&one);
    }
    return all;
}

bool wears(const Config& config, const Catalog& catalog, const Preset& preset) {
    const Sheet* const sheet = catalog.sheet(config.species, config.sex);
    if (!sheet) return false;
    const Array<Given> all = given(preset, catalog, *sheet);
    for (const Given& one : all) {
        if (!held(config, one)) return false;
    }
    return !all.empty();
}

Array<Fired> applyPreset(Config& config, const Catalog& catalog, const Preset& preset) {
    const Sheet* const sheet = catalog.sheet(config.species, config.sex);
    if (!sheet) return {};
    Config next = config;
    for (const Change& one : config.set) {
        const u32 place = catalog.find(one.id);
        for (const Name scope : preset.clear) {
            if (place != kNoFeature && covers(scope, sheet->features[place])) next.reset(one.id);
        }
    }
    for (const Preset* const other : presetsFor(catalog, config.species, config.sex, preset.kind)) {
        if (other->id == preset.id) continue;
        const Array<Given> brought = given(*other, catalog, *sheet);
        Array<Name> still;
        for (const Given& one : brought) {
            if (held(config, one)) still.push(one.feature->id);
        }
        if (still.size() * 2 < brought.size()) continue;
        for (const Name id : still) next.reset(id);
    }
    Array<Name> changed;
    for (Given& one : given(preset, catalog, *sheet)) next.put(*one.feature, move(one.value)), changed.push(one.feature->id);
    config = move(next);
    return settle(config, catalog, changed.span());
}

String makePreset(const Config& config, const Catalog& catalog, StringView id, StringView name, Name scope) {
    String text;
    JsonWriter writer(text);
    writer.beginObject().key("id").string(id).key("kind").string("own").key("name").string(name).key("clear").beginArray().string(scope.view()).endArray().key("set").beginObject();
    if (const Sheet* const sheet = catalog.sheet(config.species, config.sex)) {
        for (u32 place = 0; place < sheet->features.size(); ++place) {
            const Feature& feature = sheet->features[place];
            const Value* const value = config.find(feature.id);
            if (!value || !covers(scope, feature)) continue;
            // Where others have other ranges, the share says it better
            bool varies = false;
            for (u32 i = 0; i < catalog.species().size() && feature.kind == Kind::Slider && !varies; ++i) {
                for (const Name sex : catalog.species()[i].sexes) {
                    const Feature& other = catalog.sheet(catalog.species()[i].id, sex)->features[place];
                    varies = varies || (other.available && (other.min != feature.min || other.max != feature.max));
                }
            }
            writer.key(feature.id.view());
            if (varies) writer.beginObject().key("share").number(floor(shareOf(feature, value->number) * 10000.0 + 0.5) / 10000.0).endObject();
            else writeValue(writer, feature, *value);
        }
    }
    writer.endObject().endObject();
    return text;
}

namespace {
constexpr const char kLetters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

u32 valueOf(char c) { return c >= 'A' && c <= 'Z' ? static_cast<u32>(c - 'A') : c >= 'a' && c <= 'z' ? static_cast<u32>(c - 'a' + 26) : c >= '0' && c <= '9' ? static_cast<u32>(c - '0' + 52) : c == '-' ? 62u : c == '_' ? 63u : 64u; }
} // namespace

String toCode(StringView json) {
    String letters;
    for (usize i = 0; i < json.size(); i += 3) {
        const auto byte = [&](usize at) { return at < json.size() ? static_cast<u32>(static_cast<u8>(json[at])) : 0u; };
        const u32 three = byte(i) << 16 | byte(i + 1) << 8 | byte(i + 2), count = static_cast<u32>(min(json.size() - i, usize(3))) + 1;
        for (u32 k = 0; k < count; ++k) letters.append(kLetters[three >> (18 - 6 * k) & 63]);
    }
    return String::format("NT1.%s.%08x", letters.cStr(), hash32(letters.view()));
}

bool fromCode(StringView code, JsonDocument& json) {
    const auto space = [](char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; };
    while (!code.empty() && space(code[0])) code = code.substr(1, code.size() - 1);
    while (!code.empty() && space(code[code.size() - 1])) code = code.substr(0, code.size() - 1);
    if (code.startsWith("{")) return json.parse(code) && json.root().isObject();
    if (!code.startsWith("NT1.") || code.size() < 13) return false;
    const StringView letters = code.substr(4, code.size() - 13);
    if (!(String::format(".%08x", hash32(letters)) == code.substr(code.size() - 9, 9))) return false;
    String text;
    for (usize i = 0; i < letters.size(); i += 4) {
        const usize count = min(letters.size() - i, usize(4));
        u32 three = 0;
        for (usize k = 0; k < 4; ++k) {
            const u32 value = k < count ? valueOf(letters[i + k]) : 0u;
            if (value > 63) return false;
            three = three << 6 | value;
        }
        for (usize k = 0; k + 1 < count; ++k) text.append(static_cast<char>(three >> (16 - 8 * k) & 255));
    }
    return json.parse(text.view()) && json.root().isObject();
}

} // namespace nt::custom
