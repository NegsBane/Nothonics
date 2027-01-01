#include <Nothonics/Customization/Randomize.h>

#include <Nothonics/Customization/Chance.h>
#include <Nothonics/Math/Scalar.h>

// Every number here has to come out as in Web/random.ts: the same operations in the same order, and chance asked as often.
namespace nt::custom {

namespace {

bool names(const JsonValue& json, StringView wanted) {
    if (json.isString()) return json.asString() == wanted;
    for (const JsonValue& item : json.items()) {
        if (item.asString() == wanted) return true;
    }
    return false;
}

// How chance goes about one feature: what was said last counts, weights and fields add up
struct Rules {
    bool in = true; // false: it stays out
    bool scheme = false; // `is` comes from one
    const JsonValue* is = nullptr;
    Array<JsonMember> said;

    void lay(const JsonValue& json) {
        for (const JsonMember& member : json.members()) {
            if (member.key == "species" || member.key == "sex") continue;
            if (member.key == "is") is = &member.value;
            said.push(member);
        }
    }
    void add(const JsonValue& json, const Sheet& sheet) {
        if (json.isNull()) return;
        if (json.isBool() && !json.asBool()) return in = false, is = nullptr, said.clear();
        in = true;
        if (!json.isObject()) return void(json.isBool() || (is = &json));
        lay(json), lay(json["sex"][sheet.sex.view()]);
        for (const JsonMember& member : json["species"].members()) {
            if (sheet.species->is(Name(member.key))) lay(member.value), lay(member.value["sex"][sheet.sex.view()]);
        }
    }
    bool has(StringView key) const {
        for (const JsonMember& one : said) {
            if (one.key == key) return true;
        }
        return false;
    }
    const JsonValue& get(StringView key) const {
        for (u32 i = said.size(); i-- > 0;) {
            if (said[i].key == key) return said[i].value;
        }
        return JsonValue::null();
    }
    // Of one thing in "weights" or "fields"
    const JsonValue& get(StringView key, StringView part) const {
        for (u32 i = said.size(); i-- > 0;) {
            if (!(said[i].key == key)) continue;
            if (const JsonValue* const found = said[i].value.find(part)) return *found;
            if (!said[i].value.isObject()) break; // what is no list ends it
        }
        return JsonValue::null();
    }
    bool empty() const { return said.empty() && !is; }
    bool allowed(StringView id) const {
        const JsonValue& only = get("in");
        return (only.isNull() || names(only, id)) && !names(get("not"), id);
    }
};

f64 brightness(u32 color) { return static_cast<f64>((color >> 16) * 3 + (color >> 8 & 255) * 6 + (color & 255)) / 2550.0; }
// Towards white, or with less than 0 towards black
u32 lighter(u32 color, f64 by) {
    const auto change = [&](u32 c) {
        const f64 was = static_cast<f64>(c);
        return static_cast<u32>(floor((by < 0.0 ? was * (1.0 + by) : was + (255.0 - was) * by) + 0.5));
    };
    return change(color >> 16) << 16 | change(color >> 8 & 255) << 8 | change(color & 255);
}

struct Maker {
    const Catalog& catalog;
    const Sheet& sheet;
    const RandomOptions& options;
    f64 strength;
    Array<Value> values;
    Array<u8> state; // of each feature: 0 to be made, 1 being made, 2 there
    Array<bool> made;
    Array<JsonMember> schemes;

    Maker(const Catalog& known, const Sheet& of, const Config& config, const RandomOptions& asked)
        : catalog(known), sheet(of), options(asked), strength(clamp(asked.strength, 0.0, 1.0)), values(resolve(known, of, config)) {
        const auto covered = [](Span<const Name> scopes, const Feature& feature) {
            for (const Name one : scopes) {
                if (covers(one, feature)) return true;
            }
            return false;
        };
        for (const Feature& f : sheet.features) state.push(!f.available || (!options.scope.empty() && !covered(options.scope, f)) || covered(options.locks, f) ? 2 : 0), made.push(false);
        choose();
    }

