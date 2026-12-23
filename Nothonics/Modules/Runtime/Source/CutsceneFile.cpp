#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/ComponentText.h>
#include <Nothonics/Runtime/CutsceneFile.h>
#include <Nothonics/Runtime/Model.h>

namespace nt::runtime {

using File = CutsceneFile;

// --- Keys ----------------------------------------------------------------------------------------------------------

Vec4 File::Keys::at(f32 time) const {
    if (keys.empty()) return {};
    u32 i = 0;
    while (i < keys.size() && keys[i].time <= time) ++i;
    if (i == 0) return keys[0].value;
    if (i == keys.size()) return keys.back().value;
    const Key &a = keys[i - 1], &b = keys[i];
    return lerp(a.value, b.value, ease(b.ease, (time - a.time) / (b.time - a.time)));
}

u32 File::Keys::set(f32 time, Vec4 value, Ease how) {
    u32 i = 0;
    while (i < keys.size() && keys[i].time < time - 1e-3f) ++i;
    if (i < keys.size() && keys[i].time < time + 1e-3f) return keys[i].value = value, i;
    keys.push({time, value, how});
    for (u32 k = keys.size() - 1; k > i; --k) swap(keys[k], keys[k - 1]);
    return i;
}

u32 File::find(StringView name) const {
    for (u32 i = 0; i < actors.size(); ++i) {
        if (actors[i].name == name) return i;
    }
    return kNobody;
}

Quat rotationFromDegrees(Vec3 degrees) {
    const Vec3 r = degrees * kDegreesToRadians;
    return Quat::fromAxisAngle({0, 1, 0}, r.y) * Quat::fromAxisAngle({1, 0, 0}, r.x) * Quat::fromAxisAngle({0, 0, 1}, r.z);
}

Vec3 degreesFromRotation(Quat q) {
    const Vec3 x = q.rotate({1, 0, 0}), y = q.rotate({0, 1, 0}), z = q.rotate({0, 0, 1});
    const f32 pitch = asin(clamp(-z.y, -1.0f, 1.0f));
    if (abs(z.y) > 0.99999f) return Vec3{pitch, atan2(-x.z, x.x), 0.0f} * kRadiansToDegrees; // straight up or down
    return Vec3{pitch, atan2(z.x, z.z), atan2(x.y, y.y)} * kRadiansToDegrees;
}

// --- The text ------------------------------------------------------------------------------------------------------

namespace {

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

bool easeOf(const JsonValue& v, Ease& to) {
    i64 value = 0;
    if (!typeOf<Ease>().enumValue(v.asString(), value)) return false;
    to = static_cast<Ease>(value);
    return true;
}

// `parts`: how many numbers a value has; 0: as many as the first one
bool readKeys(const JsonValue& list, File::Keys& keys, u32& parts) {
    if (list.isNull()) return true;
    if (!list.isArray()) return false;
    for (const JsonValue& v : list.items()) {
        if (!v.isArray() || v.size() < 2 || v.size() > 3 || !v[0u].isNumber()) return false;
        const JsonValue& value = v[1u];
        const u32 size = value.isArray() ? value.size() : 1;
        if (parts == 0) parts = size;
        if (size != parts || size < 1 || size > 4) return false;
        File::Key key;
        key.time = static_cast<f32>(v[0u].asNumber());
        for (u32 i = 0; i < size; ++i) {
            const JsonValue& part = value.isArray() ? value[i] : value;
            if (!part.isNumber()) return false;
            key.value[i] = static_cast<f32>(part.asNumber());
        }
        if (v.size() == 3 && !easeOf(v[2u], key.ease)) return false;
        if (!(key.time >= 0.0f)) return false;
        const Vec4 kept = key.value;
        keys.set(key.time, kept, key.ease);
    }
    return true;
}

void writeKeys(JsonWriter& w, const char* name, const File::Keys& keys, u32 parts) {
    if (keys.empty()) return;
    w.key(name).beginArray();
    for (const File::Key& key : keys.keys) {
        w.beginArray(true).number(key.time);
        if (parts > 1) w.beginArray(true);
        for (u32 i = 0; i < parts; ++i) w.number(key.value[i]);
        if (parts > 1) w.endArray();
        if (key.ease != Ease::Linear) w.string(typeOf<Ease>().enumName(static_cast<i64>(key.ease)));
        w.endArray();
    }
    w.endArray();
}

struct Reader {
    String* error;
    bool ok = true;

