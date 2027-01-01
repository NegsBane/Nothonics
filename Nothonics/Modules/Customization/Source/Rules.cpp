#include <Nothonics/Customization/Rules.h>

#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::custom {

bool readGiven(const JsonValue& json, const Feature& feature, Value& value) {
    if (feature.kind != Kind::Slider || !json.isObject()) return readValue(json, feature, value);
    const JsonValue& share = json["share"];
    if (!share.isNumber()) return false;
    value = {}, value.number = fromShare(feature, clamp(share.asNumber(), -1.0, 1.0));
    return true;
}

bool broken(const Rule& rule, const Catalog& catalog, const Sheet& sheet, Span<const Value> values) {
    return suits(rule.only, {}, sheet) && holds(rule.if_.span(), catalog, sheet, values) && !holds(rule.must.span(), catalog, sheet, values);
}

namespace {

// False: something of it cannot be, or there is nothing.
bool apply(Config& config, const JsonValue& given, const Catalog& catalog, const Sheet& sheet) {
    if (given.members().empty()) return false;
    for (const JsonMember& member : given.members()) {
        const u32 place = catalog.find(Name(member.key));
        Value value;
        if (place == kNoFeature || !sheet.features[place].available || !readGiven(member.value, sheet.features[place], value)) return false;
        config.put(sheet.features[place], move(value));
    }
    return true;
}

} // namespace

Array<Fired> settle(Config& config, const Catalog& catalog, Span<const Name> changed, Span<const Name> fixed) {
    Array<Fired> fired;
    const Sheet* const sheet = catalog.sheet(config.species, config.sex);
    const Array<Rule>& rules = catalog.rules();
    if (!sheet || rules.empty()) return fired;
    // Each rule may do both things once, so this comes to an end
    Array<u8> did;
    did.resize(rules.size());
    const auto kept = [&](const JsonValue& given) {
        for (const JsonMember& member : given.members()) {
            const Name id(member.key);
            const u32 place = catalog.find(id);
            for (const Name one : changed) {
                if (one == id) return true;
            }
            for (const Name scope : fixed) {
                if (place != kNoFeature && covers(scope, sheet->features[place])) return true;
            }
        }
        return false;
    };
    for (bool went = true; went;) {
        went = false;
        const Array<Value> values = resolve(catalog, *sheet, config);
        for (u32 i = 0; i < rules.size() && !went; ++i) {
            const Rule& rule = rules[i];
            if (did[i] == 3 || !broken(rule, catalog, *sheet, values.span())) continue;
            const bool backFirst = kept(*rule.set);
            const bool ways[] = {backFirst, !backFirst};
            for (const bool back : ways) {
                const u8 bit = back ? 2 : 1;
                if (did[i] & bit) continue;
                did[i] |= bit;
                const JsonValue& given = back ? *rule.back : *rule.set;
                Config next = config;
                if (!apply(next, given, catalog, *sheet) || broken(rule, catalog, *sheet, resolve(catalog, *sheet, next).span())) continue; // it would not help
                config = move(next);
                Fired& one = fired.emplace(Fired{&rule, back, {}});
                for (const JsonMember& member : given.members()) one.changed.push(Name(member.key));
                went = true;
                break;
            }
        }
    }
    return fired;
}

String describe(const Condition& condition, const Catalog& catalog, const Sheet& sheet) {
    using Test = Condition::Test;
    String text;
    if (condition.test == Test::Any) {
        for (const Condition& one : condition.any) text.appendFormat("%s%s", text.empty() ? "" : ", or ", describe(one, catalog, sheet).cStr());
        return text;
    }
    const u32 place = catalog.find(condition.id);
    if (place == kNoFeature) return String(condition.id.view());
    const Feature& feature = sheet.features[place];
    char number[kShortestBufferSize];
    const StringView digits(number, printShortest(condition.number, number, sizeof(number)));
    text = feature.name;
    if (condition.test == Test::Above) return text.append(": more than ").append(digits), text;
    if (condition.test == Test::Below) return text.append(": less than ").append(digits), text;
    const bool yes = condition.test == Test::Is || condition.test == Test::In;
    if (condition.names.empty()) {
        if (feature.kind == Kind::Toggle) return text.append((condition.number != 0.0) == yes ? ": on" : ": off"), text;
        return text.append(yes ? ": " : ": not ").append(digits), text;
    }
    text.append(yes ? ": " : ": other than ");
    for (u32 i = 0; i < condition.names.size(); ++i) {
        const Option* const option = feature.option(condition.names[i]);
        text.append(i ? " or " : "").append(option ? option->name : condition.names[i].view());
    }
    return text;
}

Array<Reason> whyNot(const Config& config, const Catalog& catalog, Name id, Name option) {
    Array<Reason> reasons;
    const Sheet* const sheet = catalog.sheet(config.species, config.sex);
    const u32 place = catalog.find(id);
    const Feature* const feature = sheet && place != kNoFeature ? &sheet->features[place] : nullptr;
    const auto missing = [&](StringView what) {
        reasons.push(Reason{Reason::Kind::Missing, String::format("%s: %s is not available.", sheet ? String(sheet->species->name).cStr() : config.species.cStr(), String(what).cStr()), {}, {}});
    };
    if (!feature || !feature->available) return missing(feature ? feature->name : id.view()), reasons;
    const Array<Value> values = resolve(catalog, *sheet, config);
    for (const Condition& one : feature->when) {
        if (!holds(one, catalog, *sheet, values.span())) reasons.push(Reason{Reason::Kind::Needs, String::format("Needs %s.", describe(one, catalog, *sheet).cStr()), {}, {}});
    }
    if (option.isEmpty()) return reasons;
    if (!feature->option(option)) return missing(option.view()), reasons;
    // As if it were chosen
    Config tried = config;
    Value value;
    value.text = String(option.view());
    tried.put(*feature, move(value));
    for (Fired& one : settle(tried, catalog, {&id, 1})) reasons.push(Reason{Reason::Kind::Rule, String(one.rule->text), one.rule->id, move(one.changed)});
    return reasons;
}

} // namespace nt::custom