    // One scheme of each group: colors that go together
    void choose() {
        Array<Name> groups;
        for (const Scheme& scheme : catalog.schemes()) {
            bool known = false;
            for (const Name one : groups) known = known || one == scheme.group;
            if (!known) groups.push(scheme.group);
        }
        for (const Name group : groups) {
            Array<const Scheme*> all;
            Array<f64> weights;
            for (const Scheme& one : catalog.schemes()) {
                if (one.group == group && suits(one.only, one.sex, sheet)) all.push(&one), weights.push(one.weight);
            }
            Chance chance(options.seed, String::format("scheme %s", group.cStr()));
            const u32 chosen = weighted(weights.span(), chance);
            if (chosen == kNoFeature) continue;
            for (const JsonMember& member : all[chosen]->set->members()) schemes.push(member);
        }
    }

    // kNoFeature: none of them has any weight
    static u32 weighted(Span<const f64> weights, Chance& chance) {
        f64 sum = 0.0;
        for (const f64 one : weights) sum += max(one, 0.0);
        f64 at = chance.next() * sum;
        for (u32 i = 0; i < weights.size(); ++i) {
            if (weights[i] <= 0.0) continue;
            at -= weights[i];
            if (at < 0.0) return i;
        }
        for (u32 i = static_cast<u32>(weights.size()); i-- > 0;) { // the last bit of a number
            if (weights[i] > 0.0) return i;
        }
        return kNoFeature;
    }

    void make(Name id) { make(catalog.find(id)); }
    void make(const Condition& condition) {
        if (condition.test != Condition::Test::Any) return make(condition.id);
        for (const Condition& one : condition.any) make(one);
    }
    void make(u32 place) {
        if (place == kNoFeature || state[place] != 0) return;
        state[place] = 1;
        const Feature& feature = sheet.features[place];
        const JsonValue& asked = options.constraints ? (*options.constraints)[feature.id.view()] : JsonValue::null();
        Rules rules;
        rules.add(*feature.random, sheet);
        for (const JsonValue* const one : catalog.chances()) rules.add((*one)[feature.id.view()], sheet);
        rules.add(asked, sheet);
        if (rules.in) {
            made[place] = true;
            // What it goes by comes first
            for (const Condition& one : feature.when) make(one);
            for (const JsonMember& one : rules.get("with").members()) make(Name(one.key));
            make(Name(rules.get("near")["id"].asString())), make(Name(rules.get("match")["id"].asString()));
            if (!holds(feature.when.span(), catalog, sheet, values.span())) values[place] = usual(feature);
            else {
                Chance chance(options.seed, feature.id.view());
                for (const JsonMember& one : schemes) {
                    if (asked.isNull() && one.key == feature.id.view()) rules.is = &one.value, rules.scheme = true;
                }
                Value value = usual(feature);
                if (feature.kind == Kind::Layers) value.layers = layers(feature, rules, chance);
                else single(feature, rules, chance, {}, value);
                values[place] = move(value);
            }
        }
        state[place] = 2;
    }

    // False: as usual. `taken`: options that are not chosen again
    bool single(const Feature& feature, const Rules& rules, Chance& chance, Span<const Name> taken, Value& value) {
        if (rules.is && !rules.is->isNull()) {
            if (feature.kind == Kind::Layers || feature.kind == Kind::Picture || !readValue(*rules.is, feature, value)) return value = usual(feature), false;
            if (rules.scheme && feature.kind == Kind::Color) value.number = lighter(static_cast<u32>(value.number), chance.bell() * rules.get("vary").asNumber());
            return true;
        }
        // How often it is anything but usual
        const JsonValue& often = rules.get("chance");
        const bool rare = often.isNumber() && often.asNumber() < 1.0;
        const f64 hit = chance.next();
        if (rare && hit >= often.asNumber() * (0.5 + strength)) return false;
        switch (feature.kind) {
            case Kind::Slider: value.number = slider(feature, rules, chance, often.isNumber()); return true;
            case Kind::Toggle: value.number = (often.isNumber() ? feature.number == 0.0 : hit < 0.5) ? 1.0 : 0.0; return true;
            case Kind::Color: return color(feature, rules, chance, value.number);
            case Kind::Choice: return choice(feature, rules, chance, often.isNumber(), taken, value.text);
            case Kind::Layers:
            case Kind::Picture: break;
        }
        return false;
    }

