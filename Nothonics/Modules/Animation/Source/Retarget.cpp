#include <Nothonics/Animation/Retarget.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

// "mixamorig:LeftForeArm" -> side 'l', part "forearm".
struct Part {
    char side = 0;
    u32 part = 0; // into kParts, + 1; 0: unknown
    u32 number = 0;
};

struct Alias {
    const char* text;
    u32 part;
};
// Longer names before the shorter ones they contain.
constexpr Alias kAliases[] = {
    {"hips", 1},     {"pelvis", 1},   {"upperchest", 3}, {"chest", 3},     {"spine", 2},    {"neck", 4},      {"head", 5},      {"clavicle", 6},  {"shoulder", 6},
    {"forearm", 8},  {"lowerarm", 8}, {"elbow", 8},      {"upperarm", 7},  {"hand", 9},     {"wrist", 9},     {"upperleg", 10}, {"upleg", 10},    {"thigh", 10},
    {"lowerleg", 11}, {"calf", 11},   {"shin", 11},      {"knee", 11},     {"foot", 12},    {"ankle", 12},    {"toe", 13},      {"ball", 13},     {"tail", 14},
    {"thumb", 15},   {"index", 16},   {"middle", 17},    {"ring", 18},     {"pinky", 19},   {"little", 19},   {"arm", 7},       {"leg", 11},
};

Part identify(StringView name) {
    Part out;
    // Lower case letters only; what separators set apart is looked at for the side.
    char letters[64];
    u32 count = 0;
    u32 start = 0;
    for (u32 i = 0; i < name.size(); ++i) {
        if (name[i] == ':' || name[i] == '|') start = i + 1; // a namespace
    }
    char word[64];
    u32 wordLength = 0;
    auto endWord = [&] {
        if (wordLength == 1 && (word[0] == 'l' || word[0] == 'r')) {
            out.side = word[0];
            --count; // not part of the name
        }
        wordLength = 0;
    };
    for (u32 i = start; i < name.size() && count < 63; ++i) {
        char c = name[i];
        const bool upper = c >= 'A' && c <= 'Z';
        if (c >= '0' && c <= '9') {
            out.number = out.number * 10 + static_cast<u32>(c - '0');
            endWord();
            continue;
        }
        if (upper) c = static_cast<char>(c - 'A' + 'a');
        if (c < 'a' || c > 'z') {
            endWord();
            continue;
        }
        const bool nextLower = i + 1 < name.size() && name[i + 1] >= 'a' && name[i + 1] <= 'z';
        if (upper && nextLower) endWord();
        letters[count++] = c;
        word[wordLength++] = c;
    }
    endWord();
    StringView text(letters, count);
    if (text.startsWith("left")) {
        out.side = 'l';
        text = StringView(letters + 4, count - 4);
    } else if (text.startsWith("right")) {
        out.side = 'r';
        text = StringView(letters + 5, count - 5);
    }
    for (const Alias& a : kAliases) {
        if (!text.contains(StringView(a.text))) continue;
        out.part = a.part;
        break;
    }
    return out;
}

} // namespace

Array<Retargeter::Pair> Retargeter::guessPairs(const Skeleton& source, const Skeleton& target) {
    Array<Pair> pairs;
    Array<u8> used;
    used.resize(source.jointCount());
    Array<Part> parts;
    for (const Name n : source.names) parts.push(identify(n.view()));
    // The same part several times (spine, spine1, spine2): the n-th goes to the n-th.
    for (u32 t = 0; t < target.jointCount(); ++t) {
        u32 found = source.find(target.names[t]);
        if (found == kNoJoint || used[found]) {
            found = kNoJoint;
            const Part wanted = identify(target.names[t].view());
            for (u32 s = 0; s < parts.size() && wanted.part != 0 && found == kNoJoint; ++s) {
                const bool finger = wanted.part >= 15;
                if (!used[s] && parts[s].part == wanted.part && parts[s].side == wanted.side && (!finger || parts[s].number == wanted.number)) found = s;
            }
        }
        if (found == kNoJoint) continue;
        used[found] = 1;
        pairs.push(Pair{found, t});
    }
    return pairs;
}

