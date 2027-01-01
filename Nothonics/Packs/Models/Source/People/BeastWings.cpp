#include "BeastKit.h"

// Wings, in the space of the person: an arm of three bones, with fingers and skin between them, or with feathers. They are built
// as they are held, folded, half open or open, and have a chain of joints each, so that they stir.
namespace nt::packs::models::beast {

using characters::PersonKit;

namespace {

constexpr u32 kJoints = 4; // shoulder, elbow, wrist, and the middle of the hand
constexpr const char* kNames[2] = {"wing.l", "wing.r"};
constexpr u32 kFingers = 4;

// Directions and lengths of the right one, from the shoulder: x out, y up, z back
struct Pose {
    Vec3 upper, lower;           // directions of the bones
    Vec3 finger[kFingers];       // from the wrist; the first is the edge in front
    f32 reach[kFingers];         // how long, in shares of the longest
};
constexpr Pose kFolded{{0.52f, -0.68f, 0.46f}, {0.10f, 0.98f, 0.16f}, {{0.06f, -0.985f, 0.10f}, {-0.02f, -0.985f, 0.17f}, {-0.10f, -0.975f, 0.20f}, {-0.20f, -0.955f, 0.20f}}, {1.0f, 0.93f, 0.80f, 0.62f}};
constexpr Pose kHalf{{0.72f, 0.10f, 0.68f}, {0.42f, 0.86f, 0.28f}, {{0.62f, -0.62f, 0.44f}, {0.40f, -0.82f, 0.40f}, {0.16f, -0.92f, 0.34f}, {-0.10f, -0.95f, 0.26f}}, {1.0f, 0.95f, 0.84f, 0.70f}};
constexpr Pose kOpen{{0.76f, 0.46f, 0.45f}, {0.80f, 0.58f, 0.10f}, {{0.94f, 0.18f, 0.14f}, {0.80f, -0.56f, 0.20f}, {0.44f, -0.87f, 0.22f}, {0.06f, -0.97f, 0.20f}}, {1.0f, 0.96f, 0.88f, 0.78f}};

struct Wing {
    Vec3 shoulder, elbow, wrist, tip[kFingers], root; // root: where the skin ends on the back
    f32 size, narrow;
};

Tie arm(u32 first, f32 t) { // 0 at the shoulder, 1 at the elbow, 2 at the wrist, 3 at the middle of the hand and beyond
    const u32 i = min(static_cast<u32>(max(t, 0.0f)), kJoints - 1);
    return between(tied(first + i), tied(first + min(i + 1, kJoints - 1)), smoothstep(0.35f, 1.0f, saturate(t - static_cast<f32>(i))));
}

} // namespace

bool hasWings(const custom::Traits& traits) {
    const StringView id = traits.choice("species.wings");
    return !id.empty() && id != "none";
}

void wingJoints(const custom::Traits& traits, PersonKit& kit) {
    if (!hasWings(traits)) return;
    const bool folded = traits.is("species.wingPose", "folded"), insect = traits.is("species.wings", "insect");
    // (Stiff enough that they do not swing with the steps of whoever runs: wings of insects would be torn to ribbons)
    for (const char* const name : kNames) addChain(kit, name, characters::kChest, kJoints, {.stiffness = insect ? 0.96f : folded ? 0.92f : 0.86f, .damping = insect ? 0.9f : 0.75f, .gravity = 0.0f, .wind = folded ? 0.25f : 0.5f, .wag = insect ? 0.12f : 0.05f, .radius = 0.0f});
}

namespace {

// A patch of skin between two lines, seen from both sides, cut where `whole` is below 0
void patch(Shaper& shaper, Span<const Point> points, u32 across, bool cut, Span<const f32> whole) {
    if (!cut) return shaper.sheet(points, across, false, true);
    const u32 columns = across + 1, rows = static_cast<u32>(points.size()) / columns;
    const auto corner = [&](const Point& a, const Point& b, f32 wa, f32 wb) { // where the edge of a hole crosses
        const f32 t = wa / (wa - wb);
        Point p;
        p.at = lerp(a.at, b.at, t), p.color = lerp(a.color, b.color, t) * 0.72f, p.uv = a.uv + (b.uv - a.uv) * t, p.tie = between(a.tie, b.tie, t);
        return p;
    };
    const auto put = [&](const Point& a, const Point& b, const Point& c) {
        Vec3 n = cross(b.at - a.at, c.at - a.at);
        if (lengthSquared(n) < 1e-16f) return;
        n = normalize(n), shaper.triangle(a, b, c, n), shaper.triangle(a, c, b, -n);
    };
    const auto face = [&](u32 i, u32 j, u32 k) {
        const u32 at[3] = {i, j, k};
        u32 in = 0;
        for (const u32 v : at) in += whole[v] > 0.0f;
        if (in == 0) return;
        if (in == 3) return put(points[i], points[j], points[k]);
        for (u32 r = 0; r < 3; ++r) { // the one that is alone comes first
            const u32 a = at[r], b = at[(r + 1) % 3], c = at[(r + 2) % 3];
            const bool ia = whole[a] > 0.0f;
            if (ia == (whole[b] > 0.0f) || ia == (whole[c] > 0.0f)) continue;
            const Point ab = corner(points[a], points[b], whole[a], whole[b]), ac = corner(points[a], points[c], whole[a], whole[c]);
            if (ia) put(points[a], ab, ac);
            else put(ab, points[b], points[c]), put(ab, points[c], ac);
            return;
        }
    };
    for (u32 r = 0; r + 1 < rows; ++r) {
        for (u32 c = 0; c < across; ++c) {
            const u32 a = r * columns + c;
            face(a, a + 1, a + columns), face(a + 1, a + columns + 1, a + columns);
        }
    }
}

struct Look {
    render::MaterialId skin, bone;
    Vec3 first, second, horn;
    bool torn;
    u32 seed;
};

void bones(Shaper& shaper, const Wing& w, u32 first, const Look& look, f32 thick) {
    // The arm: thicker at its joints
    Array<Ring> rings;
    const auto run = [&](Vec3 a, Vec3 b, f32 ra, f32 rb, f32 ta, f32 tb, u32 steps, Vec3 bow) {
        for (u32 i = 0; i <= steps; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(steps);
            if (i == 0 && !rings.empty()) continue;
            Ring ring;
            ring.at = lerp(a, b, t) + bow * (sin(kPi * t)), ring.wide = ring.high = lerp(ra, rb, t) * (0.80f + 0.20f * square(2.0f * t - 1.0f)), ring.tie = arm(first, lerp(ta, tb, t)), rings.push(ring);
        }
    };
    const Vec3 in = normalize(w.shoulder - w.elbow);
    run(w.shoulder + in * 0.045f, w.shoulder, thick * 1.5f, thick * 1.5f, 0.0f, 0.0f, 2, {});
    run(w.shoulder, w.elbow, thick * 1.45f, thick * 1.12f, 0.0f, 1.0f, 7, {});
    run(w.elbow, w.wrist, thick * 1.12f, thick * 0.92f, 1.0f, 2.0f, 9, {});
    Ring end = rings.back();
    end.at += normalize(w.wrist - w.elbow) * thick * 0.6f, end.wide = end.high = 0.0f, rings.push(end);
    frames(rings, {0, 0, 1});
    shaper.tube(rings.span(), 10, [&](u32 r, f32 angle, Vec3& color) {
        color = look.first * (0.88f + 0.12f * sin(angle));
        return 1.0f + 0.05f * rough({cos(angle) * 2.0f, static_cast<f32>(r) * 0.4f, sin(angle) * 2.0f});
    });
}

Vec3 along(Vec3 a, Vec3 b, Vec3 bow, f32 t) { return lerp(a, b, t) + bow * (4.0f * t * (1.0f - t)); }

// Wings of skin: a finger is a slender bone that bends a little, and between two of them the skin sags and ends in a bow
void leather(Shaper& shaper, const Wing& w, u32 first, const Look& look, f32 thick, bool dragon, f32 open) {
    shaper.use(look.skin);
    bones(shaper, w, first, look, thick);
    const Vec3 out = normalize(cross(w.tip[0] - w.wrist, w.tip[kFingers - 1] - w.wrist)); // away from the skin
    const Vec3 bows[kFingers] = {normalize(cross(out, w.tip[0] - w.wrist)) * -0.05f * w.size, {}, {}, {}};
    for (u32 f = 0; f < kFingers; ++f) {
        Array<Ring> rings;
        for (u32 i = 0; i <= 14; ++i) {
            const f32 t = static_cast<f32>(i) / 14.0f;
            Ring ring;
            const f32 knuckle = exp(-square((t - 0.42f) * 16.0f)) * 0.35f;
            ring.at = along(w.wrist, w.tip[f], bows[f] * (1.0f - open * 0.3f), t), ring.wide = ring.high = i == 14 ? 0.0f : thick * lerp(0.62f, 0.17f, pow(t, 0.7f)) * (1.0f + knuckle), ring.tie = arm(first, 2.0f + min(t * 1.6f, 1.0f)), ring.color = mix(look.first, look.horn, 0.5f * smoothstep(0.6f, 1.0f, t)), rings.push(ring);
        }
        frames(rings, out);
        shaper.tube(rings.span(), 7);
    }
    // The skin: between the fingers, from the last one to the back, and in front of the elbow
    for (u32 p = 0; p < kFingers + 1; ++p) {
        const u32 kAcross = look.torn ? 12u : 8u, kRows = look.torn ? 16u : 10u;
        Array<Point> points;
        Array<f32> whole;
        const bool last = p + 1 == kFingers, front = p == kFingers;
        for (u32 r = 0; r <= kRows; ++r) {
            const f32 t = static_cast<f32>(r) / static_cast<f32>(kRows);
            for (u32 k = 0; k <= kAcross; ++k) {
                const f32 s = static_cast<f32>(k) / static_cast<f32>(kAcross), sag = 4.0f * s * (1.0f - s);
                Vec3 a, b;
                Tie ta, tb;
                f32 depth;
                if (front) { // a small web from the shoulder to the wrist
                    a = lerp(w.shoulder, w.elbow, t), b = lerp(w.wrist, w.elbow, t), ta = arm(first, t), tb = arm(first, 2.0f - t), depth = 0.0f;
                    const Vec3 mid = lerp(lerp(a, b, s), w.elbow, 0.55f * sag);
                    a = b = mid;
                } else if (last) { // along the arm on one side, and along the finger on the other
                    // Rows go from the arm to the hem
                    const Vec3 top = s < 0.5f ? lerp(w.wrist, w.elbow, s * 2.0f) : lerp(w.elbow, w.root, s * 2.0f - 1.0f), low = lerp(w.tip[p], w.root + Vec3{0.01f, lerp(-0.04f, -0.16f, min(open * 2.0f, 1.0f)), 0.0f} * w.size, s);
                    const Vec3 mid = lerp(top, low, t * (1.0f - lerp(0.62f, 0.30f, min(open * 2.0f, 1.0f)) * sag)), finger = along(w.wrist, w.tip[p], bows[p], t);
                    a = b = lerp(mid, finger, square(square(1.0f - s)));
                    ta = tb = between(between(arm(first, 2.0f - s * 2.0f), tied(characters::kChest), smoothstep(0.75f, 1.0f, s)), arm(first, 2.0f + min(t * 1.6f, 1.0f)), t * (1.0f - s)), depth = t;
                } else {
                    // The hem is a bow towards the wrist
                    const f32 far = t * (1.0f - (dragon ? 0.31f : 0.21f) * sag);
                    a = along(w.wrist, w.tip[p], bows[p] * (1.0f - open * 0.3f), far), b = along(w.wrist, w.tip[p + 1], bows[p + 1], far), ta = arm(first, 2.0f + min(far * 1.6f, 1.0f)), tb = ta, depth = t;
                }
                Point q;
                const f32 width = distance(a, b);
                // Slack skin hangs out behind the bones: much when it is folded
                q.at = lerp(a, b, s) + out * (sag * (front ? 0.012f * w.size : 0.012f * w.size + width * lerp(0.55f, 0.16f, open) * smoothstep(0.0f, 0.4f, t)) * (p % 2 && open < 0.5f ? -1.0f : 1.0f));
                const f32 veins = rough({s * 5.0f + static_cast<f32>(p) * 7.0f, t * 3.0f, 2.0f}) * 0.10f + 0.08f * rough({s * 17.0f, t * 9.0f, static_cast<f32>(p)});
                q.color = mix(look.first, look.second, smoothstep(0.05f, 0.75f, depth * 0.75f + sag * 0.35f)) * (0.90f + veins - 0.18f * (1.0f - sag) * (1.0f - depth)), q.uv = {(s + static_cast<f32>(p)) * 0.22f, t * 0.45f}, q.tie = between(ta, tb, s);
                points.push(q);
                // Holes in the middle, slits from the hem; the skin at the bones holds
                const Vec3 n{s * 3.2f + static_cast<f32>(p) * 11.0f + static_cast<f32>(look.seed % 31), t * 4.2f, 0.5f};
                whole.push(front ? 1.0f : min(0.34f - rough(n) * smoothstep(0.1f, 0.5f, sag) * 0.75f - 0.30f * smoothstep(0.45f, 1.0f, t) * sag, r == kRows ? 0.5f - 1.4f * abs(rough({s * 9.0f + static_cast<f32>(p) * 5.0f, 3.0f, 1.0f})) : 1.0f));
            }
        }
        patch(shaper, points.span(), kAcross, look.torn, whole.span());
    }
    // A thumb with a claw on the wrist, and claws where fingers end
    shaper.use(look.bone);
    const auto thorn = [&](Vec3 from, Vec3 way, f32 length, f32 radius, const Tie& tie, f32 bend) {
        Array<Ring> rings;
        sweep(from, way, out, length, Bends{{}, normalize(cross(way, out)) * bend, normalize(cross(way, out)) * bend * 1.6f}, 8, rings);
        for (Ring& ring : rings) ring.wide = ring.high = radius * pow(1.0f - ring.t, 0.75f), ring.tie = tie, ring.color = look.horn * (0.65f + 0.45f * ring.t);
        shaper.tube(rings.span(), 8);
    };
    const Vec3 up = normalize(w.wrist - w.elbow);
    thorn(w.wrist, normalize(up + out * 0.25f), (dragon ? 0.115f : 0.075f) * w.size, thick * 0.62f, arm(first, 2.0f), 0.9f);
    if (dragon) {
        thorn(w.elbow, normalize(w.elbow - lerp(w.shoulder, w.wrist, 0.5f)), 0.07f * w.size, thick * 0.6f, arm(first, 1.0f), 0.4f);
        for (u32 f = 0; f < kFingers; ++f) {
            const Vec3 way = normalize(w.tip[f] - w.wrist);
            thorn(w.tip[f] - way * 0.012f * w.size, way, 0.05f * w.size, thick * 0.26f, arm(first, 3.0f), 0.5f);
        }
        // A ridge of small plates along the arm
        for (u32 i = 1; i < 7; ++i) thorn(lerp(w.elbow, w.wrist, static_cast<f32>(i) / 7.0f), normalize(up * 0.4f - normalize(w.tip[1] - w.wrist) + out * 0.2f), 0.028f * w.size, thick * 0.34f, arm(first, 1.0f + static_cast<f32>(i) / 7.0f), 0.3f);
    }
}

// Wings of a bird: short feathers on the arm, and rows of longer ones that grow from the edge of it
void plumage(Shaper& shaper, const Wing& w, u32 first, const Look& look, f32 thick, f32 open, u32 rows) {
    shaper.use(look.skin);
    bones(shaper, w, first, look, thick * 1.1f);
    const Vec3 hand = w.wrist + normalize(w.tip[0] - w.wrist) * (0.20f * w.size * lerp(0.5f, 1.0f, open)); // the feathers of the hand grow from here on
    const Vec3 out = normalize(cross(w.tip[0] - w.wrist, w.tip[kFingers - 1] - w.wrist));
    const auto place = [&](f32 t, Vec3& at, Vec3& way, f32& far, Tie& tie) { // along the arm: 0 at the shoulder, 1 at the end of the hand
        if (t < 0.28f) at = lerp(w.shoulder, w.elbow, t / 0.28f), tie = arm(first, t / 0.28f);
        else if (t < 0.62f) at = lerp(w.elbow, w.wrist, (t - 0.28f) / 0.34f), tie = arm(first, 1.0f + (t - 0.28f) / 0.34f);
        else at = lerp(w.wrist, hand, (t - 0.62f) / 0.38f), tie = arm(first, 2.0f + (t - 0.62f) / 0.38f);
        // They fan out: from down along the body to out along the hand
        const f32 fan = smoothstep(0.30f, 1.0f, t) * static_cast<f32>(kFingers - 1), i = static_cast<f32>(kFingers - 1) - fan;
        const u32 k = min(static_cast<u32>(i), kFingers - 2);
        const Vec3 a = w.tip[k] - w.wrist, b = w.tip[k + 1] - w.wrist, inner = normalize(w.tip[kFingers - 1] - w.wrist);
        way = normalize(lerp(normalize(a), normalize(b), i - static_cast<f32>(k))), far = lerp(length(a), length(b), i - static_cast<f32>(k));
        if (t < 0.3f) way = normalize(lerp(normalize(inner + Vec3{-0.35f, 0, 0}), inner, t / 0.3f)), far *= lerp(0.55f, 1.0f, t / 0.3f);
    };
    // The longest first; shorter rows lie over them
    struct Row {
        u32 count;
        f32 from, to, length, width, above;
        f32 pale;
    };
    const Row kRows[] = {{22, 0.0f, 1.0f, 1.0f, 0.105f, 0.0f, 1.0f}, {20, 0.0f, 0.97f, 0.56f, 0.090f, 0.010f, 0.75f}, {20, 0.02f, 0.95f, 0.33f, 0.074f, 0.020f, 0.45f}, {18, 0.04f, 0.93f, 0.19f, 0.060f, 0.028f, 0.2f}};
    for (const f32 face : few(1.0f, -1.0f)) {
        for (u32 r = 0; r < rows; ++r) {
            const Row& row = kRows[r];
            if (r == 0 && face < 0.0f) continue; // the long ones are seen from both sides
            for (u32 i = 0; i < row.count; ++i) {
                const f32 t = lerp(row.from, row.to, static_cast<f32>(i) / static_cast<f32>(row.count - 1));
                Vec3 at, way;
                f32 far;
                Tie tie;
                place(t, at, way, far, tie);
                const f32 luck = chance(look.seed, 600 + r * 40 + i);
                Shaper::Plume f;
                f.at = at + out * (face * (row.above * w.size + thick * 0.5f + 0.0012f * static_cast<f32>(i))) - way * (0.012f * w.size), f.along = normalize(way + out * (face * 0.03f)), f.above = out * face;
                f.length = far * row.length * (0.96f + 0.08f * luck), f.width = row.width * w.size * lerp(0.85f, 1.15f, w.narrow > 0.0f ? 0.0f : 0.5f) * (r == 0 && t > 0.62f ? 0.92f : 1.0f), f.bend = (r == 0 ? -0.22f : -0.12f) * face, f.point = r == 0 && t > 0.6f ? 0.75f : 0.25f;
                f.color = mix(look.first, look.second, 0.22f * row.pale) * (0.86f + 0.2f * luck), f.tip = mix(look.first, look.second, row.pale) * (0.9f + 0.15f * luck), f.tie = tie, f.end = between(tie, arm(first, 3.0f), t > 0.55f ? 0.6f : 0.0f), f.fine = true;
                shaper.feather(f);
            }
        }
    }
    // Small ones cover the arm itself
    for (u32 i = 0; i < 44; ++i) {
        const f32 t = (static_cast<f32>(i % 22) + 0.5f * static_cast<f32>(i / 22)) / 22.0f, face = i < 22 ? 1.0f : -1.0f;
        Vec3 at, way;
        f32 far;
        Tie tie;
        place(t, at, way, far, tie);
        Shaper::Plume f;
        f.at = at + out * (face * thick * 0.9f) - way * (thick * 1.2f), f.along = way, f.above = normalize(out * face - way * 0.5f), f.length = 0.085f * w.size, f.width = 0.045f * w.size, f.bend = 0.0f, f.point = 0.2f, f.color = look.first * (0.8f + 0.25f * chance(look.seed, 900 + i)), f.tip = mix(look.first, look.second, 0.12f), f.tie = f.end = tie;
        shaper.feather(f);
    }
}

// Two pairs of glassy blades with veins
void glassy(Shaper& shaper, const Making& making, const Wing& w, u32 first, const Look& look, f32 open) {
    render::MaterialDesc desc;
    desc.baseColor = {look.second.x, look.second.y, look.second.z, 0.38f}, desc.roughness = 0.12f, desc.metallic = 0.0f, desc.transparent = true, desc.doubleSided = true, desc.drawn = render::Drawn::Plain;
    desc.emissive = {look.second.x, look.second.y, look.second.z, 1.0f}, desc.emissiveIntensity = 350.0f;
    render::MaterialId pane{};
    if (!making.engine.headless()) pane = making.engine.scene().addMaterial(desc), making.own.materials.push(pane);
    for (u32 pair = 0; pair < 2; ++pair) {
        const Vec3 way = normalize(pair ? lerp(Vec3{0.30f, -0.94f, 0.22f}, Vec3{0.86f, -0.42f, 0.30f}, open) : lerp(Vec3{0.26f, -0.90f, 0.36f}, Vec3{0.88f, 0.44f, 0.22f}, open));
        const Vec3 face = normalize(cross(way, abs(way.y) > 0.8f ? Vec3{1, 0, 0.25f} : Vec3{0, 1, 0.1f})), beside = cross(face, way);
        const f32 length = (pair ? 0.66f : 0.92f) * w.size, wide = (pair ? 0.105f : 0.125f) * w.size * (1.0f - 0.35f * w.narrow);
        const Vec3 from = w.shoulder + Vec3{0, pair ? -0.055f : 0.0f, pair ? 0.004f : 0.0f};
        const auto place = [&](f32 t, f32 s) { // s from -1, the edge in front, to 1
            const f32 half = wide * pow(sin(kPi * pow(t, 0.72f) * 0.97f + 0.02f), 0.75f) * (0.55f + 0.45f * t);
            return from + way * (t * length) + beside * (s * half * (s > 0.0f ? 1.25f : 0.75f)) + face * (0.03f * w.size * (t * t) - 0.012f * w.size * (1.0f - s * s) * sin(t * 9.0f));
        };
        constexpr u32 kRows = 14, kAcross = 6;
        Array<Point> points;
        for (u32 r = 0; r <= kRows; ++r) {
            for (u32 k = 0; k <= kAcross; ++k) {
                const f32 t = static_cast<f32>(r) / static_cast<f32>(kRows), s = static_cast<f32>(k) / static_cast<f32>(kAcross) * 2.0f - 1.0f;
                Point p;
                p.at = place(t, s), p.color = mix(look.first, look.second, 0.4f + 0.6f * t) + Vec3{0.2f} * (0.5f + 0.5f * sin(t * 11.0f + s * 3.0f)), p.uv = {s, t}, p.tie = arm(first, t * 3.0f);
                points.push(p);
            }
        }
        shaper.use(pane);
        shaper.sheet(points.span(), kAcross, false);
        shaper.use(look.bone);
        const auto vein = [&](FunctionRef<Vec2(f32)> line, f32 radius, u32 steps) {
            Array<Ring> rings;
            for (u32 i = 0; i <= steps; ++i) {
                const f32 u = static_cast<f32>(i) / static_cast<f32>(steps);
                const Vec2 at_ = line(u);
                Ring ring;
                ring.at = place(at_.x, at_.y), ring.wide = ring.high = radius * w.size * (1.0f - 0.7f * u), ring.color = look.first * 0.7f, ring.tie = arm(first, at_.x * 3.0f), rings.push(ring);
            }
            frames(rings, face);
            shaper.tube(rings.span(), 5);
        };
        vein([](f32 u) { return Vec2{u * 0.99f, -1.0f}; }, 0.0052f, 16), vein([](f32 u) { return Vec2{u * 0.99f, 1.0f}; }, 0.0022f, 16), vein([](f32 u) { return Vec2{u * 0.97f, -0.25f}; }, 0.0034f, 12);
        for (u32 i = 0; i < 6; ++i) {
            const f32 t = 0.16f + 0.13f * static_cast<f32>(i);
            vein([&](f32 u) { return Vec2{t + 0.09f * u, lerp(-0.25f, 1.0f, u)}; }, 0.0020f, 4), vein([&](f32 u) { return Vec2{t + 0.05f * u, lerp(-0.25f, -1.0f, u)}; }, 0.0018f, 3);
        }
    }
}

} // namespace

void growWings(const Making& making, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    PersonKit& kit = making.kit;
    if (!hasWings(traits) || findChain(kit, kNames[0]) == animation::kNoJoint) return;
    const StringView id = traits.choice("species.wings"), held = traits.choice("species.wingPose");
    const bool insect = id == "insect", shadow = id == "shadow", feathered = id == "feathered", small = id == "small";
    const Pose& pose = held == "open" ? kOpen : held == "half" ? kHalf : kFolded;
    const f32 open = held == "open" ? 1.0f : held == "half" ? 0.55f : 0.0f;
    const f32 larger = traits.share("species.wingSize"), narrow = traits.share("species.wingShape"), body = bindPlace(kit, characters::kChest).y / 1.26f;
    const f32 size = body * (small ? 0.46f : id == "dragon" ? 1.10f : 1.0f) * (larger > 0.0f ? 1.0f + 0.4f * larger : 1.0f + 0.38f * larger);

    // Where they grow: on the shoulder blades, or on what lies over them
    Surface back;
    const Aabb behind{{-0.24f, 1.1f, 0.0f}, {0.24f, 1.55f, 0.5f}};
    shaped(making, seen().trunk, behind, back), shaped(making, seen().over, behind, back), shaped(making, seen().under, behind, back);
    const Vec3 chest = bindPlace(kit, characters::kChest);

    Grown& out = grown.emplace();
    out.shaped = true;
    Shaper shaper(out);
    shaper.swaps = false;
    Look look;
    look.first = colorOf(traits.color("species.wingColor")), look.second = colorOf(traits.color("species.wingColor2")), look.horn = colorOf(traits.color("species.hornColor")), look.seed = traits.seed(), look.torn = id == "tattered" || shadow;
    look.bone = stuffOf(making, "Horn"), look.skin = stuffOf(making, feathered ? "Feathers" : insect ? "Horn" : "Hide");
    if (shadow && !making.engine.headless()) {
        // Nearly black, and it does not shine: what little is seen of it is a glow at the edges
        render::MaterialDesc desc;
        desc.baseColor = {0.012f, 0.010f, 0.018f, 0.86f}, desc.roughness = 1.0f, desc.transparent = true, desc.drawn = render::Drawn::Plain, desc.emissive = {look.second.x * 0.5f, look.second.y * 0.5f, look.second.z * 0.5f, 1.0f}, desc.emissiveIntensity = 60.0f;
        look.skin = making.engine.scene().addMaterial(desc), making.own.materials.push(look.skin);
    }
    for (const f32 side : few(1.0f, -1.0f)) {
        Wing w;
        w.size = size, w.narrow = narrow;
        Spot spot;
        const Vec3 from{side * 0.072f * body, chest.y + 0.105f * body, chest.z};
        const bool found = back.look(from, {0, 0, 1}, 0.4f, spot, true);
        const Vec3 at = found ? spot.at : from + Vec3{0, 0, 0.11f * body};
        w.shoulder = Vec3{at.x * side, at.y, at.z - 0.006f};
        // The bones are as long as the wing is large; narrow ones have longer arms and shorter fingers in the middle
        const f32 upper = 0.24f * size, lower = lerp(0.38f, 0.44f, 0.5f + 0.5f * narrow) * size, long_ = (feathered ? 0.84f : 0.98f) * size;
        w.elbow = w.shoulder + normalize(pose.upper) * upper, w.wrist = w.elbow + normalize(pose.lower) * lower;
        for (u32 f = 0; f < kFingers; ++f) {
            const f32 middle = static_cast<f32>(f) / static_cast<f32>(kFingers - 1);
            w.tip[f] = w.wrist + normalize(pose.finger[f]) * (long_ * pose.reach[f] * (1.0f - 0.30f * narrow * middle) * (1.0f + 0.06f * narrow * (1.0f - middle)));
        }
        Spot low;
        // (Folded ones are gathered up below the shoulder: farther down their skin would look like a strap around the waist)
        const Vec3 under{side * 0.045f * body, chest.y + lerp(0.045f, -0.09f, min(open * 2.0f, 1.0f)) * body, chest.z};
        w.root = back.look(under, {0, 0, 1}, 0.4f, low, true) ? Vec3{low.at.x * side, low.at.y, low.at.z + 0.004f} : w.shoulder + Vec3{-0.02f, -0.2f * body, 0.0f};
        // Not into the ground, and not into the back
        for (Vec3& tip : w.tip) {
            if (tip.y < 0.10f) tip = lerp(w.wrist, tip, clamp((w.wrist.y - 0.10f) / max(w.wrist.y - tip.y, 1e-3f), 0.2f, 1.0f));
            tip.z = max(tip.z, w.shoulder.z + 0.05f * body);
        }
        const u32 first = findChain(kit, kNames[side > 0.0f]);
        const Vec3 places[kJoints] = {{w.shoulder.x * side, w.shoulder.y, w.shoulder.z}, {w.elbow.x * side, w.elbow.y, w.elbow.z}, {w.wrist.x * side, w.wrist.y, w.wrist.z}, [&] {
                                          const Vec3 m = lerp(w.wrist, (w.tip[0] + w.tip[2]) * 0.5f, 0.5f);
                                          return Vec3{m.x * side, m.y, m.z};
                                      }()};
        placeChain(kit, first, {places, kJoints});
        shaper.side = side;
        const f32 thick = 0.0175f * (0.55f + 0.45f * size);
        if (insect) glassy(shaper, making, w, first, look, open);
        else if (feathered) plumage(shaper, w, first, look, thick, open, 4);
        else leather(shaper, w, first, look, thick * (id == "dragon" ? 1.25f : 1.0f), id == "dragon", open);
    }
}

} // namespace nt::packs::models::beast
