#include <Nothonics/Core/Reflection.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/EffectFile.h>

NT_REFLECT_ENUM_BEGIN(nt::render::EffectShape)
    NT_REFLECT_ENUM_VALUE(Cone)
    NT_REFLECT_ENUM_VALUE(Sphere)
    NT_REFLECT_ENUM_VALUE(Box)
    NT_REFLECT_ENUM_VALUE(Ring)
NT_REFLECT_ENUM_END()

NT_REFLECT_ENUM_BEGIN(nt::render::EffectDraw)
    NT_REFLECT_ENUM_VALUE(Billboards)
    NT_REFLECT_ENUM_VALUE(Streaks)
    NT_REFLECT_ENUM_VALUE(Meshes)
    NT_REFLECT_ENUM_VALUE(Trails)
    NT_REFLECT_ENUM_VALUE(Flames)
    NT_REFLECT_ENUM_VALUE(None)
NT_REFLECT_ENUM_END()

NT_REFLECT_ENUM_BEGIN(nt::render::EffectCollision)
    NT_REFLECT_ENUM_VALUE(None)
    NT_REFLECT_ENUM_VALUE(Ground)
    NT_REFLECT_ENUM_VALUE(World)
NT_REFLECT_ENUM_END()

NT_REFLECT_ENUM_BEGIN(nt::render::SubEmitter::When)
    NT_REFLECT_ENUM_VALUE(Birth)
    NT_REFLECT_ENUM_VALUE(Hit)
    NT_REFLECT_ENUM_VALUE(Death)
NT_REFLECT_ENUM_END()

NT_REFLECT_STRUCT_BEGIN(nt::render::EffectRange)
    NT_REFLECT_FIELD(low)
    NT_REFLECT_FIELD(high)
NT_REFLECT_STRUCT_END()

// Curves, bursts, sub-emitters and what is in other files are written by hand below.
NT_REFLECT_STRUCT_BEGIN(nt::render::EffectEmitter)
    NT_REFLECT_FIELD(delay)
    NT_REFLECT_FIELD(duration)
    NT_REFLECT_FIELD(rate)
    NT_REFLECT_FIELD(capacity)
    NT_REFLECT_FIELD(offset)
    NT_REFLECT_FIELD(shape)
    NT_REFLECT_FIELD(extent)
    NT_REFLECT_FIELD(spread)
    NT_REFLECT_FIELD(lifetime)
    NT_REFLECT_FIELD(speed)
    NT_REFLECT_FIELD(scale)
    NT_REFLECT_FIELD(rotation)
    NT_REFLECT_FIELD(spin)
    NT_REFLECT_FIELD(attached)
    NT_REFLECT_FIELD(intensity)
    NT_REFLECT_FIELD(gravity)
    NT_REFLECT_FIELD(turbulence)
    NT_REFLECT_FIELD(turbulenceScale)
    NT_REFLECT_FIELD(collision)
    NT_REFLECT_FIELD(ground)
    NT_REFLECT_FIELD(bounce)
    NT_REFLECT_FIELD(friction)
    NT_REFLECT_FIELD(dieOnHit)
    NT_REFLECT_FIELD(draw)
    NT_REFLECT_FIELD(additive)
    NT_REFLECT_FIELD(lit)
    NT_REFLECT_FIELD(softness)
    NT_REFLECT_FIELD(stretch)
    NT_REFLECT_FIELD(columns)
    NT_REFLECT_FIELD(rows)
    NT_REFLECT_FIELD(castShadows)
    NT_REFLECT_FIELD(trailTime)
    NT_REFLECT_FIELD(flameWidth)
    NT_REFLECT_FIELD(flameWildness)
NT_REFLECT_STRUCT_END()