void Retargeter::setup(const Skeleton& source, const Skeleton& target, Span<const Pair> pairs, bool matchBones) {
    m_source = &source;
    m_target = &target;
    m_joints.clear();
    m_joints.resize(target.jointCount());
    m_sourceRest.resize(source.jointCount());
    m_targetRest.resize(target.jointCount());
    localToModel(source, source.rest.span(), m_sourceRest.span());
    localToModel(target, target.rest.span(), m_targetRest.span());
    m_root = kNoJoint;
    for (const Pair& p : pairs) {
        m_joints[p.target].source = p.source;
        m_root = min(m_root, p.target);
    }
    m_scale = 1.0f;
    if (m_root == kNoJoint) return;
    const f32 sourceHeight = m_sourceRest[m_joints[m_root].source].translation.y, targetHeight = m_targetRest[m_root].translation.y;
    if (sourceHeight > 1e-3f && targetHeight > 1e-3f) m_scale = targetHeight / sourceHeight;
    if (!matchBones) return;
    for (u32 t = 0; t < target.jointCount(); ++t) {
        if (m_joints[t].source == kNoJoint) continue;
        // The bone: to the only paired joint below. Hips and chests with several have none.
        u32 child = kNoJoint, children = 0;
        for (u32 k = t + 1; k < target.jointCount(); ++k) {
            if (m_joints[k].source == kNoJoint || !target.isBelow(k, t)) continue;
            bool direct = true;
            for (i32 j = target.parents[k]; j > static_cast<i32>(t) && direct; j = target.parents[static_cast<u32>(j)]) direct = m_joints[static_cast<u32>(j)].source == kNoJoint;
            if (!direct) continue;
            child = k;
            ++children;
        }
        if (children != 1 || !source.isBelow(m_joints[child].source, m_joints[t].source)) {
            // Ends (hands, heads) go on like the bone they belong to.
            for (i32 j = target.parents[t]; children == 0 && j >= 0; j = target.parents[static_cast<u32>(j)]) {
                if (m_joints[static_cast<u32>(j)].source == kNoJoint) continue;
                m_joints[t].correction = m_joints[static_cast<u32>(j)].correction;
                break;
            }
            continue;
        }
        const Vec3 from = m_targetRest[child].translation - m_targetRest[t].translation;
        const Vec3 to = m_sourceRest[m_joints[child].source].translation - m_sourceRest[m_joints[t].source].translation;
        if (lengthSquared(from) > 1e-10f && lengthSquared(to) > 1e-10f) m_joints[t].correction = Quat::fromTo(normalize(from), normalize(to));
    }
}

void Retargeter::apply(const Pose& source, Pose& target) const {
    Array<Transform> from, to;
    from.resize(m_source->jointCount());
    to.resize(m_target->jointCount());
    localToModel(*m_source, source.joints.span(), from.span());
    target.joints.resize(m_target->jointCount());
    for (u32 t = 0; t < m_target->jointCount(); ++t) {
        Transform local = m_target->rest[t];
        const i32 parent = m_target->parents[t];
        const Joint& j = m_joints[t];
        if (j.source != kNoJoint) {
            const Quat turned = from[j.source].rotation * conjugate(m_sourceRest[j.source].rotation);
            const Quat model = turned * j.correction * m_targetRest[t].rotation;
            local.rotation = normalize(parent >= 0 ? conjugate(to[static_cast<u32>(parent)].rotation) * model : model);
            if (t == m_root) {
                const Vec3 place = m_targetRest[t].translation + (from[j.source].translation - m_sourceRest[j.source].translation) * m_scale;
                local.translation = parent >= 0 ? inverse(to[static_cast<u32>(parent)]).transformPoint(place) : place;
            }
        }
        target.joints[t] = local;
        to[t] = parent >= 0 ? to[static_cast<u32>(parent)] * local : local;
    }
    target.morphs = source.morphs;
}

void Retargeter::convert(const Clip& source, KeyframeClip& target, f32 sampleRate) const {
    target = KeyframeClip{};
    target.name = source.name;
    target.duration = source.duration;
    target.loops = source.loops;
    target.events = source.events;
    target.joints.resize(m_target->jointCount());
    const u32 frames = source.duration > 0.0f ? max(static_cast<u32>(ceil(source.duration * sampleRate - 1e-3f)), 1u) + 1 : 1;
    Pose from, to;
    for (u32 f = 0; f < frames; ++f) {
        const f32 time = frames > 1 ? source.duration * static_cast<f32>(f) / static_cast<f32>(frames - 1) : 0.0f;
        source.sample(time, *m_source, from);
        apply(from, to);
        for (u32 t = 0; t < to.joints.size(); ++t) {
            if (m_joints[t].source == kNoJoint) continue;
            target.joints[t].rotation.key(time, to.joints[t].rotation);
            if (t == m_root) target.joints[t].translation.key(time, to.joints[t].translation);
        }
    }
}

} // namespace nt::animation
