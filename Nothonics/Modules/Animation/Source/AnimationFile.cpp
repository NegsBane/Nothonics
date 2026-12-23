#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Animation/Import.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

// Reads and writes the parts of clips that others need not see.
struct ClipFile {
    static void write(const CompressedClip& clip, BinaryWriter& out) {
        const u32 numbers[] = {clip.m_joints, clip.m_morphs, clip.m_frames, clip.m_frameBits};
        for (const u32 n : numbers) out.write(n);
        out.write(clip.m_error);
        for (const CompressedClip::PackedTrack& track : clip.m_tracks) {
            out.write(static_cast<u8>(track.kind));
            if (track.kind == CompressedClip::Kind::Rest) continue;
            out.write(track.components);
            out.write(track.low);
            if (track.kind == CompressedClip::Kind::Constant) continue;
            out.write(track.bits);
            out.write(track.offset);
            out.write(track.range);
        }
        out.writeVarU64(clip.m_data.size());
        out.writeBytes(clip.m_data.data(), clip.m_data.size());
    }
    static bool read(BinaryReader& in, CompressedClip& clip) {
        u32* const numbers[] = {&clip.m_joints, &clip.m_morphs, &clip.m_frames, &clip.m_frameBits};
        for (u32* n : numbers) *n = in.read<u32>();
        clip.m_error = in.read<f32>();
        const u64 tracks = static_cast<u64>(clip.m_joints) * 3 + clip.m_morphs;
        if (in.failed() || tracks > in.remaining() || clip.m_frames == 0) return false;
        for (u64 i = 0; i < tracks && !in.failed(); ++i) {
            CompressedClip::PackedTrack track;
            const u8 kind = in.read<u8>();
            if (kind > static_cast<u8>(CompressedClip::Kind::Animated)) return false;
            track.kind = static_cast<CompressedClip::Kind>(kind);
            if (track.kind != CompressedClip::Kind::Rest) {
                track.components = in.read<u8>();
                track.low = in.read<Vec3>();
                if (track.components == 0 || track.components > 3) return false;
            }
            if (track.kind == CompressedClip::Kind::Animated) {
                track.bits = in.read<u8>();
                track.offset = in.read<u32>();
                track.range = in.read<Vec3>();
                const bool raw = track.bits == CompressedClip::kRaw;
                if (track.bits == 0 || (!raw && track.bits > 19) || static_cast<u64>(track.offset) + track.bits * track.components > clip.m_frameBits) return false;
            }
            clip.m_tracks.push(track);
        }
        const u64 size = in.readVarU64();
        // As compress() makes it: with 8 more bytes, because reading looks at whole words.
        if (in.failed() || size > in.remaining() || size != (static_cast<u64>(clip.m_frameBits) * clip.m_frames + 7) / 8 + 8) return false;
        clip.m_data.resize(static_cast<u32>(size));
        return in.readBytes(clip.m_data.data(), static_cast<usize>(size));
    }
};

namespace {

constexpr FileFormat kSkeletonFile{fileType("SKEL"), 1, 1, {}};
constexpr FileFormat kClipFile{fileType("CLIP"), 1, 1, {}};

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

// The model that a text refers to, and its skeleton
bool readSource(const JsonValue& text, FileLoader load, geometry::ModelData& model, Skeleton& skeleton, i32& skin, String* error) {
    if (assetReference(text["model"]).empty()) return fail(error, "\"model\" must be the path of a model: \"@Models/Robot.glb\"");
    if (!geometry::loadModel(text["model"].asString(), load, model, error)) return false;
    skin = static_cast<i32>(text["skin"].asInt(model.skins.empty() ? -1 : 0));
    if (skin < -1 || skin >= static_cast<i32>(model.skins.size())) return fail(error, String::format("the model has no skin %d", skin));
    return importSkeleton(model, skin, skeleton) || fail(error, "the model's skeleton is not valid");
}

bool readClip(const JsonValue& text, ClipText& clip, String* error) {
    clip.model = text["model"].asString();
    clip.animation = text["animation"].asString();
    clip.skin = static_cast<i32>(text["skin"].asInt(ClipText::kFirstSkin));
    clip.loops = text["loops"].asBool(true);
    for (const JsonValue& event : text["events"].items()) {
        const ClipEvent made{static_cast<f32>(event["time"].asNumber()), Name(event["name"].asString()), static_cast<f32>(event["value"].asNumber())};
        if (made.name.isEmpty() || made.time < 0.0f) return fail(error, "an event needs a name, and a time from 0 to the end");
        u32 at = clip.events.size();
        clip.events.push(made);
        for (; at > 0 && clip.events[at - 1].time > made.time; --at) swap(clip.events[at], clip.events[at - 1]);
    }
    CompressionSettings& s = clip.settings;
    const auto number = [&](const char* key, f32& value) { value = static_cast<f32>(text[key].asNumber(static_cast<f64>(value))); };
    number("tolerance", s.tolerance);
    number("skinDistance", s.skinDistance);
    number("sampleRate", s.sampleRate);
    s.sampleRate = clamp(s.sampleRate, 1.0f, 240.0f);
    return true;
}

} // namespace

bool readClipText(Span<const u8> file, ClipText& clip, String* error) {
    JsonDocument document;
    return parseAssetText(file, document, error) && readClip(document.root(), clip, error);
}