namespace nt::render {

namespace {

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

bool readValue(const JsonValue& v, f32& to) {
    to = static_cast<f32>(v.asNumber());
    return v.isNumber();
}
bool readValue(const JsonValue& v, LinearColor& to) {
    if (!v.isArray() || v.size() < 3 || v.size() > 4) return false;
    f32* const parts[] = {&to.r, &to.g, &to.b, &to.a};
    to.a = 1.0f;
    for (u32 i = 0; i < v.size(); ++i) {
        if (!readValue(v[i], *parts[i])) return false;
    }
    return true;
}

// Keys are arrays whose second part is a value; [1, 0.5, 0] is a color.
template <typename T>
bool readCurve(const JsonValue& v, LifeCurve<T>& curve) {
    T value{};
    if (readValue(v, value)) return curve = LifeCurve<T>(value), true;
    using Key = typename LifeCurve<T>::Key;
    FixedArray<Key, LifeCurve<T>::kMostKeys> keys;
    if (!v.isArray() || v.size() == 0 || v.size() > LifeCurve<T>::kMostKeys) return false;
    for (const JsonValue& entry : v.items()) {
        Key key{0.0f, T{}};
        if (!entry.isArray() || entry.size() != 2 || !readValue(entry[0u], key.at) || !readValue(entry[1u], key.value)) return false;
        if (key.at < 0.0f || key.at > 1.0f || (!keys.empty() && key.at < keys.back().at)) return false;
        keys.push(key);
    }
    curve.setKeys({keys.data(), keys.size()});
    return true;
}

void writeValue(JsonWriter& writer, f32 value) { writer.number(value); }
void writeValue(JsonWriter& writer, const LinearColor& c) { writer.beginArray(true).number(c.r).number(c.g).number(c.b).number(c.a).endArray(); }

template <typename T>
void writeCurve(JsonWriter& writer, const char* name, const LifeCurve<T>& curve, const LifeCurve<T>& usual) {
    const auto keys = curve.keys(), before = usual.keys();
    bool same = keys.size() == before.size();
    for (u32 i = 0; same && i < keys.size(); ++i) same = keys[i].at == before[i].at && __builtin_memcmp(&keys[i].value, &before[i].value, sizeof(T)) == 0;
    if (same) return;
    writer.key(name);
    if (keys.size() == 1) return writeValue(writer, keys[0].value);
    writer.beginArray(true);
    for (const auto& key : keys) {
        writer.beginArray(true).number(key.at);
        writeValue(writer, key.value);
        writer.endArray();
    }
    writer.endArray();
}

bool readEmitter(const JsonValue& v, EffectFile::Emitter& emitter, const char*& wrong) {
    EffectEmitter& e = emitter.values;
    emitter.name = v["name"].asString();
    emitter.texture = v["texture"].asString();
    emitter.mesh = v["mesh"].asString();
    emitter.material = v["material"].asString();
    if (!readJson(v, e)) return wrong = "a value", false;
    if (const JsonValue* size = v.find("size"); size && !readCurve(*size, e.size)) return wrong = "\"size\"", false;
    if (const JsonValue* color = v.find("color"); color && !readCurve(*color, e.color)) return wrong = "\"color\"", false;
    if (const JsonValue* drag = v.find("drag"); drag && !readCurve(*drag, e.drag)) return wrong = "\"drag\"", false;
    const JsonValue& bursts = v["bursts"];
    if (bursts.size() > e.bursts.capacity()) return wrong = "\"bursts\": there can be 8", false;
    for (const JsonValue& b : bursts.items()) {
        if (!b.isArray() || b.size() != 2) return wrong = "\"bursts\": [seconds, count]", false;
        const EffectBurst burst{static_cast<f32>(b[0u].asNumber()), static_cast<u32>(clamp(b[1u].asInt(), i64{0}, i64{100000}))};
        u32 at = e.bursts.size();
        e.bursts.push(burst);
        for (; at > 0 && e.bursts[at - 1].time > burst.time; --at) swap(e.bursts[at], e.bursts[at - 1]);
    }
    // What would never end, or divide by nothing
    e.capacity = clamp(e.capacity, 1u, 65536u);
    e.columns = clamp(e.columns, 1u, 256u);
    e.rows = clamp(e.rows, 1u, 256u);
    e.rate = clamp(e.rate, 0.0f, 1e6f);
    e.trailTime = max(e.trailTime, 0.01f);
    return true;
}

} // namespace

u32 EffectFile::find(StringView name) const {
    u32 i = 0;
    while (i < emitters.size() && emitters[i].name != name) ++i;
    return i;
}

bool readEffectFile(Span<const u8> file, EffectFile& effect, String* error) {
    JsonDocument document;
    if (!parseAssetText(file, document, error)) return false;
    const JsonValue &root = document.root(), &emitters = root["emitters"];
    effect = EffectFile{};
    effect.loops = root["loops"].asBool();
    if (!emitters.isArray()) return fail(error, "an effect needs \"emitters\"");
    if (emitters.size() > kMostEmitters) return fail(error, String::format("an effect can have %u emitters", kMostEmitters));
    for (const JsonValue& v : emitters.items()) {
        const char* wrong = "";
        EffectFile::Emitter& e = effect.emitters.emplace();
        if (!readEmitter(v, e, wrong)) return fail(error, String::format("%s of the emitter %u (%s) is not right", wrong, effect.emitters.size(), e.name.cStr()));
    }
    for (u32 i = 0; i < emitters.size(); ++i) {
        const JsonValue& subs = emitters[i]["sub"];
        FixedArray<SubEmitter, 4>& to = effect.emitters[i].values.sub;
        if (subs.size() > to.capacity()) return fail(error, "an emitter can start 4 others");
        for (const JsonValue& v : subs.items()) {
            SubEmitter sub;
            const JsonValue& other = v["emitter"];
            sub.emitter = other.isNumber() ? static_cast<u32>(clamp(other.asInt(), i64{0}, i64{kMostEmitters})) : effect.find(other.asString());
            if (sub.emitter >= effect.emitters.size()) return fail(error, String::format("there is no emitter '%s' to start", String(other.asString()).cStr()));
            i64 when = static_cast<i64>(SubEmitter::When::Death);
            if (const JsonValue* w = v.find("when"); w && !typeOf<SubEmitter::When>().enumValue(w->asString(), when)) return fail(error, "\"when\" is \"Birth\", \"Hit\" or \"Death\"");
            sub.when = static_cast<SubEmitter::When>(when);
            sub.count = static_cast<u32>(clamp(v["count"].asInt(1), i64{0}, i64{10000}));
            sub.inherit = static_cast<f32>(v["inherit"].asNumber());
            to.push(sub);
        }
    }
    return true;
}

void writeEffectFile(const EffectFile& effect, String& text) {
    const EffectEmitter usual{};
    JsonWriter writer(text, true);
    writer.beginObject();
    if (effect.loops) writer.key("loops").boolean(true);
    writer.key("emitters").beginArray();
    for (const EffectFile::Emitter& emitter : effect.emitters) {
        const EffectEmitter& e = emitter.values;
        writer.beginObject();
        const auto path = [&](const char* key, const String& value) {
            if (!value.empty()) writer.key(key).string(value);
        };
        path("name", emitter.name);
        writeJsonMembers(writer, e, usual);
        if (!e.bursts.empty()) {
            writer.key("bursts").beginArray(true);
            for (const EffectBurst& burst : e.bursts) writer.beginArray(true).number(burst.time).integer(burst.count).endArray();
            writer.endArray();
        }
        writeCurve(writer, "size", e.size, usual.size);
        writeCurve(writer, "color", e.color, usual.color);
        writeCurve(writer, "drag", e.drag, usual.drag);
        path("texture", emitter.texture);
        path("mesh", emitter.mesh);
        path("material", emitter.material);
        if (!e.sub.empty()) {
            writer.key("sub").beginArray();
            for (const SubEmitter& sub : e.sub) {
                writer.beginObject().key("when").string(typeOf<SubEmitter::When>().enumName(static_cast<i64>(sub.when)));
                writer.key("emitter");
                // By its name, if that says which one it is
                if (sub.emitter < effect.emitters.size() && !effect.emitters[sub.emitter].name.empty() && effect.find(effect.emitters[sub.emitter].name) == sub.emitter) writer.string(effect.emitters[sub.emitter].name);
                else writer.integer(sub.emitter);
                writer.key("count").integer(sub.count);
                if (sub.inherit != 0.0f) writer.key("inherit").number(sub.inherit);
                writer.endObject();
            }
            writer.endArray();
        }
        writer.endObject();
    }
    writer.endArray();
    writer.endObject();
    text += "\n";
}

} // namespace nt::render