    f64 slider(const Feature& feature, const Rules& rules, Chance& chance, bool rare) {
        const f64 plain = feature.number;
        const bool share = rules.get("share").asBool();
        const auto limit = [&](const char* key, f64 otherwise) {
            const JsonValue& value = rules.get(key);
            if (!value.isNumber()) return otherwise;
            return min(max(share ? feature.min + value.asNumber() * (feature.max - feature.min) : value.asNumber(), feature.min), feature.max);
        };
        const f64 low = limit("min", feature.min), high = max(limit("max", feature.max), low), bell = chance.bell();
        const JsonValue& spread = rules.get("spread");
        f64 value;
        if (!spread.isNumber() && !rare && (rules.has("min") || rules.has("max"))) value = low + (high - low) * (bell * 0.5 + 0.5);
        else {
            const f64 wide = (spread.isNumber() ? spread.asNumber() : rare ? 1.0 : 0.35) * (0.4 + 1.2 * strength);
            f64 off = (rare ? (bell < 0.0 ? bell * 0.9 - 0.1 : bell * 0.9 + 0.1) : bell) * wide;
            // Goes with others: the heavy are fat or strong
            const Span<const JsonMember> others = rules.get("with").members();
            if (!others.empty()) {
                f64 own = 1.0, sum = 0.0;
                for (const JsonMember& one : others) {
                    const u32 place = catalog.find(Name(one.key));
                    if (place == kNoFeature || sheet.features[place].kind != Kind::Slider || !one.value.isNumber()) continue;
                    own -= abs(one.value.asNumber());
                    sum += one.value.asNumber() * shareOf(sheet.features[place], values[place].number);
                }
                off = off * max(own, 0.0) + sum;
            }
            if (plain <= feature.min) off = abs(off);
            else if (plain >= feature.max) off = -abs(off);
            off = min(max(off, -1.0), 1.0);
            value = plain + off * (off < 0.0 ? plain - feature.min : feature.max - plain);
        }
        value = min(max(value, low), high);
        return fitted(feature, feature.step > 0.0 ? value : floor(value * 100.0 + 0.5) / 100.0);
    }

    bool choice(const Feature& feature, const Rules& rules, Chance& chance, bool rare, Span<const Name> taken, String& text) {
        Array<f64> weights;
        for (const Option& option : feature.options) {
            bool out = !rules.allowed(option.id.view()) || (rare && option.id == feature.choice);
            for (const Name one : taken) out = out || one == option.id;
            f64 weight = out ? 0.0 : rules.get("weights", option.id.view()).asNumber(1.0);
            if (option.id == feature.choice) weight *= 1.0 + 2.0 * (1.0 - strength);
            // What comes from one people is worn by them above all
            if (!option.theme.isEmpty()) weight *= sheet.species->is(option.theme) ? 4.0 : 0.2 * (0.5 + strength);
            weights.push(weight);
        }
        const u32 chosen = weighted(weights.span(), chance);
        if (chosen == kNoFeature) return false;
        text = feature.options[chosen].id.view();
        return true;
    }

    bool colorOf(const JsonValue& other, u32& color) const {
        const u32 place = catalog.find(Name(other["id"].asString()));
        if (place == kNoFeature || sheet.features[place].kind != Kind::Color) return false;
        color = static_cast<u32>(values[place].number);
        return true;
    }
    bool color(const Feature& feature, const Rules& rules, Chance& chance, f64& number) {
        const JsonValue &near = rules.get("near"), &match = rules.get("match");
        // A lighter or darker shade of another one
        if (u32 base = 0; colorOf(near, base)) {
            const f64 from = near["lighter"][0u].asNumber(), to = near["lighter"][1u].asNumber();
            number = lighter(base, from + (to - from) * chance.next());
            return true;
        }
        const u32 first = min(static_cast<u32>(rules.get("first").asNumber(feature.swatches.size())), feature.swatches.size());
        Array<u32> from;
        for (u32 i = 0; i < first; ++i) {
            if (rules.allowed(writeColor(feature.swatches[i]).view())) from.push(feature.swatches[i]);
        }
        // Those that are lighter or darker than another one by so much, or the one that comes nearest to it
        if (u32 beside = 0; colorOf(match, beside) && !from.empty()) {
            const f64 low = match["lighter"][0u].asNumber(), high = match["lighter"][1u].asNumber();
            const auto miss = [&](u32 one) {
                const f64 off = brightness(one) - brightness(beside);
                return off < low ? low - off : off > high ? off - high : 0.0;
            };
            f64 least = miss(from[0]);
            for (const u32 one : from) least = min(least, miss(one));
            from.removeIf([&](u32 one) { return miss(one) != least; });
        }
        Array<f64> weights;
        for (const u32 one : from) weights.push(rules.get("weights", writeColor(one).view()).asNumber(1.0));
        const u32 chosen = weighted(weights.span(), chance);
        if (chosen == kNoFeature) return false;
        const f64 vary = rules.get("vary").asNumber(), shade = chance.bell() * vary;
        number = vary > 0.0 ? lighter(from[chosen], shade) : from[chosen];
        return true;
    }