    void wrong(const char* where, u32 number, const char* what) {
        if (ok) fail(error, String::format("%s %u: %s", where, number + 1, what));
        ok = false;
    }
    f32 number(const JsonValue& v, const char* name, f32 usual, const char* where, u32 index) {
        const JsonValue* member = v.find(name);
        if (!member) return usual;
        if (!member->isNumber()) wrong(where, index, String::format("\"%s\" must be a number", name).cStr());
        return static_cast<f32>(member->asNumber());
    }
    f32 time(const JsonValue& v, const char* name, const char* where, u32 index) {
        const f32 at = number(v, name, 0.0f, where, index);
        if (!(at >= 0.0f && at < 1e6f)) wrong(where, index, String::format("\"%s\" must be seconds from the start", name).cStr());
        return at;
    }
};

template <typename T, typename F>
void sortBy(Array<T>& list, F&& timeOf) {
    for (u32 i = 1; i < list.size(); ++i) {
        for (u32 k = i; k > 0 && timeOf(list[k - 1]) > timeOf(list[k]); --k) swap(list[k - 1], list[k]);
    }
}

} // namespace

bool readCutsceneFile(Span<const u8> data, File& file, String* error) {
    JsonDocument document;
    if (!parseAssetText(data, document, error)) return false;
    const JsonValue& root = document.root();
    if (!root.isObject()) return fail(error, "a cutscene is an object with \"actors\", \"shots\" and more");
    file = File{};
    Reader r{error};
    const JsonValue& actors = root["actors"];
    for (u32 i = 0; i < actors.size(); ++i) {
        const JsonValue& v = actors[i];
        File::Actor& a = file.actors.emplace();
        a.name = v["name"].asString();
        if (a.name.empty()) r.wrong("actor", i, "it needs the \"name\" of an entity");
        u32 three = 3;
        if (!readKeys(v["position"], a.position, three) || !readKeys(v["rotation"], a.rotation, three) || !readKeys(v["scale"], a.scale, three)) r.wrong("actor", i, "keys are [seconds, [x, y, z]]");
        for (const JsonValue& c : v["clips"].items()) {
            File::Clip& clip = a.clips.emplace();
            clip.start = r.time(c, "start", "a clip of actor", i);
            clip.clip = c["clip"].asString();
            if (clip.clip.empty()) r.wrong("a clip of actor", i, "it needs a \"clip\"");
            clip.desc.from = r.time(c, "from", "a clip of actor", i);
            clip.desc.length = r.time(c, "length", "a clip of actor", i);
            clip.desc.speed = r.number(c, "speed", 1.0f, "a clip of actor", i);
            clip.desc.fadeIn = r.number(c, "fadeIn", clip.desc.fadeIn, "a clip of actor", i);
            clip.desc.fadeOut = r.number(c, "fadeOut", clip.desc.fadeOut, "a clip of actor", i);
        }
        sortBy(a.clips, [](const File::Clip& c) { return c.start; });
        for (const JsonValue& p : v["properties"].items()) {
            File::Property& property = a.properties.emplace();
            property.component = p["component"].asString();
            property.member = p["member"].asString();
            property.parts = 0;
            if (property.component.empty() || property.member.empty()) r.wrong("a property of actor", i, "it needs a \"component\" and its \"member\"");
            if (!readKeys(p["keys"], property.keys, property.parts)) r.wrong("a property of actor", i, "keys are [seconds, value], with as many numbers in each");
            property.parts = max(property.parts, 1u);
        }
    }
    const auto actorOf = [&](const JsonValue& v, const char* where, u32 index, bool needed) {
        if (v.isNull() && !needed) return File::kNobody;
        const u32 actor = file.find(v.asString());
        if (actor == File::kNobody) r.wrong(where, index, String::format("there is no actor \"%s\"", String(v.asString()).cStr()).cStr());
        return actor;
    };
    for (u32 i = 0; i < root["shots"].size(); ++i) {
        const JsonValue& v = root["shots"][i];
        File::Shot& s = file.shots.emplace();
        s.start = r.time(v, "start", "shot", i);
        s.camera = actorOf(v["camera"], "shot", i, true);
        s.glide = r.time(v, "glide", "shot", i);
        s.aim = actorOf(v["aim"], "shot", i, false);
        if (const JsonValue* offset = v.find("aimOffset"); offset && !readJson(*offset, s.aimOffset)) r.wrong("shot", i, "\"aimOffset\" is [x, y, z]");
        if (const JsonValue* how = v.find("ease"); how && !easeOf(*how, s.ease)) r.wrong("shot", i, "this \"ease\" is not known");
    }
    for (u32 i = 0; i < root["sounds"].size(); ++i) {
        const JsonValue& v = root["sounds"][i];
        File::Sound& s = file.sounds.emplace();
        s.start = r.time(v, "start", "sound", i);
        s.sound = v["sound"].asString();
        if (s.sound.empty()) r.wrong("sound", i, "it needs a \"sound\"");
        s.actor = actorOf(v["actor"], "sound", i, false);
        s.volume = r.number(v, "volume", 1.0f, "sound", i);
        s.loop = v["loop"].asBool();
    }
    for (u32 i = 0; i < root["events"].size(); ++i) {
        const JsonValue& v = root["events"][i];
        File::Event& e = file.events.emplace();
        e.time = r.time(v, "time", "event", i);
        e.name = v["name"].asString();
        e.value = r.number(v, "value", 0.0f, "event", i);
        e.always = v["always"].asBool();
    }
    for (u32 i = 0; i < root["subtitles"].size(); ++i) {
        const JsonValue& v = root["subtitles"][i];
        Cutscene::Subtitle& s = file.subtitles.emplace();
        s.start = r.time(v, "start", "subtitle", i);
        s.end = max(r.time(v, "end", "subtitle", i), s.start);
        s.speaker = v["speaker"].asString();
        s.text = v["text"].asString();
    }
    sortBy(file.shots, [](const File::Shot& s) { return s.start; });
    sortBy(file.sounds, [](const File::Sound& s) { return s.start; });
    sortBy(file.events, [](const File::Event& e) { return e.time; });
    sortBy(file.subtitles, [](const Cutscene::Subtitle& s) { return s.start; });
    file.returnGlide = r.time(root, "returnGlide", "part", 0);
    file.minDuration = r.time(root, "minDuration", "part", 0);
    file.editScene = root["editScene"].asString();
    return r.ok;
}

void writeCutsceneFile(const File& file, String& text) {
    JsonWriter w(text, true);
    const auto number = [&](const char* name, f32 value, f32 usual) {
        if (value != usual) w.key(name).number(value);
    };
    const auto string = [&](const char* name, StringView value) {
        if (!value.empty()) w.key(name).string(value);
    };
    const auto actor = [&](const char* name, u32 which) {
        if (which < file.actors.size()) w.key(name).string(file.actors[which].name);
    };
    w.beginObject();
    string("editScene", file.editScene);
    w.key("actors").beginArray();
    for (const File::Actor& a : file.actors) {
        w.beginObject().key("name").string(a.name);
        writeKeys(w, "position", a.position, 3);
        writeKeys(w, "rotation", a.rotation, 3);
        writeKeys(w, "scale", a.scale, 3);
        if (!a.clips.empty()) {
            const Cutscene::ClipDesc usual;
            w.key("clips").beginArray();
            for (const File::Clip& c : a.clips) {
                w.beginObject().key("start").number(c.start).key("clip").string(c.clip);
                number("length", c.desc.length, usual.length);
                number("from", c.desc.from, usual.from);
                number("speed", c.desc.speed, usual.speed);
                number("fadeIn", c.desc.fadeIn, usual.fadeIn);
                number("fadeOut", c.desc.fadeOut, usual.fadeOut);
                w.endObject();
            }
            w.endArray();
        }
        if (!a.properties.empty()) {
            w.key("properties").beginArray();
            for (const File::Property& p : a.properties) {
                w.beginObject().key("component").string(p.component).key("member").string(p.member);
                writeKeys(w, "keys", p.keys, p.parts);
                w.endObject();
            }
            w.endArray();
        }
        w.endObject();
    }
    w.endArray();
    if (!file.shots.empty()) {
        w.key("shots").beginArray();
        for (const File::Shot& s : file.shots) {
            w.beginObject().key("start").number(s.start);
            actor("camera", s.camera);
            number("glide", s.glide, 0.0f);
            actor("aim", s.aim);
            if (s.aimOffset != Vec3{}) w.key("aimOffset").beginArray(true).number(s.aimOffset.x).number(s.aimOffset.y).number(s.aimOffset.z).endArray();
            if (s.ease != Ease::CubicInOut) w.key("ease").string(typeOf<Ease>().enumName(static_cast<i64>(s.ease)));
            w.endObject();
        }
        w.endArray();
    }
    if (!file.sounds.empty()) {
        w.key("sounds").beginArray();
        for (const File::Sound& s : file.sounds) {
            w.beginObject().key("start").number(s.start).key("sound").string(s.sound);
            actor("actor", s.actor);
            number("volume", s.volume, 1.0f);
            if (s.loop) w.key("loop").boolean(true);
            w.endObject();
        }
        w.endArray();
    }
    if (!file.events.empty()) {
        w.key("events").beginArray();
        for (const File::Event& e : file.events) {
            w.beginObject().key("time").number(e.time).key("name").string(e.name);
            number("value", e.value, 0.0f);
            if (e.always) w.key("always").boolean(true);
            w.endObject();
        }
        w.endArray();
    }
    if (!file.subtitles.empty()) {
        w.key("subtitles").beginArray();
        for (const Cutscene::Subtitle& s : file.subtitles) {
            w.beginObject().key("start").number(s.start).key("end").number(s.end);
            string("speaker", s.speaker);
            string("text", s.text);
            w.endObject();
        }
        w.endArray();
    }
    number("returnGlide", file.returnGlide, 0.0f);
    number("minDuration", file.minDuration, 0.0f);
    w.endObject();
    text += "\n";
}

// --- What plays ----------------------------------------------------------------------------------------------------

namespace {

// Tracks go straight from key to key: a soft way there gets keys of its own.
template <typename T, typename F>
void bake(const File::Keys& keys, animation::Track<T>& track, F&& convert, bool fine = false) {
    for (u32 i = 0; i < keys.keys.size(); ++i) {
        const File::Key& key = keys.keys[i];
        if (i > 0 && (fine || key.ease != Ease::Linear)) {
            const f32 from = keys.keys[i - 1].time, length = key.time - from;
            const u32 steps = clamp(static_cast<u32>(length * 30.0f), 8u, 64u);
            for (u32 k = 1; k < steps; ++k) {
                const f32 at = from + length * static_cast<f32>(k) / static_cast<f32>(steps);
                track.key(at, convert(keys.at(at)));
            }
        }
        track.key(key.time, convert(key.value));
    }
}

// Finds a member by its path and writes numbers to it.
class MemberWriter final : public FieldVisitor {
public:
    MemberWriter(StringView path, const Vec4& value) : m_rest(path), m_value(value) {}
    bool found = false;

