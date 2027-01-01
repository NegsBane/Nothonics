#include <Nothonics/Customization/Check.h>

#include <Nothonics/Core/Number.h>

namespace nt::custom {

const char* faultName(Issue::Fault fault) {
    constexpr const char* kNames[] = {"json", "version", "species", "sex", "unknown", "missing", "kind", "range", "option", "layers", "rule"};
    return kNames[static_cast<u32>(fault)];
}

namespace {

struct Checker {
    using Fault = Issue::Fault;
    const Sheet& sheet;
    Array<Issue>& issues;

    void add(Fault fault, StringView id, String&& text) { issues.push(Issue{fault, String(id), move(text)}); }
    static String named(StringView name, const char* what) { return String::format("%.*s: %s", static_cast<int>(name.size()), name.data(), what); }
    void single(const JsonValue& value, const Feature& feature, StringView id) {
        u32 color = 0;
        const bool right = feature.kind == Kind::Slider ? value.isNumber() : feature.kind == Kind::Toggle ? value.isBool() : feature.kind == Kind::Color ? readColor(value.asString(), color) : value.isString();
        if (!right) return add(Fault::Kind, id, named(feature.name, "this is no value for it."));
        if (feature.kind == Kind::Slider && !(value.asNumber() >= feature.min && value.asNumber() <= feature.max)) {
            String text = named(feature.name, "it goes from ");
            char number[kShortestBufferSize];
            text.append(StringView(number, printShortest(feature.min, number, sizeof(number)))).append(" to ");
            text.append(StringView(number, printShortest(feature.max, number, sizeof(number)))).append(".");
            add(Fault::Range, id, move(text));
        } else if (feature.kind == Kind::Choice && !feature.option(Name(value.asString()))) {
            add(Fault::Option, id, named(feature.name, String::format("%s cannot choose '%s'.", String(sheet.species->name).cStr(), String(value.asString()).cStr()).cStr()));
        }
    }
    void missing(const Feature& feature, StringView id) { add(Fault::Missing, id, named(sheet.species->name, String::format("%s is not available.", String(feature.name).cStr()).cStr())); }
};

} // namespace

Array<Issue> validate(StringView text, const Catalog& catalog) {
    JsonDocument document;
    document.parse(text);
    return validate(document.root(), catalog);
}

Array<Issue> validate(const JsonValue& json, const Catalog& catalog) {
    using Fault = Issue::Fault;
    Array<Issue> issues;
    if (!json.isObject()) return issues.push(Issue{Fault::Json, {}, "This is no configuration."}), issues;
    if (json["v"].asNumber(Config::kVersion) > Config::kVersion) issues.push(Issue{Fault::Version, {}, "It comes from a newer version."});
    const Name species(json["species"].asString()), sex(json["sex"].asString());
    const Sheet* const sheet = catalog.sheet(species, sex);
    if (!sheet) return issues.push(Issue{Fault::Species, {}, String::format("There is no species '%s'.", species.cStr())}), issues;
    Checker checker{*sheet, issues};
    if (!(sheet->sex == sex)) checker.add(Fault::Sex, {}, Checker::named(sheet->species->name, String::format("there is no sex '%s'.", sex.cStr()).cStr()));
    for (const JsonMember& member : json["set"].members()) {
        const u32 place = catalog.find(Name(member.key));
        if (place == kNoFeature) {
            checker.add(Fault::Unknown, member.key, String::format("There is no feature '%s'.", String(member.key).cStr()));
            continue;
        }
        const Feature& feature = sheet->features[place];
        if (!feature.available) checker.missing(feature, member.key);
        else if (feature.kind != Kind::Layers) checker.single(member.value, feature, member.key);
        else if (!member.value.isArray()) checker.add(Fault::Kind, member.key, Checker::named(feature.name, "this is no value for it."));
        else {
            if (member.value.size() > feature.most) checker.add(Fault::Layers, member.key, Checker::named(feature.name, String::format("no more than %u.", feature.most).cStr()));
            for (const JsonValue& layer : member.value.items()) {
                if (!layer.isObject()) checker.add(Fault::Kind, member.key, Checker::named(feature.name, "this is no value for it."));
                for (const JsonMember& part : layer.members()) {
                    const Feature* const field = feature.field(Name(part.key));
                    const String id = String::format("%s.%s", String(member.key).cStr(), String(part.key).cStr());
                    if (!field) checker.add(Fault::Unknown, id, Checker::named(feature.name, String::format("there is no '%s'.", String(part.key).cStr()).cStr()));
                    else if (!field->available) checker.missing(*field, id);
                    else checker.single(part.value, *field, id);
                }
            }
        }
    }
    if (Config config; config.read(json, catalog)) {
        const Array<Value> values = resolve(catalog, *sheet, config);
        for (const Rule& rule : catalog.rules()) {
            if (broken(rule, catalog, *sheet, values.span())) checker.add(Fault::Rule, rule.id.view(), String(rule.text));
        }
    }
    return issues;
}

bool repair(const JsonValue& json, const Catalog& catalog, Config& config, Changed* changed) {
    if (!config.read(json, catalog)) return false;
    Array<Fired> fired = settle(config, catalog);
    if (changed) changed->fired = move(fired), changed->lost.clear();
    return true;
}

bool convert(Config& config, const Catalog& catalog, Name species, Name sex, Changed* changed) {
    const Sheet *const before = catalog.sheet(config.species, config.sex), *const after = catalog.sheet(species, sex);
    if (!before || !after) return false;
    Config next;
    next.species = after->species->id, next.sex = after->sex, next.seed = config.seed;
    Array<Name> lost;
    const auto has = [](const Array<u32>& colors, f64 color) {
        for (const u32 one : colors) {
            if (one == static_cast<u32>(color)) return true;
        }
        return false;
    };
    for (const Change& one : config.set) {
        const u32 place = catalog.find(one.id);
        if (place == kNoFeature || !before->features[place].available) continue;
        const Feature &old = before->features[place], &feature = after->features[place];
        if (!feature.available) {
            lost.push(one.id);
            continue;
        }
        Value value = one.value;
        if (feature.kind == Kind::Slider) {
            if (old.min != feature.min || old.max != feature.max || old.number != feature.number) value.number = fromShare(feature, shareOf(old, value.number));
        } else if (feature.kind == Kind::Layers) {
            Array<Layer> layers;
            for (u32 i = 0; i < value.layers.size() && i < feature.most; ++i) {
                bool possible = true;
                Layer layer;
                for (Setting& setting : value.layers[i]) {
                    const Feature* const field = feature.field(setting.id);
                    if (!field || !field->available) continue;
                    // A ring in the tip of an ear is not worn elsewhere
                    possible = possible && (field->kind != Kind::Choice || field->option(Name(setting.text)));
                    if (field->kind == Kind::Slider) setting.number = fitted(*field, setting.number);
                    layer.push(move(setting));
                }
                if (possible) layers.push(move(layer));
            }
            if (layers.size() < value.layers.size()) lost.push(one.id);
            value.layers = move(layers);
        } else if ((feature.kind == Kind::Choice && !feature.option(Name(value.text))) || (feature.kind == Kind::Color && has(old.swatches, value.number) && !has(feature.swatches, value.number))) {
            lost.push(one.id); // green skin that was one of those of orcs is not taken along to elves; a color of one's own is
            continue;
        }
        next.put(feature, move(value));
    }
    config = move(next);
    Array<Fired> fired = settle(config, catalog);
    if (changed) changed->fired = move(fired), changed->lost = move(lost);
    return true;
}

} // namespace nt::custom