void writeClipText(const ClipText& clip, String& text) {
    JsonWriter writer(text, true);
    writer.beginObject();
    if (!clip.model.empty()) writer.key("model").string(clip.model);
    if (!clip.animation.empty()) writer.key("animation").string(clip.animation);
    if (clip.skin != ClipText::kFirstSkin) writer.key("skin").integer(clip.skin);
    if (!clip.loops) writer.key("loops").boolean(false);
    if (!clip.events.empty()) {
        writer.key("events").beginArray();
        for (const ClipEvent& event : clip.events) {
            writer.beginObject().key("time").number(event.time).key("name").string(event.name.view());
            if (event.value != 0.0f) writer.key("value").number(event.value);
            writer.endObject();
        }
        writer.endArray();
    }
    const CompressionSettings usual;
    const auto number = [&](const char* key, f32 value, f32 other) {
        if (value != other) writer.key(key).number(value);
    };
    number("tolerance", clip.settings.tolerance, usual.tolerance);
    number("skinDistance", clip.settings.skinDistance, usual.skinDistance);
    number("sampleRate", clip.settings.sampleRate, usual.sampleRate);
    writer.endObject();
    text += "\n";
}

bool loadSkeleton(Span<const u8> file, FileLoader load, Skeleton& out, String* error) {
    out = Skeleton{};
    if (isAssetText(file)) {
        JsonDocument text;
        geometry::ModelData model;
        i32 skin = 0;
        return parseAssetText(file, text, error) && readSource(text.root(), load, model, out, skin, error);
    }
    VersionedFile opened;
    if (!opened.open(kSkeletonFile, file, error)) return false;
    BinaryReader in(opened.content());
    const u64 count = in.readVarU64();
    if (count > in.remaining() / (sizeof(Transform) + sizeof(Mat4))) return fail(error, "damaged");
    for (u32 i = 0; i < count && !in.failed(); ++i) {
        out.names.push(Name(in.readString()));
        const i32 parent = static_cast<i32>(in.readVarI64());
        if (parent < -1 || parent >= static_cast<i32>(i)) return fail(error, "damaged");
        out.parents.push(parent);
        out.rest.push(in.read<Transform>());
        out.inverseBind.push(in.read<Mat4>());
    }
    return (!in.failed() && in.atEnd()) || fail(error, "damaged");
}

bool loadClip(Span<const u8> file, FileLoader load, CompressedClip& out, String* error) {
    out = CompressedClip{};
    if (isAssetText(file)) {
        JsonDocument document;
        geometry::ModelData model;
        Skeleton skeleton;
        i32 skin = 0;
        if (!parseAssetText(file, document, error) || !readSource(document.root(), load, model, skeleton, skin, error)) return false;
        const JsonValue& text = document.root();
        const StringView wanted = text["animation"].asString();
        u32 index = 0;
        while (index < model.animations.size() && !wanted.empty() && !(model.animations[index].name == wanted)) ++index;
        if (index >= model.animations.size()) return fail(error, String::format("the model has no animation '%.*s'", static_cast<int>(wanted.size()), wanted.data()));
        KeyframeClip keys;
        if (!importClip(model, index, skin, skeleton, keys)) return fail(error, "the animation is not valid");
        ClipText clip;
        if (!readClip(text, clip, error)) return false;
        for (const ClipEvent& event : clip.events) {
            if (event.time > keys.duration) return fail(error, String::format("the event '%s' is after the end, which is at %.3f", event.name.cStr(), static_cast<f64>(keys.duration)));
        }
        keys.loops = clip.loops;
        keys.events = move(clip.events);
        out.compress(keys, skeleton, clip.settings, keys.morphs.size());
        return true;
    }
    VersionedFile opened;
    if (!opened.open(kClipFile, file, error)) return false;
    BinaryReader in(opened.content());
    out.name = String(in.readString());
    out.duration = in.read<f32>();
    out.loops = in.read<u8>() != 0;
    const u64 events = in.readVarU64();
    for (u64 i = 0; i < events && !in.failed(); ++i) {
        ClipEvent event;
        event.time = in.read<f32>();
        event.name = Name(in.readString());
        event.value = in.read<f32>();
        out.events.push(event);
    }
    if (!in.failed() && out.duration >= 0.0f && out.duration < 1e6f && ClipFile::read(in, out) && in.atEnd()) return true;
    out = CompressedClip{};
    return fail(error, "damaged");
}

void encodeSkeleton(const Skeleton& skeleton, Array<u8>& file) {
    BinaryWriter out;
    out.writeVarU64(skeleton.jointCount());
    for (u32 i = 0; i < skeleton.jointCount(); ++i) {
        out.writeString(skeleton.names[i].view());
        out.writeVarI64(skeleton.parents[i]);
        out.write(skeleton.rest[i]);
        out.write(skeleton.inverseBind[i]);
    }
    writeVersionedFile(kSkeletonFile, out.bytes(), file);
}

void encodeClip(const CompressedClip& clip, Array<u8>& file) {
    BinaryWriter out;
    out.writeString(clip.name.view());
    out.write(clip.duration);
    out.write(static_cast<u8>(clip.loops));
    out.writeVarU64(clip.events.size());
    for (const ClipEvent& event : clip.events) {
        out.write(event.time);
        out.writeString(event.name.view());
        out.write(event.value);
    }
    ClipFile::write(clip, out);
    writeVersionedFile(kClipFile, out.bytes(), file);
}

} // namespace nt::animation
