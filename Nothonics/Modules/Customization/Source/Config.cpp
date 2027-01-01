#include <Nothonics/Customization/Config.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::custom {

f64 fitted(const Feature& feature, f64 number) {
    if (!(number >= feature.min)) return feature.min; // what is no number, too
    if (number > feature.max) return feature.max;
    if (feature.step <= 0.0) return number;
    const f64 steps = (number - feature.min) / feature.step;
    const f64 stepped = feature.min + floor(steps + 0.5) * feature.step;
    return stepped > feature.max ? feature.max : stepped;
}
f64 shareOf(const Feature& feature, f64 number) {
    const f64 off = number - feature.number, room = off < 0.0 ? feature.number - feature.min : feature.max - feature.number;
    return room > 0.0 ? off / room : 0.0;
}
f64 fromShare(const Feature& feature, f64 share) {
    const f64 number = feature.number + share * (share < 0.0 ? feature.number - feature.min : feature.max - feature.number);
    // Without steps to a thousandth, so that nothing is left of the way there and back
    return fitted(feature, feature.step > 0.0 ? number : floor(number * 1000.0 + 0.5) / 1000.0);
}
Value usual(const Feature& feature) {
    Value value;
    value.number = feature.number;
    if (feature.kind == Kind::Choice) value.text = String(feature.choice.view());
    return value;
}

bool same(const Value& a, const Value& b) {
    if (a.number != b.number || !(a.text == b.text) || a.layers.size() != b.layers.size()) return false;
    for (u32 i = 0; i < a.layers.size(); ++i) {
        if (a.layers[i].size() != b.layers[i].size()) return false;
        for (const Setting& one : a.layers[i]) {
            bool found = false;
            for (const Setting& other : b.layers[i]) found = found || (other.id == one.id && other.number == one.number && other.text == one.text);
            if (!found) return false;
        }
    }
    return true;
}
bool same(const Config& a, const Config& b) {
    if (!(a.species == b.species) || !(a.sex == b.sex) || a.seed != b.seed || a.set.size() != b.set.size()) return false;
    for (const Change& one : a.set) {
        const Value* const other = b.find(one.id);
        if (!other || !same(one.value, *other)) return false;
    }
    return true;
}

namespace {

bool readSingle(const JsonValue& json, const Feature& feature, f64& number, String& text) {
    switch (feature.kind) {
        case Kind::Slider:
            if (!json.isNumber()) return false;
            number = fitted(feature, json.asNumber());
            return true;
        case Kind::Toggle:
            if (!json.isBool()) return false;
            number = json.asBool() ? 1.0 : 0.0;
            return true;
        case Kind::Color: {
            u32 color = 0;
            if (!readColor(json.asString(), color)) return false;
            number = color;
            return true;
        }
        case Kind::Choice:
            if (!json.isString() || !feature.option(Name(json.asString()))) return false;
            text = String(json.asString());
            return true;
        case Kind::Picture:
            if (!json.isString()) return false;
            text = String(json.asString());
            return true;
        case Kind::Layers: break;
    }
    return false;
}

void writeSingle(JsonWriter& writer, const Feature& feature, f64 number, const String& text) {
    switch (feature.kind) {
        case Kind::Slider: writer.number(number); break;
        case Kind::Toggle: writer.boolean(number != 0.0); break;
        case Kind::Color: writer.string(writeColor(static_cast<u32>(number)).view()); break;
        case Kind::Choice:
        case Kind::Picture: writer.string(text.view()); break;
        case Kind::Layers: writer.null(); break;
    }
}

} // namespace

Layer readLayer(const JsonValue& json, const Feature& feature) {
    Layer layer;
    for (const JsonMember& part : json.members()) {
        const Feature* const field = feature.field(Name(part.key));
        Setting setting;
        setting.id = Name(part.key);
        if (field && field->available && readSingle(part.value, *field, setting.number, setting.text)) layer.push(move(setting));
    }
    return layer;
}
bool readValue(const JsonValue& json, const Feature& feature, Value& value) {
    value = {};
    if (feature.kind != Kind::Layers) return readSingle(json, feature, value.number, value.text);
    if (!json.isArray()) return false;
    for (const JsonValue& written : json.items()) {
        if (value.layers.size() >= feature.most || !written.isObject()) break;
        value.layers.push(readLayer(written, feature));
    }
    return true;
}
void writeValue(JsonWriter& writer, const Feature& feature, const Value& value) {
    if (feature.kind != Kind::Layers) return writeSingle(writer, feature, value.number, value.text);
    writer.beginArray();
    for (const Layer& layer : value.layers) {
        writer.beginObject();
        for (const Feature& field : feature.fields) {
            for (const Setting& setting : layer) {
                if (setting.id == field.id) writeSingle(writer.key(setting.id.view()), field, setting.number, setting.text);
            }
        }
        writer.endObject();
    }
    writer.endArray();
}

bool Config::parse(StringView text, const Catalog& catalog) {
    JsonDocument document;
    return document.parse(text) && read(document.root(), catalog);
}

bool Config::read(const JsonValue& json, const Catalog& catalog) {
    *this = {};
    const Sheet* const sheet = catalog.sheet(Name(json["species"].asString()), Name(json["sex"].asString()));
    if (!sheet) return false;
    species = sheet->species->id, sex = sheet->sex, seed = static_cast<u32>(json["seed"].asInt());
    for (const JsonMember& member : json["set"].members()) {
        const u32 place = catalog.find(Name(member.key));
        if (place == kNoFeature) continue;
        const Feature& feature = sheet->features[place];
        if (!feature.available) continue;
        Value value;
        if (readValue(member.value, feature, value)) change(Name(member.key)) = move(value);
    }
    return true;
}

void Config::write(JsonWriter& writer, const Catalog& catalog) const {
    writer.beginObject();
    writer.key("v").integer(kVersion).key("species").string(species.view()).key("sex").string(sex.view()).key("seed").integer(seed).key("set").beginObject();
    if (const Sheet* const sheet = catalog.sheet(species, sex)) {
        Array<u32> places;
        for (const Change& one : set) {
            const u32 place = catalog.find(one.id);
            if (place == kNoFeature) continue;
            u32 at = places.size();
            places.push(place);
            for (; at > 0 && places[at - 1] > place; --at) places[at] = places[at - 1];
            places[at] = place;
        }
        for (const u32 place : places) {
            const Feature& feature = sheet->features[place];
            writeValue(writer.key(feature.id.view()), feature, *find(feature.id));
        }
    }
    writer.endObject().endObject();
}

String Config::toJson(const Catalog& catalog) const {
    String text;
    JsonWriter writer(text);
    write(writer, catalog);
    return text;
}

const Value* Config::find(Name id) const {
    for (const Change& one : set) {
        if (one.id == id) return &one.value;
    }
    return nullptr;
}
Value& Config::change(Name id) {
    for (Change& one : set) {
        if (one.id == id) return one.value;
    }
    Change& made = set.emplace();
    made.id = id;
    return made.value;
}
void Config::reset(Name id) {
    for (u32 i = 0; i < set.size(); ++i) {
        if (set[i].id == id) return void(set.removeAt(i));
    }
}

void Config::put(const Feature& feature, Value value) {
    if (same(value, usual(feature))) reset(feature.id);
    else change(feature.id) = move(value);
}

} // namespace nt::custom
