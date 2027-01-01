#include <Nothonics/Customization/Catalog.h>

namespace nt::custom {

namespace {

// Names are looked for among strings and arrays of them: "elf" is the same as ["elf"]
bool names(const JsonValue& json, Name wanted) {
    if (json.isString()) return json.asString() == wanted.view();
    for (const JsonValue& item : json.items()) {
        if (item.asString() == wanted.view()) return true;
    }
    return false;
}
bool names(const JsonValue& json, const Species& species) { return names(json, species.id) || (!species.like.isEmpty() && names(json, species.like)); }

void readNames(const JsonValue& json, Array<Name>& out) {
    if (json.isString()) out.push(Name(json.asString()));
    for (const JsonValue& item : json.items()) out.push(Name(item.asString()));
}

void readConditions(const JsonValue& json, Array<Condition>& out) {
    using Test = Condition::Test;
    if (json.isObject()) {
        Condition& one = out.emplace();
        one.id = Name(json["id"].asString());
        const auto to = [&](Test test, const JsonValue& value) {
            one.test = test;
            if (value.isBool()) one.number = value.asBool() ? 1.0 : 0.0;
            else if (value.isNumber()) one.number = value.asNumber();
            else readNames(value, one.names);
        };
        if (const JsonValue* any = json.find("any")) one.test = Test::Any, readConditions(*any, one.any);
        else if (const JsonValue* is = json.find("is")) to(Test::Is, *is);
        else if (const JsonValue* isNot = json.find("not")) to(Test::Not, *isNot);
        else if (const JsonValue* in = json.find("in")) to(Test::In, *in);
        else if (const JsonValue* notIn = json.find("notIn")) to(Test::NotIn, *notIn);
        else if (const JsonValue* above = json.find("above")) to(Test::Above, *above);
        else if (const JsonValue* below = json.find("below")) to(Test::Below, *below);
        return;
    }
    for (const JsonValue& item : json.items()) readConditions(item, out);
}

// One with the same id takes the place of the earlier one
template <typename T>
void put(Array<T>& all, T&& one) {
    for (T& known : all) {
        if (known.id == one.id) return void(known = move(one));
    }
    all.push(move(one));
}

} // namespace

bool readColor(StringView text, u32& color) {
    if (text.size() != 7 || text[0] != '#') return false;
    u32 value = 0;
    for (usize i = 1; i < 7; ++i) {
        const char c = text[i];
        const u32 digit = c >= '0' && c <= '9' ? static_cast<u32>(c - '0') : c >= 'a' && c <= 'f' ? static_cast<u32>(c - 'a' + 10) : c >= 'A' && c <= 'F' ? static_cast<u32>(c - 'A' + 10) : 16u;
        if (digit > 15) return false;
        value = value << 4 | digit;
    }
    color = value;
    return true;
}
String writeColor(u32 color) { return String::format("#%06x", color & 0xFFFFFFu); }

const Option* Feature::option(Name wanted) const {
    for (const Option& one : options) {
        if (one.id == wanted) return &one;
    }
    return nullptr;
}
const Feature* Feature::field(Name wanted) const {
    for (const Feature& one : fields) {
        if (one.id == wanted) return &one;
    }
    return nullptr;
}

bool Species::isOneOf(const Array<Name>& names) const {
    for (const Name one : names) {
        if (is(one)) return true;
    }
    return false;
}

bool covers(Name scope, const Feature& feature) {
    if (scope == feature.id || scope == feature.category) return true;
    const StringView text = scope.view(), category = feature.category.view(), group = feature.group.view();
    return text == "*" || (text.size() == category.size() + 1 + group.size() && text.startsWith(category) && text[category.size()] == '/' && text.endsWith(group));
}

bool suits(const Array<Name>& only, Name sex, const Sheet& sheet) { return (only.empty() || sheet.species->isOneOf(only)) && (sex.isEmpty() || sex == sheet.sex); }

Preset readPreset(const JsonValue& json) {
    Preset preset;
    preset.id = Name(json["id"].asString()), preset.kind = Name(json["kind"].asString()), preset.name = json["name"].asString(), preset.text = json["text"].asString();
    preset.sex = Name(json["sex"].asString()), preset.set = &json["set"];
    readNames(json["only"], preset.only), readNames(json["clear"], preset.clear);
    return preset;
}

bool Catalog::add(StringView json) {
    auto file = makeUnique<JsonDocument>();
    if (!file->parse(json)) {
        m_problems.push(String::format("line %u: %s", file->error().line, file->error().message ? file->error().message : "not JSON"));
        return false;
    }
    m_files.push(move(file));
    return true;
}

// The last word about any of them counts: a category is off, but one of its features is on again
bool Catalog::turnedOff(Name a, Name b, Name c) const {
    Switch last{false, 0};
    const Name ids[] = {a, b, c};
    for (const Name id : ids) {
        const Switch* const one = id.isEmpty() ? nullptr : m_switches.find(id);
        if (one && one->at >= last.at) last = *one;
    }
    return last.off;
}
bool Catalog::turnedOff(StringView a, StringView between, Name b) const {
    return !m_switches.empty() && turnedOff(Name(String::format("%.*s%.*s%s", static_cast<int>(a.size()), a.data(), static_cast<int>(between.size()), between.data(), b.cStr()).view()));
}

Array<u32> Catalog::palette(StringView name) const {
    Array<u32> colors;
    for (u32 i = m_files.size(); i-- > 0 && colors.empty();) {
        for (const JsonValue& text : m_files[i]->root()["palettes"][name].items()) {
            if (u32 color = 0; readColor(text.asString(), color)) colors.push(color);
        }
    }
    return colors;
}

void Catalog::readOptions(const JsonValue& from, const Species& species, Array<Option>& options) {
    const auto add = [&](const JsonValue& json, StringView list) {
        if ((!json["only"].isNull() && !names(json["only"], species)) || names(json["not"], species)) return;
        Option option;
        option.id = Name(json["id"].asString()), option.name = json["name"].asString(json["id"].asString());
        if (!list.empty() && turnedOff(list, ":", option.id)) return;
        option.kind = Name(json["kind"].asString()), option.theme = Name(json["theme"].asString()), option.data = &json;
        for (Option& known : options) {
            if (known.id == option.id) return void(known = option);
        }
        options.push(option);
    };
    for (const JsonValue& json : from.items()) add(json, {});
    if (!from.isObject()) return;
    const JsonValue& kinds = from["kind"];
    const StringView list = from["list"].asString();
    for (const UniquePtr<JsonDocument>& file : m_files) {
        for (const JsonValue& json : file->root()["lists"][list].items()) {
            if (kinds.isNull() || names(kinds, Name(json["kind"].asString()))) add(json, list);
        }
    }
}

Feature Catalog::read(const Raw& raw, const Species& species, Name sex, Name owner) {
    // What was written last counts; in each piece that for this species and sex stands over the rest
    const auto special = [&](const JsonValue& json, StringView key) -> const JsonValue* {
        const Span<const JsonValue> cases = json["for"].items();
        for (u32 i = static_cast<u32>(cases.size()); i-- > 0;) {
            const JsonValue &one = cases[i], &of = one["species"], &by = one["sex"];
            if ((of.isNull() || names(of, species)) && (by.isNull() || names(by, sex)) && one.find(key)) return one.find(key);
        }
        return nullptr;
    };
    const auto plain = [&](StringView key) -> const JsonValue& {
        for (u32 i = raw.written.size(); i-- > 0;) {
            if (const JsonValue* const found = raw.written[i]->find(key)) return *found;
        }
        return JsonValue::null();
    };
    const auto get = [&](StringView key) -> const JsonValue& {
        for (u32 i = raw.written.size(); i-- > 0;) {
            if (const JsonValue* const found = special(*raw.written[i], key)) return *found;
            if (const JsonValue* const found = raw.written[i]->find(key)) return *found;
        }
        return JsonValue::null();
    };
    Feature f;
    f.id = Name(plain("id").asString()), f.category = raw.category, f.group = Name(plain("group").asString()), f.data = raw.written[0], f.random = &get("random");
    f.name = get("name").asString(f.id.view()), f.text = get("text").asString(), f.low = get("low").asString(), f.high = get("high").asString(), f.unit = get("unit").asString();
    const Name path = owner.isEmpty() ? f.id : Name(String::format("%s.%s", owner.cStr(), f.id.cStr()).view());
    const JsonValue& only = plain("only");
    bool allowed = only.isNull() || names(only, species);
    for (const JsonValue* const written : raw.written) allowed = allowed || names((*written)["only+"], species);
    f.available = allowed && !names(plain("not"), species) && !raw.off && (owner.isEmpty() || !turnedOff(path));
    readConditions(get("when"), f.when);
    const StringView kind = plain("kind").asString();
    // What this species does not have has its plain default, whatever is said about those that do
    const JsonValue& usual = f.available ? get("default") : plain("default");
    if (kind == "slider") {
        f.kind = Kind::Slider, f.min = get("min").asNumber(0.0), f.max = get("max").asNumber(1.0), f.step = get("step").asNumber(0.0), f.number = usual.asNumber(0.0);
        if (!(f.min <= f.max)) m_problems.push(String::format("%s: the smallest is above the largest", path.cStr()));
        else f.number = f.number < f.min ? f.min : f.number > f.max ? f.max : f.number;
    } else if (kind == "toggle") f.kind = Kind::Toggle, f.max = 1.0, f.number = usual.asBool() ? 1.0 : 0.0;
    else if (kind == "color") {
        f.kind = Kind::Color, f.max = 16777215.0;
        u32 color = 0;
        if (!readColor(usual.asString(), color)) m_problems.push(String::format("%s: its default is no color", path.cStr()));
        f.number = color;
        const JsonValue& swatches = get("swatches");
        if (swatches.isString()) f.swatches = palette(swatches.asString());
        else if (swatches.isNull()) f.swatches = palette("any");
        for (const JsonValue& text : swatches.items()) {
            if (readColor(text.asString(), color)) f.swatches.push(color);
        }
    } else if (kind == "choice") {
        f.kind = Kind::Choice, f.choice = Name(usual.asString());
        readOptions(get("choices"), species, f.options);
        for (const JsonValue* const written : raw.written) readOptions((*written)["choices+"], species, f.options);
        const bool offered = f.option(f.choice);
        f.options.removeIf([&](const Option& one) { return turnedOff(path.view(), ":", one.id); });
        if (f.available && !f.option(f.choice)) {
            if (!offered) m_problems.push(String::format("%s: its default '%s' is none of the choices of %s", path.cStr(), f.choice.cStr(), species.id.cStr()));
            if (f.options.empty()) f.available = false;
            else f.choice = f.options[0].id;
        }
    } else if (kind == "layers") {
        f.kind = Kind::Layers, f.most = static_cast<u32>(get("max").asInt(8));
        for (const JsonValue& field : plain("fields").items()) {
            Raw one{{}, false, {}};
            one.written.push(&field);
            f.fields.push(read(one, species, sex, f.id));
        }
    } else if (kind == "picture") f.kind = Kind::Picture;
    else m_problems.push(String::format("%s: there is no kind '%s'", path.cStr(), String(kind).cStr())), f.available = false;
    return f;
}

void Catalog::readSpecies(const JsonMember& member) {
    const Name id(member.key);
    if (turnedOff("species", ":", id)) return;
    Species* one = nullptr;
    for (Species& known : m_species) {
        if (known.id == id) one = &known;
    }
    if (!one) one = &m_species.emplace(), one->id = id, one->name = member.key;
    const JsonValue &json = member.value, &age = json["age"];
    one->name = json["name"].asString(one->name);
    if (json["like"].isString()) one->like = Name(json["like"].asString());
    if (json.find("sexes")) one->sexes.clear(), readNames(json["sexes"], one->sexes);
    if (one->sexes.empty()) one->sexes.push(Name("none"));
    one->adult = age["adult"].asNumber(one->adult), one->old = age["old"].asNumber(one->old), one->oldest = age["max"].asNumber(one->oldest);
}

void Catalog::readCategory(const JsonValue& file) {
    const JsonValue& json = file["category"];
    const Name id(json["id"].asString());
    Category* category = nullptr;
    for (Category& known : m_categories) {
        if (known.id == id) category = &known;
    }
    if (!category) category = &m_categories.emplace(), category->id = id, category->name = json["id"].asString(), category->focus = Name("body"), category->order = m_categories.size();
    category->name = json["name"].asString(category->name), category->text = json["text"].asString(category->text), category->order = json["order"].asNumber(category->order);
    if (json["focus"].isString()) category->focus = Name(json["focus"].asString());
    for (const JsonValue& written : file["groups"].items()) {
        const Name name(written["id"].asString());
        Group* group = nullptr;
        for (Group& known : category->groups) {
            if (known.id == name) group = &known;
        }
        if (!group) group = &category->groups.emplace(), group->id = name, group->name = written["id"].asString(), group->focus = category->focus, group->data = &written;
        group->name = written["name"].asString(group->name), group->text = written["text"].asString(group->text);
        if (written["focus"].isString()) group->focus = Name(written["focus"].asString());
        if (written["expression"].isString()) group->expression = Name(written["expression"].asString());
    }
    for (const JsonValue& feature : file["features"].items()) {
        const Name named(feature["id"].asString());
        if (!m_places.insert(named, m_features.size()).inserted) {
            m_problems.push(String::format("%s is there twice", named.cStr()));
            continue;
        }
        Raw& raw = m_features.emplace(Raw{id, false, {}});
        raw.written.push(&feature);
    }
}

bool Catalog::finish() {
    m_species.clear(), m_categories.clear(), m_features.clear(), m_places.clear(), m_rules.clear(), m_presets.clear(), m_schemes.clear(), m_chances.clear(), m_switches.clear(), m_sheets.clear();
    u32 at = 0;
    for (const UniquePtr<JsonDocument>& file : m_files) {
        for (const JsonValue& id : file->root()["disable"].items()) m_switches.set(Name(id.asString()), Switch{true, at++});
        for (const JsonValue& id : file->root()["enable"].items()) m_switches.set(Name(id.asString()), Switch{false, at++});
    }
    for (const UniquePtr<JsonDocument>& file : m_files) {
        const JsonValue& root = file->root();
        for (const JsonMember& member : root["species"].members()) readSpecies(member);
        if (root["category"].isObject()) readCategory(root);
        for (const JsonValue& more : root["categories"].items()) readCategory(more);
        for (const JsonMember& member : root["change"].members()) {
            if (const u32* const place = m_places.find(Name(member.key))) m_features[*place].written.push(&member.value);
            else m_problems.push(String::format("%s is changed, but there is no such feature", String(member.key).cStr()));
        }
        if (root["random"].isObject()) m_chances.push(&root["random"]);
        for (const JsonValue& json : root["rules"].items()) {
            Rule rule;
            rule.id = Name(json["id"].asString()), rule.text = json["text"].asString(), rule.set = &json["set"], rule.back = &json["back"];
            readNames(json["only"], rule.only), readConditions(json["if"], rule.if_), readConditions(json["must"], rule.must);
            if (!turnedOff("rule", ":", rule.id)) put(m_rules, move(rule));
        }
        for (const JsonValue& json : root["presets"].items()) {
            Preset preset = readPreset(json);
            if (!turnedOff("preset", ":", preset.id)) put(m_presets, move(preset));
        }
        for (const JsonValue& json : root["schemes"].items()) {
            Scheme scheme;
            scheme.id = Name(json["id"].asString()), scheme.group = Name(json["group"].asString()), scheme.sex = Name(json["sex"].asString()), scheme.weight = json["weight"].asNumber(1.0), scheme.set = &json["set"];
            readNames(json["only"], scheme.only);
            if (!turnedOff("scheme", ":", scheme.id)) put(m_schemes, move(scheme));
        }
    }
    // In their order; those of the same stay as they came
    for (u32 i = 1; i < m_categories.size(); ++i) {
        for (u32 k = i; k > 0 && m_categories[k].order < m_categories[k - 1].order; --k) swap(m_categories[k], m_categories[k - 1]);
    }
    if (!m_switches.empty()) {
        for (Raw& raw : m_features) {
            StringView group;
            for (const JsonValue* const written : raw.written) group = (*written)["group"].asString(group);
            raw.off = turnedOff(raw.category, Name(String::format("%s/%s", raw.category.cStr(), String(group).cStr()).view()), Name((*raw.written[0])["id"].asString()));
        }
    }
    for (const Species& species : m_species) {
        for (const Name sex : species.sexes) {
            auto sheet = makeUnique<Sheet>();
            sheet->species = &species, sheet->sex = sex;
            sheet->features.reserve(m_features.size());
            for (const Raw& raw : m_features) sheet->features.push(read(raw, species, sex));
            m_sheets.push(move(sheet));
        }
    }
    return m_problems.empty();
}

const Sheet* Catalog::sheet(Name species, Name sex) const {
    const Sheet* first = nullptr;
    for (const UniquePtr<Sheet>& sheet : m_sheets) {
        if (!(sheet->species->id == species)) continue;
        if (sheet->sex == sex) return sheet.get();
        if (!first) first = sheet.get();
    }
    return first;
}

u32 Catalog::find(Name feature) const {
    const u32* const place = m_places.find(feature);
    return place ? *place : kNoFeature;
}

} // namespace nt::custom