    bool enter(const char* group) override {
        const StringView name(group);
        if (found || !m_rest.startsWith(name) || m_rest.size() <= name.size() || m_rest[name.size()] != '.') return false;
        m_before.push(m_rest);
        m_rest = m_rest.removePrefix(name.size() + 1);
        return true;
    }
    void leave() override {
        m_rest = m_before.back();
        m_before.pop();
    }
    void field(const FieldRef& f) override {
        if (found || m_rest != f.name) return;
        switch (f.kind) {
        case FieldRef::Kind::Bool: *static_cast<bool*>(f.value) = m_value.x >= 0.5f; break;
        case FieldRef::Kind::Int: *static_cast<i32*>(f.value) = static_cast<i32>(m_value.x); break;
        case FieldRef::Kind::UInt: *static_cast<u32*>(f.value) = static_cast<u32>(max(m_value.x, 0.0f)); break;
        case FieldRef::Kind::Number: *static_cast<f32*>(f.value) = m_value.x; break;
        case FieldRef::Kind::Numbers:
            for (u32 i = 0; i < f.count && i < 4; ++i) static_cast<f32*>(f.value)[i] = m_value[i];
            break;
        case FieldRef::Kind::Color: {
            LinearColor& color = *static_cast<LinearColor*>(f.value);
            color = {m_value.x, m_value.y, m_value.z, color.a};
            break;
        }
        case FieldRef::Kind::Rotation: *static_cast<Quat*>(f.value) = rotationFromDegrees(m_value.xyz()); break;
        case FieldRef::Kind::Text:
        case FieldRef::Kind::Name:
        case FieldRef::Kind::Entity:
        case FieldRef::Kind::Choice:
        case FieldRef::Kind::Asset:
        case FieldRef::Kind::Data:
        case FieldRef::Kind::Reflected:
        case FieldRef::Kind::List: return;
        }
        found = true;
    }

private:
    StringView m_rest;
    Vec4 m_value;
    Array<StringView> m_before;
};

} // namespace

void Cutscene::MemberProperty::apply(ecs::World& world, Entity entity, f32 time) const {
    const ComponentTypes::Type* const type = types->find(component);
    if (!type || times.empty() || !world.hasComponent(entity, type->id)) return;
    u32 i = 0;
    while (i < times.size() && times[i] <= time) ++i;
    const Vec4 value = i == 0 ? values[0] : i == times.size() ? values.back() : lerp(values[i - 1], values[i], (time - times[i - 1]) / (times[i] - times[i - 1]));
    MemberWriter writer(member, value);
    ComponentText::visit(*type, world.getComponentMut(entity, type->id), writer, true, nullptr, [](const String&) {});
}

void Cutscene::member(u32 actor, StringView component, StringView name, const ComponentTypes& types, Array<f32> times, Array<Vec4> values) {
    MemberProperty* const p = newObject<MemberProperty>(heapAllocator());
    p->actor = actor;
    p->types = &types;
    p->component = component;
    p->member = name;
    p->times = nt::move(times);
    p->values = nt::move(values);
    m_properties.push(p);
}

void completeCutscene(CutsceneData& data, const ComponentTypes& types) {
    data.scene = makeUnique<Cutscene>();
    Cutscene& scene = *data.scene;
    const File& file = data.file;
    u32 clip = 0;
    for (u32 i = 0; i < file.actors.size(); ++i) {
        const File::Actor& a = file.actors[i];
        scene.addActor(a.name);
        if (!a.position.empty() || !a.rotation.empty() || !a.scale.empty()) {
            Cutscene::Movement& movement = scene.move(i);
            bake(a.position, movement.position, [](Vec4 v) { return v.xyz(); });
            bake(a.scale, movement.scale, [](Vec4 v) { return v.xyz(); });
            // Between angles, not between rotations: from 0 to 270 degrees it goes all that way.
            bool turns = false;
            for (u32 k = 1; k < a.rotation.keys.size(); ++k) turns = turns || length(a.rotation.keys[k].value - a.rotation.keys[k - 1].value) > 90.0f;
            bake(a.rotation, movement.rotation, [](Vec4 v) { return rotationFromDegrees(v.xyz()); }, turns);
        }
        for (const File::Clip& c : a.clips) {
            if (const animation::CompressedClip* const played = clip < data.clips.size() ? data.clips[clip].get() : nullptr) scene.animate(i, c.start, *played, c.desc);
            ++clip;
        }
        for (const File::Property& p : a.properties) {
            if (p.keys.empty()) continue;
            Array<f32> times;
            Array<Vec4> values;
            animation::Track<Vec4> track;
            bake(p.keys, track, [](Vec4 v) { return v; });
            scene.member(i, p.component, p.member, types, move(track.times), move(track.values));
        }
    }
    for (const File::Shot& s : file.shots) {
        Cutscene::Shot& shot = scene.shot(s.start, s.camera, s.glide);
        shot.aim = s.aim;
        shot.aimOffset = s.aimOffset;
        shot.ease = s.ease;
    }
    for (u32 i = 0; i < file.sounds.size(); ++i) {
        const File::Sound& s = file.sounds[i];
        const audio::Sound* const sound = i < data.sounds.size() ? data.sounds[i].get() : nullptr;
        if (sound) scene.sound(s.start, *sound, s.actor, s.volume, s.loop);
    }
    for (const File::Event& e : file.events) scene.event(e.time, e.name, e.value, e.always);
    for (const Cutscene::Subtitle& s : file.subtitles) scene.subtitle(s.start, s.end, s.speaker, s.text);
    scene.returnGlide = file.returnGlide;
    scene.minDuration = file.minDuration;
}

Entity findActor(const ecs::World& world, Entity stage, StringView name) {
    const auto below = [&](Entity root) {
        Entity at = root;
        StringView rest = name;
        while (!at.isNull() && !rest.empty()) {
            u32 end = 0;
            while (end < rest.size() && rest[end] != '/') ++end;
            const StringView part = rest.substr(0, end);
            rest = rest.removePrefix(min(end + 1, static_cast<u32>(rest.size())));
            at = findByName(world, at, part);
        }
        return at;
    };
    for (Entity root = stage; !root.isNull(); root = ecs::parentOf(world, root)) {
        if (const Entity found = below(root); !found.isNull()) return found;
    }
    // Beside it, where there is nothing above
    Entity found = Entity::null();
    const_cast<ecs::World&>(world).query(ecs::QueryDesc().read<EntityName>()).each<const EntityName>([&](Entity entity, const EntityName&) {
        if (found.isNull() && ecs::parentOf(world, entity).isNull()) found = below(entity);
    });
    return found;
}

static bool loadCutscene(CutsceneData& cutscene, asset::LoadContext& context) {
    String error;
    if (!readCutsceneFile(context.data(), cutscene.file, &error)) return context.fail("%s", error.cStr());
    for (const File::Actor& a : cutscene.file.actors) {
        for (const File::Clip& c : a.clips) cutscene.clips.push(context.require<animation::CompressedClip>(context.besides(c.clip.view()).view()));
    }
    for (const File::Sound& s : cutscene.file.sounds) cutscene.sounds.push(context.require<audio::Sound>(context.besides(s.sound.view()).view()));
    return true;
}

void registerLoaders(asset::AssetManager& assets, const ComponentTypes& types) {
    asset::AssetLoader<CutsceneData> loader;
    loader.load = &loadCutscene;
    loader.finish = [](CutsceneData& cutscene, void* user) { return completeCutscene(cutscene, *static_cast<const ComponentTypes*>(user)), true; };
    loader.user = const_cast<ComponentTypes*>(&types);
    assets.registerLoader<CutsceneData>(loader);
}

} // namespace nt::runtime