    Array<Layer> layers(const Feature& feature, const Rules& rules, Chance& chance) {
        if (rules.is && !rules.is->isNull()) {
            Value value;
            return readValue(*rules.is, feature, value) ? move(value.layers) : Array<Layer>();
        }
        Array<Layer> all;
        const f64 often = rules.get("chance").asNumber(0.5);
        if (often < 1.0 && chance.next() >= often * (0.5 + strength)) return all;
        const u32 count = min(1u + chance.below(static_cast<u32>(max(rules.get("count").asNumber(1.0), 1.0))), feature.most);
        const JsonValue& distinct = rules.get("distinct");
        struct Taken {
            Name field, option;
        };
        Array<Taken> taken;
        for (u32 i = 0; i < count; ++i) {
            Layer layer;
            Array<const JsonValue*> said; // by the options that were chosen, about the other fields
            for (const Feature& field : feature.fields) {
                if (!field.available || field.kind == Kind::Picture || !holds(field.when.span(), feature, layer)) continue;
                Rules own;
                own.add(*field.random, sheet), own.add(rules.get("fields", field.id.view()), sheet);
                for (const JsonValue* const one : said) own.add((*one)[field.id.view()], sheet);
                // Without a word about it a field is as usual; the choices and colors of a layer are what it is made of
                if (!own.in || (own.empty() && field.kind != Kind::Choice && field.kind != Kind::Color)) continue;
                Array<Name> used;
                for (const Taken& one : taken) {
                    if (one.field == field.id) used.push(one.option);
                }
                Value value = usual(field);
                Chance mine(options.seed, String::format("%s %u %s", feature.id.cStr(), i, field.id.cStr()));
                single(field, own, mine, used.span(), value);
                if (field.kind == Kind::Choice && names(distinct, field.id.view())) taken.push(Taken{field.id, Name(value.text)});
                if (const Option* const option = field.kind == Kind::Choice ? field.option(Name(value.text)) : nullptr; option && option->data->find("random")) said.push(option->data->find("random"));
                if (!same(value, usual(field))) layer.push(Setting{field.id, value.number, move(value.text)});
            }
            all.push(move(layer));
        }
        return all;
    }

    Config run(const Config& config) {
        for (u32 i = 0; i < state.size(); ++i) make(i);
        Config next;
        next.species = config.species, next.sex = config.sex, next.seed = options.scope.empty() ? options.seed : config.seed;
        for (u32 i = 0; i < state.size(); ++i) {
            const Feature& f = sheet.features[i];
            if (made[i]) next.put(f, move(values[i]));
            else if (const Value* const kept = config.find(f.id)) next.change(f.id) = *kept;
        }
        return next;
    }
};

} // namespace

Array<Fired> randomize(Config& config, const Catalog& catalog, const RandomOptions& options) {
    const Sheet* const sheet = catalog.sheet(config.species, config.sex);
    if (!sheet) return {};
    config = Maker(catalog, *sheet, config, options).run(config);
    return settle(config, catalog, {}, options.locks);
}

bool randomPerson(Config& config, const Catalog& catalog, Name species, Name sex, const RandomOptions& options) {
    const Sheet* const sheet = catalog.sheet(species, sex);
    if (!sheet) return false;
    config = {}, config.species = sheet->species->id, config.sex = sheet->sex;
    randomize(config, catalog, options);
    return true;
}

} // namespace nt::custom
