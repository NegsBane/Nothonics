#include "Shape.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>

#include "BodyFrame.h"

namespace nt::packs::models::shape {

using namespace characters;

namespace {

constexpr f32 kPeople = kHumanHeight, kSkull = kHumanHeight - 1.58f; // from the joint of the head to its top
constexpr f32 kUpperArm = 0.285f, kArm = 0.54f, kKnuckles = 0.625f, kThigh = 0.42f, kLeg = 0.835f, kSole = 0.92f;

f32 bump(f32 x) { return exp(-x * x); }
f32 above(f32 x) { return max(x, 0.0f); }
// Where the head of a figure ends and its trunk begins: above 0 is the head. As neck_line() in Blender/PeopleBody.py
f32 neckLine(Vec3 p) { return p.y - 1.512f + 0.3f * min(-p.z, 0.03f) - 0.8f * max(abs(p.x) - 0.058f, 0.0f); }
f32 sideOf(f32 x) { return x < 0.0f ? -1.0f : 1.0f; }

// How far from the middle of a limb a point comes that was `r` from it, where the limb is `mean` thick and becomes `girth` as thick.
// What stands out of that round shape is not enlarged as much on limbs that are short and thick, or each muscle would be a lump there;
// and what is far outside, as wide sleeves are, keeps its distance.
f32 thickened(f32 r, f32 mean, f32 girth, f32 longer, f32 whole) {
    const f32 detail = lerp(lerp(girth, longer, 0.75f), girth, whole), out = 1.6f * mean;
    const f32 there = girth * mean + detail * (min(r, out) - mean);
    return max(there, 0.2f * r) + max(r - out, 0.0f) * lerp(1.0f, girth, whole);
}

const animation::Skeleton& modeled() {
    static const animation::Skeleton skeleton = makeHumanSkeleton();
    return skeleton;
}
struct Modeled {
    Transform joints[kJointCount], back[kJointCount];
    Modeled() {
        for (u32 i = 0; i < kJointCount; ++i) back[i] = Transform::fromMat4(modeled().inverseBind[i]), joints[i] = inverse(back[i]);
    }
};
const Modeled& was() {
    static const Modeled joints;
    return joints;
}

} // namespace

const Transform& Body::modeledJoint(u32 which) { return was().joints[which]; }

// A smooth line through points, which never goes beyond them where they rise or fall (Fritsch and Carlson)
void Body::draw(Table& table, f32 from, f32 to, Span<const Point> points) {
    constexpr u32 kMost = 24;
    const u32 n = min(static_cast<u32>(points.size()), kMost);
    f32 slope[kMost], rises[kMost];
    for (u32 i = 0; i + 1 < n; ++i) rises[i] = (points[i + 1].y - points[i].y) / max(points[i + 1].x - points[i].x, 1e-4f);
    for (u32 i = 0; i < n; ++i) {
        const f32 a = i > 0 ? rises[i - 1] : rises[0], b = i + 1 < n ? rises[i] : rises[n - 2];
        slope[i] = i == 0 || i + 1 == n ? (i == 0 ? b : a) : a * b <= 0.0f ? 0.0f : 2.0f * a * b / (a + b);
    }
    table.from = from, table.scale = static_cast<f32>(kSteps) / (to - from);
    u32 k = 0;
    for (u32 i = 0; i <= kSteps; ++i) {
        const f32 x = from + (to - from) * static_cast<f32>(i) / static_cast<f32>(kSteps);
        while (k + 2 < n && x > points[k + 1].x) ++k;
        const Point &a = points[k], &b = points[k + 1];
        if (x <= points[0].x) table.values[i] = points[0].y + slope[0] * (x - points[0].x);
        else if (x >= points[n - 1].x) table.values[i] = points[n - 1].y + slope[n - 1] * (x - points[n - 1].x);
        else {
            const f32 w = b.x - a.x, t = (x - a.x) / w, t2 = t * t, t3 = t2 * t;
            table.values[i] = a.y * (2 * t3 - 3 * t2 + 1) + b.y * (3 * t2 - 2 * t3) + slope[k] * w * (t3 - 2 * t2 + t) + slope[k + 1] * w * (t3 - t2);
        }
    }
}

Body::Body(const custom::Traits& traits) {
    const Frame f = frameOf(traits);
    m_female = traits.female();
    built = f.built, carriage = f.carriage;
    size = traits.number("body.height") * 0.01f / kPeople;
    if (size <= 0.01f) size = 1.0f;
    m_fat = f.fat, m_muscle = f.muscle, m_side = f.side;
    for (u32 i = 0; i < static_cast<u32>(Region::Count); ++i) m_definition[i] = f.definition[i], m_cut[i] = f.definition[i] - (m_female ? 0.15f : 0.3f);

    // All of it as large as the modeled body, whose head ends at 1.8 m: the size of the person makes the rest
    const f32 heel = lerp(kAnkleHeight, kAnimalHeel, built.animal) * built.foot;
    const f32 legs = lerp(kThigh, -kAnimalThigh.y, built.animal) * built.thigh + lerp(kLeg - kThigh, -kAnimalShin.y, built.animal) * built.shin;
    const f32 tall = heel + legs + (0.04f + 0.53f) * built.torso + 0.09f * built.neck + (kSkull + f.crown) * built.head;
    const f32 s = m_scale = kPeople / tall;
    f32* const all[] = {&built.torso, &built.neck, &built.upperArm, &built.forearm, &built.thigh, &built.shin, &built.foot, &built.shoulders, &built.hips, &built.lowered, &built.head, &built.hand, &built.chest, &built.waist, &built.arm, &built.leg};
    for (f32* const part : all) *part *= s;
    m_head = built.head, m_hand = built.hand, m_foot = built.foot;
    m_shoulders = 0.185f * (built.shoulders - f.chest.wide * s), m_lowered = built.lowered;

    const animation::Skeleton skeleton = makeHumanSkeleton(built);
    for (u32 i = 0; i < kJointCount; ++i) m_now[i] = inverse(Transform::fromMat4(skeleton.inverseBind[i]));

    // --- Legs, from the hip down
    const f32 thigh = 0.42f * built.thigh, shin = 0.415f * built.shin, foot = built.foot;
    const f32 hip = f.hips.wide * s, hipFront = f.hips.front * s, hipBack = f.hips.back * s;
    const f32 t = f.thigh * s, k = f.knee * s, c = f.calf * s, a = f.ankle * s;
    if (built.animal > 0.0f) draw(m_legAlong, -0.2f, 1.0f, {{{-0.2f, -0.2f * built.torso}, {0.0f, 0.0f}, {kThigh, length(skeleton.rest[kKneeR].translation)}, {kLeg, length(skeleton.rest[kKneeR].translation) + length(skeleton.rest[kAnkleR].translation)}, {kSole, length(skeleton.rest[kKneeR].translation) + length(skeleton.rest[kAnkleR].translation) + 0.085f * foot}}});
    else draw(m_legAlong, -0.2f, 1.0f, {{{-0.2f, -0.2f * built.torso}, {0.0f, 0.0f}, {kThigh, thigh}, {kLeg, thigh + shin}, {kSole, thigh + shin + 0.085f * foot}}});
    // Where the leg begins it is as broad as the hips are there
    const f32 top = clamp((0.165f * hip - 0.095f * built.hips) / 0.07f, 0.45f * t, 1.6f * t);
    draw(m_legWide, -0.1f, 0.95f, {{{-0.1f, top}, {0.0f, top}, {0.13f, t}, {0.30f, lerp(t, k, 0.35f)}, {kThigh, k}, {0.54f, c}, {0.66f, lerp(c, a, 0.6f)}, {0.75f, a}, {0.905f, foot}, {0.95f, foot}}});
    draw(m_legFront, -0.1f, 0.95f, {{{-0.1f, hipFront}, {0.0f, lerp(hipFront, t, 0.5f)}, {0.13f, t}, {0.30f, lerp(t, k, 0.35f)}, {kThigh, k}, {0.54f, lerp(c, k, 0.4f)}, {0.66f, lerp(c, a, 0.6f)}, {0.75f, a}, {0.905f, foot}, {0.95f, foot}}});
    draw(m_legBack, -0.1f, 0.95f, {{{-0.1f, hipBack}, {0.0f, lerp(hipBack, t, 0.3f)}, {0.13f, t}, {0.30f, lerp(t, k, 0.35f)}, {kThigh, k}, {0.54f, c}, {0.66f, lerp(c, a, 0.6f)}, {0.75f, a}, {0.905f, foot}, {0.95f, foot}}});
    draw(m_legRadius, -0.1f, 0.95f, {{{-0.1f, 0.10f}, {0.0f, 0.093f}, {0.13f, 0.082f}, {0.30f, 0.066f}, {kThigh, 0.054f}, {0.53f, 0.055f}, {0.65f, 0.042f}, {0.73f, 0.034f}, {0.80f, 0.034f}, {0.86f, 0.05f}, {0.95f, 0.05f}}});

    // --- The trunk, from the ground up. Below the hips it is what cloth there does, which hangs around both legs
    const Vec3 hipsAt = m_now[kHips].translation, spineAt = m_now[kSpine].translation, chestAt = m_now[kChest].translation, neckAt = m_now[kNeck].translation, headAt = m_now[kHead].translation;
    const f32 legTop = m_now[kThighR].translation.y, kneeAt = m_now[kKneeR].translation.y, ankleAt = m_now[kAnkleR].translation.y;
    const f32 modeledKnee = was().joints[kKneeR].translation.y, modeledAnkle = was().joints[kAnkleR].translation.y;
    draw(m_up, -0.1f, 2.1f, {{{-0.1f, -0.1f * foot}, {0.0f, 0.0f}, {modeledAnkle, ankleAt}, {modeledKnee, kneeAt}, {0.92f, legTop}, {0.96f, hipsAt.y}, {1.08f, spineAt.y}, {1.26f, chestAt.y}, {1.49f, neckAt.y}, {1.58f, headAt.y}, {1.80f, headAt.y + 0.22f * m_head}, {2.1f, headAt.y + 0.52f * m_head}}});
    const f32 waist = f.waist.wide * s, chest = f.chest.wide * s, neck = f.neck * s;
    const auto spread = [&](f32 y, f32 girth, f32 modeledGirth) { // of what hangs around two legs
        const f32 down = clamp((0.92f - y) / (0.92f - modeledAnkle), 0.0f, 1.0f), from = 0.095f + 0.1f * down;
        return (0.095f * built.hips + 0.1f * down * built.thigh + modeledGirth * girth) / (from + modeledGirth);
    };
    draw(m_wide, 0.0f, 2.1f, {{{0.0f, spread(0.0f, foot, 0.05f)}, {0.12f, spread(0.12f, a, 0.04f)}, {0.33f, spread(0.33f, c, 0.055f)}, {0.5f, spread(0.5f, k, 0.055f)}, {0.76f, spread(0.76f, t, 0.085f)}, {0.90f, hip}, {0.98f, hip}, {1.11f, waist}, {1.18f, lerp(waist, chest, 0.4f)}, {1.32f, chest}, {1.42f, chest}, {1.50f, neck}, {1.58f, lerp(neck, m_head, 0.4f)}, {1.66f, m_head}, {2.1f, m_head}}});
    const auto depth = [&](Table& table, f32 hipDeep, f32 waistDeep, f32 chestDeep) {
        draw(table, 0.0f, 2.1f, {{{0.0f, foot}, {0.12f, a}, {0.33f, c}, {0.5f, k}, {0.76f, t}, {0.90f, hipDeep}, {0.98f, hipDeep}, {1.11f, waistDeep}, {1.18f, lerp(waistDeep, chestDeep, 0.4f)}, {1.32f, chestDeep}, {1.40f, chestDeep}, {1.50f, neck}, {1.58f, lerp(neck, m_head, 0.4f)}, {1.66f, m_head}, {2.1f, m_head}}});
    };
    depth(m_front, hipFront, f.waist.front * s, f.chest.front * s), depth(m_back, hipBack, f.waist.back * s, f.chest.back * s);
    draw(m_halfWide, 0.0f, 2.1f, {{{0.0f, 0.25f}, {0.5f, 0.21f}, {0.76f, 0.195f}, {0.94f, 0.18f}, {1.11f, 0.145f}, {1.3f, 0.175f}, {1.42f, 0.2f}, {1.48f, 0.1f}, {1.53f, 0.062f}, {1.6f, 0.09f}, {2.1f, 0.12f}}});
    draw(m_halfDeep, 0.0f, 2.1f, {{{0.0f, 0.15f}, {0.5f, 0.09f}, {0.76f, 0.11f}, {0.94f, 0.125f}, {1.11f, 0.105f}, {1.3f, 0.128f}, {1.42f, 0.095f}, {1.5f, 0.07f}, {1.58f, 0.085f}, {1.7f, 0.12f}, {2.1f, 0.13f}}});
    draw(m_middle, 0.0f, 2.1f, {{{0.0f, 0.0f}, {1.3f, 0.0f}, {1.44f, 0.025f}, {1.52f, 0.022f}, {1.62f, 0.0f}, {2.1f, 0.0f}}});

    // --- Arms, from the shoulder down
    const f32 upper = 0.285f * built.upperArm, fore = 0.255f * built.forearm;
    draw(m_armAlong, -0.12f, 0.8f, {{{-0.12f, -0.12f * f.shoulder * s}, {0.0f, 0.0f}, {kUpperArm, upper}, {kArm, upper + fore}, {kKnuckles, upper + fore + 0.085f * m_hand}, {0.76f, upper + fore + (0.085f + 0.135f * f.finger) * m_hand}}});
    const f32 arm = f.upperArm * s, forearm = f.forearm * s, wrist = f.wrist * s, elbow = 0.5f * (min(arm, forearm) + max(wrist, 0.5f * (arm + forearm))) * 0.98f;
    draw(m_armGirth, -0.12f, 0.8f, {{{-0.12f, f.shoulder * s}, {0.0f, f.shoulder * s}, {0.14f, arm}, {kUpperArm, elbow}, {0.36f, forearm}, {0.50f, wrist}, {0.55f, wrist}, {0.59f, m_hand}, {0.8f, m_hand}}});
    draw(m_armRadius, -0.12f, 0.8f, {{{-0.12f, 0.06f}, {0.0f, 0.058f}, {0.14f, 0.049f}, {kUpperArm, 0.038f}, {0.35f, 0.041f}, {0.44f, 0.032f}, {0.51f, 0.025f}, {0.60f, 0.03f}, {0.8f, 0.03f}}});

    m_even = built.animal > 0.0f ? 0.0f : 0.55f * smoothstep(0.85f, 0.45f, built.shin / max(c, 0.1f));
    // (A neck is smooth: one soft line down to the collarbone. More of it only on the very lean, the strong and the old)
    m_bones = (m_female ? 0.33f : 0.50f) * (1.0f + 0.6f * above(-m_fat - 0.3f) + 0.5f * above(f.definition[static_cast<u32>(Region::Chest)] - 0.35f)) * clamp(0.85f + 0.5f * f.definition[static_cast<u32>(Region::Chest)] - 0.55f * above(m_fat) + 0.35f * above(-m_fat) + 0.25f * traits.aged(), 0.12f, 1.5f) * square(clamp(built.neck / s + 0.12f, 0.5f, 1.0f)) / sqrt(max(f.upperArm, 1.0f)); // on short necks they lie close together, and under heavy shoulders deep
    m_bust = f.bust * s, m_pecs = f.pecs * s, m_belly = f.belly * s, m_flanks = f.flanks * s, m_seat = f.seat * s, m_traps = f.traps * s, m_lats = f.lats * s;
    m_delts = f.delts * s, m_biceps = f.biceps * s, m_triceps = f.triceps * s, m_brachs = f.brachs * s, m_quads = f.quads * s, m_hams = f.hams * s, m_calves = f.calves * s;
}

// What has no arms and legs: everything between the shoulders and the ground, and the neck
Vec3 Body::trunk(Vec3 p, bool relief) const {
    const f32 y = p.y, ax = abs(p.x), side = sideOf(p.x), z0 = m_middle.at(y), z = p.z - z0;
    const f32 w = m_halfWide.at(y), d = m_halfDeep.at(y);
    // What is far out keeps its distance instead of growing with the body
    const f32 far = sqrt(square(p.x / w) + square(z / d)), near = 1.0f / max(far / 1.25f, 1.0f);
    const f32 larger = 1.0f + m_side * side * 0.04f * smoothstep(0.0f, 0.1f, ax);
    const f32 frontal = 0.5f - 0.5f * z / sqrt(z * z + 0.0009f), deep = lerp(m_back.at(y), m_front.at(y), frontal);
    Vec3 q{p.x * (1.0f + (m_wide.at(y) * larger - 1.0f) * near), m_up.at(y), z0 * m_scale + z * (1.0f + (deep - 1.0f) * near)};
    // Which way it is from the middle: 1 before, -1 behind
    const f32 r = sqrt(p.x * p.x * 0.64f + z * z) + 1e-4f, ahead = -z / r, front = above(ahead), back = above(-ahead), aside = ax * 0.8f / r;

    // Shoulders farther out or higher than the chest alone has them
    const f32 high = smoothstep(1.2f, 1.41f, y) * (1.0f - smoothstep(1.47f, 1.6f, y)), out = smoothstep(0.02f, 0.185f, ax);
    q.x += side * m_shoulders * out * high;
    q.y -= m_lowered * smoothstep(0.05f, 0.185f, ax) * high - m_side * side * 0.014f * out * high;

    if (const f32 chest = m_bust * (1.0f + m_side * side * 0.15f); chest != 0.0f && y > 1.1f && y < 1.5f) {
        const f32 up = y - 1.318f, much = chest * bump((ax - 0.07f) / 0.066f) * bump(up / (up < 0.0f ? 0.05f : 0.07f)) * smoothstep(0.0f, 0.5f, front);
        q.z -= much, q.x += side * much * 0.2f * smoothstep(0.03f, 0.1f, ax), q.y -= above(much) * 0.22f;
    }
    if (m_pecs != 0.0f) q.z -= m_pecs * bump((ax - 0.08f) / 0.07f) * bump((y - 1.35f) / 0.055f) * smoothstep(0.0f, 0.5f, front);
    if (m_traps != 0.0f) {
        const f32 much = m_traps * bump((y - 1.475f) / 0.055f) * bump((ax - 0.075f) / 0.05f);
        q.y += much * 0.8f, q.z += much * 0.5f, q.x += side * much * 0.4f;
    }
    if (m_lats != 0.0f) q.x += side * m_lats * bump((y - 1.285f) / 0.09f) * aside * smoothstep(-0.9f, -0.1f, -ahead) , q.z += 0.4f * m_lats * bump((y - 1.32f) / 0.1f) * back;

    if (relief && m_bones > 0.0f && y > 1.38f && y < 1.62f) {
        // How far a point is from the line between two, in the front view and a little in depth
        const auto along = [&](Vec3 from, Vec3 to, f32 thick, f32 begins, f32 ends) {
            const Vec3 at{ax, y, p.z}, way = to - from;
            const f32 t = dot(at - from, way) / dot(way, way), off = length((at - from - way * saturate(t)) * Vec3{1, 1, 0.45f});
            return bump(off / thick) * smoothstep(begins - 0.12f, begins + 0.06f, t) * (1.0f - smoothstep(ends - 0.06f, ends + 0.12f, t));
        };
        const f32 before = smoothstep(0.05f, 0.35f, front), lower = m_female ? 0.004f : 0.0f;
        f32 outward = 0.0f, upward = 0.0f;
        // Collarbones, curved a little: from beside the pit of the neck to the shoulders; hollow above and below them
        const f32 bow = 0.007f * sin(clamp((ax - 0.02f) / 0.13f, 0.0f, 1.0f) * kTwoPi), bone = 1.449f - lower + 0.13f * max(ax - 0.02f, 0.0f) + bow, over = y - bone;
        const f32 reaches = smoothstep(0.012f, 0.03f, ax) * (1.0f - smoothstep(0.135f, 0.165f, ax));
        const f32 ridge = bump(over / 0.0095f) * reaches * before;
        outward += 0.0085f * ridge, upward += 0.003f * ridge;
        outward -= 0.0105f * bump((over - 0.024f) / 0.013f) * bump((ax - 0.072f) / 0.032f) * before + 0.0045f * bump((over + 0.022f) / 0.012f) * bump((ax - 0.10f) / 0.04f) * before;
        // The pit between them, and the two muscles that run from there to behind the ears, with the windpipe in the middle
        outward -= 0.0095f * bump(ax / 0.011f) * bump((y - 1.457f + lower) / 0.013f) * before;
        outward += 0.0065f * along({0.013f, 1.456f - lower, -0.050f}, {0.050f, 1.590f, 0.012f}, 0.0095f, 0.02f, 0.95f);
        if (!m_female) outward += 0.0030f * bump(ax / 0.009f) * smoothstep(1.47f, 1.50f, y) * (1.0f - smoothstep(1.54f, 1.57f, y)) * before;
        const Vec3 way = normalize(Vec3{p.x * 0.6f, 0.02f, z});
        q += way * (outward * m_bones * m_scale), q.y += upward * m_bones * m_scale;
    }
    if (relief && y > 0.9f && y < 1.5f) {
        const f32 chest = m_cut[static_cast<u32>(Region::Chest)], belly = m_cut[static_cast<u32>(Region::Belly)], behind = m_cut[static_cast<u32>(Region::Back)];
        const f32 before = smoothstep(0.35f, 0.7f, front), after = smoothstep(0.35f, 0.7f, back);
        f32 inward = 0.0f;
        if (before > 0.0f) {
            if (!m_female) {
                const f32 under = 1.285f + 0.10f * square(ax - 0.06f) * 20.0f; // below the chest muscles
                inward += chest * (0.012f * bump((y - under) / 0.013f) * smoothstep(0.0f, 0.03f, ax) * (1.0f - smoothstep(0.13f, 0.17f, ax)) + 0.010f * bump(ax / 0.012f) * smoothstep(1.27f, 1.30f, y) * (1.0f - smoothstep(1.41f, 1.45f, y)));
                inward -= chest * 0.007f * bump((ax - 0.08f) / 0.05f) * bump((y - 1.33f) / 0.035f);
            }
            const f32 flat = 1.0f - smoothstep(0.055f, 0.085f, ax), low = smoothstep(0.93f, 0.98f, y), top = 1.0f - smoothstep(1.24f, 1.28f, y);
            inward += belly * low * top * (0.0085f * bump(ax / 0.011f) + 0.0095f * bump((ax - 0.068f) / 0.013f)); // the line in the middle, and those beside it
            static constexpr f32 kRows[] = {1.105f, 1.165f, 1.222f}, kRibs[] = {1.19f, 1.225f, 1.26f};
            for (const f32 row : kRows) inward += belly * 0.0085f * bump((y - row - 0.05f * (ax - 0.03f)) / 0.0095f) * flat;
            inward -= belly * low * top * flat * 0.0045f * smoothstep(0.012f, 0.03f, ax);
            for (const f32 rib : kRibs) inward += belly * 0.008f * bump((y - rib + 0.35f * (ax - 0.12f)) / 0.008f) * bump((ax - 0.13f) / 0.025f); // toward the ribs
        }
        if (after > 0.0f) {
            inward += behind * (0.012f * bump(ax / 0.013f) * smoothstep(0.95f, 1.02f, y) * (1.0f - smoothstep(1.40f, 1.46f, y)) - 0.007f * bump((ax - 0.036f) / 0.018f) * smoothstep(0.96f, 1.03f, y) * (1.0f - smoothstep(1.2f, 1.3f, y)));
            inward += behind * (0.011f * bump((ax - 0.055f - 0.25f * (y - 1.33f)) / 0.012f) * bump((y - 1.33f) / 0.06f) + 0.010f * bump((y - 1.245f - 0.5f * (ax - 0.09f)) / 0.012f) * bump((ax - 0.095f) / 0.035f));
        }
        const f32 much = inward * m_scale / r;
        q.x -= p.x * 0.8f * much * max(before, after), q.z -= z * much * max(before, after);
    }
    return q;
}

// What hangs on the hips, which trunk and legs share: a belly, the flanks and the seat
Vec3 Body::soft(Vec3 p) const {
    Vec3 q{};
    const f32 y = p.y, ax = abs(p.x), side = sideOf(p.x);
    if (y < 0.7f || y > 1.5f) return q;
    const f32 r = sqrt(p.x * p.x * 0.64f + p.z * p.z) + 1e-4f, front = above(-p.z / r), back = above(p.z / r), aside = ax * 0.8f / r;
    if (m_belly != 0.0f) {
        const f32 at = (y - 1.06f) / (y < 1.06f ? 0.105f : 0.15f), much = m_belly * bump(at);
        q.z -= much * front * sqrt(front), q.x += side * much * 0.35f * aside, q.y -= above(m_belly) * 0.18f * bump((y - 1.02f) / 0.08f) * front;
    }
    if (m_flanks != 0.0f) q.x += side * m_flanks * bump((y - 1.03f) / 0.07f) * aside, q.z += m_flanks * 0.5f * bump((y - 1.03f) / 0.07f) * back;
    if (m_seat != 0.0f) {
        const f32 much = m_seat * (1.0f + m_side * side * 0.1f) * bump((ax - 0.075f) / 0.08f) * bump((y - 0.925f) / 0.08f) * smoothstep(0.0f, 0.5f, back);
        q.z += much, q.x += side * much * 0.25f * smoothstep(0.04f, 0.13f, ax);
    }
    return q;
}

Vec3 Body::arm(Vec3 p, u32 side, bool relief) const {
    const u32 joint = side ? kShoulderR : kShoulderL;
    const Vec3 q = was().back[joint].transformPoint(p);
    const f32 out = side ? 1.0f : -1.0f, u = -q.y, r = sqrt(q.x * q.x + q.z * q.z) + 1e-5f, larger = 1.0f + m_side * out * 0.13f;
    const f32 x = out * q.x / r, front = above(-q.z / r), back = above(q.z / r), outer = above(x), inner = above(-x);
    // How far out it comes, whatever the way
    f32 swells = m_delts * bump((u - 0.025f) / 0.075f) * (0.35f + 0.65f * outer) * smoothstep(-0.09f, 0.0f, u);
    swells += m_biceps * bump((u - 0.165f) / 0.062f) * front + m_triceps * bump((u - 0.135f) / 0.075f) * back;
    swells += m_brachs * bump((u - 0.35f) / 0.055f) * (0.4f + 0.6f * outer);
    swells *= larger;
    if (relief && u > 0.0f && u < 0.52f) {
        const f32 cut = m_cut[static_cast<u32>(Region::Arms)] * m_scale;
        f32 inward = 0.0095f * bump((u - 0.088f - 0.05f * outer) / 0.012f) * (outer + 0.5f * front); // below the shoulder
        inward += 0.0085f * (bump(square(front) / 0.16f) * (outer + inner)) * smoothstep(0.1f, 0.14f, u) * (1.0f - smoothstep(0.23f, 0.27f, u)); // between the two of the upper arm
        inward -= 0.006f * front * bump((u - 0.17f) / 0.045f) + 0.005f * back * bump((u - 0.12f) / 0.05f);
        inward += 0.006f * bump((front - 0.55f) / 0.22f) * smoothstep(0.3f, 0.33f, u) * (1.0f - smoothstep(0.42f, 0.47f, u)); // along the forearm
        swells -= cut * inward;
    }
    const f32 wide = thickened(r, m_armRadius.at(u), m_armGirth.at(u) * larger, u < kUpperArm ? built.upperArm : built.forearm, smoothstep(0.51f, 0.57f, u)) + swells;
    return m_now[joint].transformPoint({q.x / r * wide, -m_armAlong.at(u), q.z / r * wide});
}

Vec3 Body::leg(Vec3 p, u32 side, bool relief) const {
    const u32 joint = side ? kThighR : kThighL;
    const Vec3 q = was().back[joint].transformPoint(p);
    const f32 out = side ? 1.0f : -1.0f, v = -q.y, r = sqrt(q.x * q.x + q.z * q.z) + 1e-5f, x = out * q.x / r;
    const f32 outer = above(x), inner = above(-x), front = above(-q.z / r), back = above(q.z / r);
    const f32 larger = 1.0f + m_side * out * 0.09f;
    const f32 frontal = 0.5f - 0.5f * q.z / sqrt(q.z * q.z + 0.0009f), deep = lerp(m_legBack.at(v), m_legFront.at(v), frontal), mean = m_legRadius.at(v);
    f32 far = thickened(r, mean, lerp(deep, m_legWide.at(v), x * x) * larger, v < kThigh ? built.thigh : built.shin, smoothstep(0.80f, 0.86f, v));
    // A calf on a short shin would be a ball below the knee: there the leg goes down more evenly
    if (m_even > 0.0f) far += m_even * m_legWide.at(v) * (lerp(0.055f, 0.035f, (v - kThigh) / 0.32f) - mean) * smoothstep(kThigh, 0.48f, v) * (1.0f - smoothstep(0.70f, 0.76f, v));
    // Inside there is the other leg: a thigh grows to the middle and no farther
    if (inner > 0.0f && v < 0.8f) {
        const f32 most = (0.095f * built.hips + 0.1f * above(m_legAlong.at(v))) * 0.97f, over = above(far - 0.8f * most);
        far -= inner * (over - over / (1.0f + over / (0.2f * most))) * (1.0f - smoothstep(0.6f, 0.78f, v));
    }
    f32 swells = m_quads * bump((v - 0.19f) / 0.11f) * (front + 0.55f * outer) + m_hams * bump((v - 0.2f) / 0.1f) * back + m_calves * bump((v - 0.53f) / 0.075f) * (back + 0.45f * (outer + inner));
    if (relief && v > 0.02f && v < 0.8f) {
        const f32 cut = m_cut[static_cast<u32>(Region::Legs)] * m_scale;
        f32 inward = 0.0095f * bump((outer - 0.8f) / 0.16f) * bump((v - 0.2f) / 0.13f); // the side of the thigh
        inward += 0.0095f * bump((front - 0.93f) / 0.1f) * bump((v - 0.3f) / 0.05f); // above the knee, between those that swell on both sides
        inward -= 0.0075f * front * (bump((x + 0.55f) / 0.3f) * bump((v - 0.355f) / 0.035f) + bump((x - 0.5f) / 0.3f) * bump((v - 0.33f) / 0.045f));
        inward += 0.010f * bump(x / 0.16f) * back * smoothstep(0.47f, 0.51f, v) * (1.0f - smoothstep(0.58f, 0.63f, v)) + 0.009f * back * bump((v - 0.615f) / 0.014f); // the two of the calf, and where they end
        inward -= 0.003f * back * bump((v - 0.53f) / 0.05f) * bump((abs(x) - 0.5f) / 0.3f);
        inward += 0.004f * bump((front - 0.75f) / 0.12f) * outer * bump((v - 0.55f) / 0.08f); // beside the shin
        swells -= cut * inward;
    }
    const f32 along = m_legAlong.at(v);
    const Vec3 body{q.x / r * (far + swells), 0.0f, q.z / r * (far + swells)};
    if (built.animal <= 0.0f) return m_now[joint].transformPoint({body.x, -along, body.z});

    if (hangs) {
        // To the ground as far as the modeled leg goes, pushed out by the knee in front and the heel behind
        const f32 tall = m_now[kThighR].translation.y, down = v * tall / 0.92f, knees = above(-kAnimalThigh.y * built.thigh * 0.95f), t = saturate(down / max(knees, 0.05f)), heel = smoothstep(0.9f * knees, 1.7f * knees, down);
        const f32 push = front * 0.9f * kAnimalThigh.z * built.thigh * smoothstep(0.1f, 1.0f, t) + back * 0.085f * built.shin * heel;
        return m_now[joint].transformPoint({body.x, -down, body.z + push});
    }

    // Legs of animals: the same slices, along a bent line. What was above the heel stands behind the toes now
    const u32 knee = joint + 1, ankle = joint + 2;
    const Vec3 a{}, b = m_now[joint].rotation.rotate({0, 0, 0}) + (inverse(m_now[joint]) * m_now[knee]).translation, c = (inverse(m_now[joint]) * m_now[ankle]).translation;
    const Vec3 down1 = normalize(b - a), down2 = normalize(c - b);
    const f32 bends = smoothstep(kThigh - 0.07f, kThigh + 0.07f, v);
    const auto slice = [&](Vec3 from, Vec3 down, f32 far) { return from + down * far + Vec3{body.x, 0, 0} + Vec3{0, down.z, -down.y} * body.z; };
    const Vec3 upper = slice(a, down1, along), lower = slice(b, down2, along - length(b));
    Vec3 there = lerp(upper, lower, bends);
    if (v > kLeg - 0.1f) {
        // The foot: from the heel, which is high, to the ball, which stands; and the toes ahead of it
        const f32 s = -q.z, h = kSole - v, f = m_foot, thick = lerp(0.055f, 0.02f, saturate(s / 0.1f));
        const Vec3 heel = c + Vec3{0, 0.012f * f, 0}, ball = c + kAnimalFoot * f, way = normalize(ball - heel), over = Vec3{0, way.z, -way.y};
        const f32 t = (s + 0.035f) / 0.135f;
        const Vec3 stands = heel + way * (t * length(ball - heel)) - over * ((h - thick) * f * 1.05f) + Vec3{q.x * f, 0, 0};
        const Vec3 lies = ball + Vec3{q.x * f, (h - 0.025f) * f * 1.1f, -(s - 0.1f) * f * 1.15f};
        const Vec3 foot = lerp(stands, lies, smoothstep(0.75f, 1.1f, t));
        there = lerp(there, foot, smoothstep(kLeg - 0.045f, kLeg + 0.005f, v + 0.25f * above(abs(s - 0.0f) - 0.04f)));
    }
    return m_now[joint].transformPoint(there);
}

Vec3 Body::skull(Vec3 p) const { return m_now[kHead].translation + (p - was().joints[kHead].translation) * m_head; }

Vec3 Body::blended(Vec3 p, const f32 (&share)[6], bool relief) const {
    Vec3 q{};
    if (share[0] > 0.0f) q += trunk(p, relief) * share[0];
    if (share[1] > 0.0f) q += arm(p, 0, relief) * share[1];
    if (share[2] > 0.0f) q += arm(p, 1, relief) * share[2];
    if (share[3] > 0.0f) q += leg(p, 0, relief) * share[3];
    if (share[4] > 0.0f) q += leg(p, 1, relief) * share[4];
    if (share[5] > 0.0f) q += skull(p) * share[5];
    if (const f32 low = share[0] + share[3] + share[4]; low > 0.0f) q += soft(p) * low;
    return q;
}

namespace {
constexpr u32 kGroup[kJointCount] = {0, 0, 0, 0, 5, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4};
}

Vec3 Body::at(Vec3 p, const geometry::JointIndices& joints, const Vec4& weights) const {
    f32 share[6] = {}, sum = 0.0f;
    for (u32 k = 0; k < 4; ++k) share[kGroup[min(static_cast<u32>(joints.index[k]), static_cast<u32>(kJointCount) - 1)]] += weights[k], sum += weights[k];
    if (sum <= 0.0f) return trunk(p, false);
    for (f32& one : share) one /= sum;
    return blended(p, share, false);
}
Vec3 Body::at(Vec3 p, u32 joint) const {
    f32 share[6] = {};
    share[kGroup[min(joint, static_cast<u32>(kJointCount) - 1)]] = 1.0f;
    return blended(p, share, false);
}
Transform Body::frame(Vec3 p, Vec3 normal, u32 joint) const {
    constexpr f32 kStep = 0.004f;
    const Vec3 aside = normalize(cross(normal, abs(normal.y) < 0.8f ? Vec3{0, 1, 0} : Vec3{0, 0, 1})), along = cross(aside, normal), from = at(p, joint);
    const Vec3 a = at(p + aside * kStep, joint) - from, b = at(p + along * kStep, joint) - from, up = normalize(cross(b, a)), x = normalize(a - up * dot(a, up));
    return {from, Quat::fromMat3(Mat3::fromColumns(x, dot(up, up) > 0.5f ? up : normal, cross(x, up))), Vec3{sqrt(length(a) * length(b)) / kStep}};
}

// Cloth that lies under something else lies close to the body there: trousers under skirts and plates, sleeves under bracers
Vec3 Body::squeezed(Vec3 p, u32 group, u32 under) const {
    const bool leg = group >= 3;
    // The seat of trousers comes out through a tunic when somebody climbs or strides
    if (under & UnderSkirt && p.z > 0.0f && (leg || group == 0)) p.z *= 1.0f - 0.26f * smoothstep(hem + 0.03f, hem + 0.11f, p.y) * (1.0f - smoothstep(0.98f, 1.05f, p.y));
    if (group == 0) { // trousers at the hips
        if (!(under & UnderSkirt) || p.y > 1.1f) return p;
        const f32 far = sqrt(square(p.x / 0.166f) + square(p.z / 0.118f)), most = 0.98f;
        const f32 by = far > most ? lerp(1.0f, most / far, 0.8f) : 1.0f;
        return {p.x * by, p.y, p.z * by};
    }
    const u32 joint = group == 1 ? kShoulderL : group == 2 ? kShoulderR : group == 3 ? kThighL : kThighR;
    const Vec3 q = was().back[joint].transformPoint(p);
    const f32 along = -q.y, r = sqrt(q.x * q.x + q.z * q.z) + 1e-5f, mean = leg ? m_legRadius.at(along) : m_armRadius.at(along);
    f32 tight = 0.0f;
    if (leg && under & UnderSkirt) tight = 1.0f - smoothstep(max(0.10f, 0.94f - hem), max(0.24f, 1.01f - hem), along);
    if (leg && under & UnderPlates) tight = 1.0f;
    if (!leg && under & UnderBracers) tight = smoothstep(0.26f, 0.32f, along) * (1.0f - smoothstep(0.48f, 0.52f, along));
    if (!leg && under & UnderCuffs) tight = max(tight, smoothstep(0.36f, 0.42f, along));
    const bool plated = leg && under & (UnderPlates | UnderSkirt); // steel does not give way where trousers bag at the knee, nor does a hem when a thigh is lifted
    const f32 most = plated ? mean * 1.02f + 0.001f : mean * 1.12f + 0.004f;
    if (tight <= 0.0f || r <= most) return p;
    const f32 by = lerp(1.0f, (most + (r - most) * (plated ? 0.04f : 0.15f)) / r, tight);
    return was().joints[joint].transformPoint({q.x * by, q.y, q.z * by});
}

void Body::shape(geometry::Mesh& mesh, Span<const u32> rootOf, bool relief, bool solid, u32 under) const {
    const u32 count = mesh.positions.size();
    if (mesh.joints.size() != count || mesh.weights.size() != count) return;
    const Array<Vec3> before = mesh.positions;

    // Buckles, rivets and buttons stay what they are: small pieces that hang together move as one
    Array<u32> piece;
    if (solid) {
        piece.resize(count);
        for (u32 i = 0; i < count; ++i) piece[i] = i;
        const auto rootOfPiece = [&](u32 i) {
            while (piece[i] != i) piece[i] = piece[piece[i]], i = piece[i];
            return i;
        };
        for (u32 i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const u32 a = rootOfPiece(mesh.indices[i]), b = rootOfPiece(mesh.indices[i + 1]), c = rootOfPiece(mesh.indices[i + 2]), least = min(a, min(b, c));
            piece[a] = piece[b] = piece[c] = least;
        }
        for (u32 i = 0; i < count; ++i) piece[i] = rootOfPiece(i);
    }

    // A head that is much larger than its neck is long begins higher: it would push the neck down over its own end
    const f32 big = smoothstep(1.5f, 2.3f, m_head / max(built.neck, 0.1f));
    const auto goes = [&](u32 i, Vec3 p) {
        f32 share[6] = {}, sum = 0.0f;
        for (u32 k = 0; k < 4; ++k) {
            const u32 joint = mesh.joints[i].index[k];
            share[kGroup[joint < kJointCount ? joint : joint < rootOf.size() ? rootOf[joint] : 0]] += mesh.weights[i][k], sum += mesh.weights[i][k];
        }
        if (sum <= 0.0f) share[0] = sum = 1.0f;
        for (f32& one : share) one /= sum;
        if (under & Skin && share[1] + share[2] > 0.0f && abs(before[i].x) < 0.11f) { // and shoulders that hang pull at the trunk, but not at a neck that has no share of them
            const f32 keeps = 1.0f - smoothstep(-0.050f, -0.018f, neckLine(p));
            share[0] += (share[1] + share[2]) * (1.0f - keeps), share[1] *= keeps, share[2] *= keeps;
        }
        if (share[5] > 0.0f && under & Skin) { // where head and neck meet, two meshes must go the same way, whatever their weights are
            const f32 line = neckLine(p), of = share[5] * smoothstep(0.036f * big, 0.045f + 0.027f * big, line);
            share[0] += share[5] - of, share[5] = of;
        }
        if (under & ~Skin) {
            Vec3 close{};
            for (u32 g = 0; g < 5; ++g) {
                if (share[g] > 0.0f) close += squeezed(p, g, under) * share[g];
            }
            p = close + p * share[5];
        }
        return blended(p, share, relief);
    };
    for (u32 i = 0; i < count; ++i) mesh.positions[i] = goes(i, before[i]);

    if (solid) {
        struct Piece {
            Aabb box = Aabb::empty();
            Vec3 was{}, is{};
            f32 apart = 0.0f, now = 0.0f;
            u32 count = 0;
        };
        Array<u32> place;
        place.resize(count);
        Array<Piece> pieces;
        for (u32 i = 0; i < count; ++i) {
            if (piece[i] == i) place[i] = pieces.size(), pieces.emplace();
            Piece& p = pieces[place[piece[i]]];
            p.box.expand(before[i]), p.was += before[i], p.is += mesh.positions[i], ++p.count;
        }
        for (Piece& p : pieces) p.was = p.was / static_cast<f32>(p.count), p.is = p.is / static_cast<f32>(p.count);
        for (u32 i = 0; i < count; ++i) {
            Piece& p = pieces[place[piece[i]]];
            p.apart += length(before[i] - p.was), p.now += length(mesh.positions[i] - p.is);
        }
        for (u32 i = 0; i < count; ++i) {
            const Piece& p = pieces[place[piece[i]]];
            const Vec3 extent = p.box.max - p.box.min;
            if (max(extent.x, max(extent.y, extent.z)) > 0.05f || p.apart <= 0.0f) continue;
            // As large as before, or a little larger on somebody who is
            mesh.positions[i] = p.is + (before[i] - p.was) * lerp(1.0f, clamp(p.now / p.apart, 0.6f, 1.6f), 0.6f);
        }
    }

    // Normals: how the surface around each point has been turned and stretched, from the edges that meet there
    if (mesh.normals.size() != count) return;
    struct Around {
        Vec3 along{}, across{};    // sums of edges as they are now, by where they went before
        f32 aa = 0.0f, ab = 0.0f, bb = 0.0f;
        f32 ac = 0.0f, bc = 0.0f;  // and how it rose over the plane of the old normal
    };
    Array<Around> around;
    around.resize(count);
    const auto basis = [](Vec3 n, Vec3& a, Vec3& b) {
        const f32 s = n.z < 0.0f ? -1.0f : 1.0f, h = -1.0f / (s + n.z), g = n.x * n.y * h;
        a = {1.0f + s * n.x * n.x * h, s * g, -s * n.x}, b = {g, s + n.y * n.y * h, -n.y};
    };
    Array<Vec3> firsts, seconds;
    firsts.resize(count), seconds.resize(count);
    for (u32 i = 0; i < count; ++i) basis(mesh.normals[i], firsts[i], seconds[i]);
    const auto meet = [&](u32 i, u32 j) {
        const Vec3 old = before[j] - before[i], now = mesh.positions[j] - mesh.positions[i];
        const f32 a = dot(old, firsts[i]), b = dot(old, seconds[i]), weight = 1.0f / (dot(old, old) + 1e-7f);
        Around& at = around[i];
        at.along += now * (a * weight), at.across += now * (b * weight), at.aa += a * a * weight, at.ab += a * b * weight, at.bb += b * b * weight;
        const f32 c = dot(old, mesh.normals[i]) * weight;
        at.ac += a * c, at.bc += b * c;
    };
    // Where a chart of the skin ends its points are there twice, one for each side: both go by all triangles around them
    Array<u32> same;
    if (relief) {
        u32 places = 64;
        while (places < count * 2) places *= 2;
        Array<u32> table;
        table.resize(places), same.resize(count);
        for (u32& one : table) one = 0xFFFFFFFFu;
        for (u32 i = 0; i < count; ++i) {
            u32 at = static_cast<u32>(hash64(&before[i], sizeof(Vec3), hash64(&mesh.normals[i], sizeof(Vec3)))) & (places - 1);
            while (table[at] != 0xFFFFFFFFu && !(before[table[at]] == before[i] && mesh.normals[table[at]] == mesh.normals[i])) at = (at + 1) & (places - 1);
            if (table[at] == 0xFFFFFFFFu) table[at] = i;
            same[i] = table[at];
        }
    }
    for (u32 i = 0; i + 2 < mesh.indices.size(); i += 3) {
        u32 a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
        if (relief) a = same[a], b = same[b], c = same[c];
        meet(a, b), meet(a, c), meet(b, a), meet(b, c), meet(c, a), meet(c, b);
    }
    for (u32 i = 0; i < count; ++i) {
        Around at = around[relief ? same[i] : i];
        // Head and trunk meet at the neck with other triangles each: there both ask the field as well, and the light shows no seam
        const bool neck = relief && under & Skin && before[i].y > 1.42f && before[i].y < 1.58f && abs(before[i].x) < 0.13f, alone = at.aa + at.bb <= 0.0f;
        Vec3 a{}, b{};
        f32 whole = at.aa * at.bb - at.ab * at.ab;
        bool known = !alone && whole >= 1e-3f * (at.aa + at.bb) * (at.aa + at.bb) * 0.25f; // no needle, which is nothing to go by
        if (known) a = (at.along * at.bb - at.across * at.ab) * (1.0f / whole), b = (at.across * at.aa - at.along * at.ab) * (1.0f / whole);
        if (neck || alone) { // a point without a surface, as who asks for the place of a horn has it: from the field itself
            constexpr f32 kStep = 0.002f;
            const Vec3 here = goes(i, before[i]);
            const Vec3 along = (goes(i, before[i] + firsts[i] * kStep) - here) / kStep, across = (goes(i, before[i] + seconds[i] * kStep) - here) / kStep;
            a = known ? (a + along) * 0.5f : along, b = known ? (b + across) * 0.5f : across;
            if (!known) at.ac = at.bc = at.ab = 0.0f, at.aa = at.bb = whole = 1.0f, known = true;
        }
        if (!known) continue;
        const Vec3 normal = cross(a, b);
        const f32 area = length(normal);
        if (area < 1e-6f) continue;
        // At a border there are triangles on one side only, and what they say is not what the normal was before either. So the old
        // normal turns as they do: where two parts meet both have the same one, as before
        const Vec3 is = normal * (1.0f / area), stood = mesh.normals[i], was = normalize(stood - firsts[i] * ((at.ac * at.bb - at.bc * at.ab) / whole) - seconds[i] * ((at.bc * at.aa - at.ac * at.ab) / whole));
        const Vec3 both = was + is;
        const f32 near = 1.0f + dot(was, is);
        const Vec3 n = near < 0.05f ? is : normalize(stood - both * (dot(both, stood) / near) + is * (2.0f * dot(was, stood)));
        if (mesh.tangents.size() == count) {
            const Vec4 t = mesh.tangents[i];
            const Vec3 old{t.x, t.y, t.z}, now = a * dot(old, firsts[i]) + b * dot(old, seconds[i]), flat = now - n * dot(now, n);
            if (const f32 l = length(flat); l > 1e-6f) mesh.tangents[i] = Vec4{flat * (1.0f / l), t.w};
        }
        mesh.normals[i] = n;
    }
}

// --- What the wardrobe asks -----------------------------------------------------------------------------------------------------

void bones(const custom::Traits& traits, const FolkLook& look, PersonKit& kit) {
    const Body body(traits);
    kit.look = {};
    kit.look.armor = look.garment == FolkLook::Garment::Armor, kit.look.fists = look.fists, kit.look.build = body.built.chest;
    kit.built = body.built, kit.carriage = body.carriage, kit.size = body.size;
    kit.skeleton = makeHumanSkeleton(body.built);
    Array<u32> joints;
    makeHumanBones(kit.skeleton, kit.bones, kit.restBones, joints, body.built);
    kit.binding.setup(kit.skeleton, joints.span(), kit.restBones.span());
}

namespace {
// How low what is worn around the hips goes, and whether it is long enough to swing around the legs
f32 hemOf(const Outfit& outfit, StringView& kind) {
    f32 hem = 1.0f;
    for (const Choice& worn : outfit.parts) {
        const StringView name = worn.name.view();
        if (!(worn.bits & HidesTorso) || name.startsWith("Body") || name.startsWith("Trousers")) continue;
        if (const f32 low = boundsOf(worn.kind, worn.version).min.y; low < hem) hem = low, kind = name;
    }
    return hem;
}
constexpr f32 kSwings = 0.57f;
}

void apply(const Making& making, const Part& part, geometry::Mesh& mesh) {
    Body body(making.traits);
    StringView skirt;
    body.hem = hemOf(making.outfit, skirt);
    body.hangs = body.hem < kSwings && skirt == part.kind;
    const animation::Skeleton& skeleton = making.kit.skeleton;
    Array<u32> rootOf;
    for (u32 i = 0; i < skeleton.jointCount(); ++i) {
        u32 joint = i;
        while (joint >= kJointCount && skeleton.parents[joint] >= 0) joint = static_cast<u32>(skeleton.parents[joint]);
        rootOf.push(joint < kJointCount ? joint : 0u);
    }
    const bool yoke = part.node == "Neck"; // clothes bring the skin that their collar shows
    const bool skin = yoke || (part.body && (part.kind.startsWith("Body") || part.kind.startsWith("Hands") || part.kind.startsWith("Head")));
    // Which layers lie over this one
    u32 under = part.body || yoke ? Body::Skin : 0u;
    if (!part.body && !part.head && !yoke) {
        const bool trousers = part.kind.startsWith("Trousers");
        const auto braces = [](StringView name) { return name.startsWith("Bracers") || name.startsWith("Couters") || name.startsWith("Vambraces"); };
        const bool onArm = braces(part.kind) || part.kind.startsWith("Rerebraces");
        for (const Choice& worn : making.outfit.parts) {
            const StringView name = worn.name.view();
            if (name == part.kind) continue;
            const bool arms = braces(name);
            const bool cuffs = name.endsWith("Gloves") || name.endsWith("Gauntlets");
            if (cuffs && !trousers && !onArm && !(making.outfit.bits & Wide)) under |= Body::UnderCuffs;
            if (arms && !trousers && part.kind != "Gloves") under |= Body::UnderBracers;
            if (!trousers) continue;
            if (name.startsWith("Cuisses") || name.startsWith("Poleyns") || name.startsWith("Greaves") || name.startsWith("Schynbalds")) under |= Body::UnderPlates;
            else if (!name.startsWith("Boots") && !name.startsWith("Hair") && !name.startsWith("Head") && !name.startsWith("Hands")) under |= Body::UnderSkirt;
        }
    }
    // Plates on the thighs go under a hem, and slippers leave no room for the toes
    const auto wears = [&](StringView kind) {
        for (const Choice& worn : making.outfit.parts) {
            if (worn.name.view().startsWith(kind)) return true;
        }
        return false;
    };
    const Array<Vec3> modeled = mesh.positions;
    const bool over = !part.body && !part.head && !yoke && body.hem < 0.86f && skirt == part.kind && wears("Cuisses"), slips = part.node == "BodyFeet" && wears("Slippers");
    // The neck of a head lies over that of the trunk, which goes on inside of it
    Array<f32> inside;
    const bool trunk = yoke || part.node == "BodyTorso", neck = part.body && part.kind.startsWith("Head");
    const auto collar = [&](Vec3 p) { return yoke ? 0.008f * smoothstep(0.055f, 0.085f, abs(p.x)) : 0.0f; }; // (which has fewer triangles than the shoulders below it)
    if (trunk || neck) {
        for (const Vec3 p : mesh.positions) inside.push(p.y > 1.4f && length(Vec3{p.x, 0, p.z}) < 0.12f ? trunk ? -max(0.0065f * smoothstep(-0.003f, 0.010f, neckLine(p)), collar(p)) : -0.0016f * smoothstep(-0.008f, -0.021f, neckLine(p)) : -collar(p));
    }
    body.shape(mesh, rootOf.span(), skin || part.kind == "Beast", !part.body && !part.head && !yoke, under);
    for (u32 i = 0; i < inside.size() && mesh.normals.size() == inside.size(); ++i) mesh.positions[i] += mesh.normals[i] * inside[i];
    const bool hood = part.kind.startsWith("Hood"); // over whatever is worn on broad shoulders
    for (u32 i = 0; (over || slips || hood) && i < modeled.size() && mesh.normals.size() == modeled.size(); ++i) {
        const Vec3 p = modeled[i];
        if (over) mesh.positions[i] += normalize(Vec3{p.x * 0.8f, 0, p.z} + Vec3{1e-4f, 0, 0}) * (0.022f * body.built.leg * smoothstep(0.96f, 0.86f, p.y));
        else if (slips) mesh.positions[i] -= mesh.normals[i] * (0.010f * body.feet() * smoothstep(0.075f, 0.045f, p.y));
        else mesh.positions[i].y += 0.022f * above(body.built.arm - 1.0f) * smoothstep(1.56f, 1.50f, p.y);
    }
    // Underclothes are a skin over the skin, of fewer triangles: where the body is rounder than it was they lie a little farther out
    if (part.node == "BodyTorso" && mesh.normals.size() == mesh.positions.size()) {
        Array<bool> moved;
        moved.resize(mesh.positions.size());
        for (bool& one : moved) one = false;
        for (u32 s = 1; s < mesh.submeshes.size(); ++s) {
            for (u32 i = mesh.submeshes[s].firstIndex; i < mesh.submeshes[s].firstIndex + mesh.submeshes[s].indexCount; ++i) {
                const u32 v = mesh.indices[i];
                if (!moved[v]) moved[v] = true, mesh.positions[v] += mesh.normals[v] * body.cloth();
            }
        }
    }
}

void join(Span<const Worn> skins, geometry::Mesh& whole) {
    const auto of = [&](StringView node) -> const Worn* {
        for (const Worn& one : skins) {
            if (one.node == node) return &one;
        }
        return nullptr;
    };
    const Worn* const head = of("Head");
    const Worn* const trunk = of("BodyTorso") ? of("BodyTorso") : of("Neck");
    if (!head || !trunk || whole.normals.size() != whole.positions.size()) return;
    // Where the head ends the normals are those of the trunk: that line is not seen then
    f32 top = 0.0f, low = 9.0f;
    for (u32 v = trunk->first; v < trunk->first + trunk->count; ++v) top = max(top, whole.positions[v].y);
    for (u32 v = head->first; v < head->first + head->count; ++v) low = min(low, whole.positions[v].y);
    Array<u32> near;
    for (u32 v = trunk->first; v < trunk->first + trunk->count; ++v) {
        if (whole.positions[v].y > low - 0.03f) near.push(v);
    }
    for (u32 v = head->first; v < head->first + head->count; ++v) {
        const Vec3 p = whole.positions[v];
        if (p.y > top + 0.03f) continue;
        Vec3 sum{};
        f32 best = 1.0f;
        for (const u32 k : near) {
            const f32 far = distanceSquared(p, whole.positions[k]);
            best = min(best, far);
            if (far < 0.0016f) sum += whole.normals[k] * exp(-far / 0.00008f);
        }
        const f32 share = smoothstep(0.024f, 0.011f, sqrt(best));
        if (share <= 0.0f || lengthSquared(sum) < 1e-8f) continue;
        const Vec3 mixed = lerp(whole.normals[v], normalize(sum), share);
        if (lengthSquared(mixed) < 0.01f) continue;
        const Vec3 n = normalize(mixed);
        whole.normals[v] = n;
        if (v < whole.tangents.size()) {
            const Vec4 t = whole.tangents[v];
            const Vec3 flat = Vec3{t.x, t.y, t.z} - n * dot(Vec3{t.x, t.y, t.z}, n);
            if (lengthSquared(flat) > 1e-6f) whole.tangents[v] = Vec4{normalize(flat), t.w};
        }
    }
}

void front(const geometry::Mesh& whole, PersonKit& kit) {
    const Transform in = Transform::fromTranslation(kit.skeleton.inverseBind[kChest].transformPoint(Vec3{}));
    const f32 tall = kit.built.torso;
    for (u32 i = 0; i < 3; ++i) kit.front[i] = {0, (0.02f + 0.07f * static_cast<f32>(i)) * tall, -0.05f};
    for (u32 v = 0; v < whole.positions.size(); ++v) {
        const Vec3 p = in.transformPoint(whole.positions[v]);
        if (abs(p.x) > 0.05f || p.z > -0.05f) continue;
        for (u32 i = 0; i < 3; ++i) {
            if (abs(p.y - kit.front[i].y) < 0.04f * tall) kit.front[i].z = min(kit.front[i].z, p.z);
        }
    }
}

// A skirt of columns around the legs, each of some joints one below the other. What is worn hangs on the four that are nearest
void hang(const Making& making, Span<const Worn> worn, geometry::Mesh& whole) {
    const Worn* skirt = nullptr;
    StringView kind;
    if (hemOf(making.outfit, kind) >= kSwings) return;
    for (const Worn& one : worn) {
        if (one.node == "Garment" && one.kind == kind) skirt = &one;
    }
    if (!skirt) return;
    constexpr u32 kColumns = 12, kMostRows = 4, kHeights = kMostRows + 1;
    const Body body(making.traits);
    animation::Skeleton& skeleton = making.kit.skeleton;
    const Vec3 hips = body.joint(kHips).translation;
    const f32 top = hips.y - 0.025f * body.built.torso;
    const auto onArms = [&](u32 v) {
        f32 much = 0.0f;
        for (u32 k = 0; k < 4; ++k) {
            const u32 joint = whole.joints[v].index[k];
            if (joint >= kShoulderL && joint <= kWristR) much += whole.weights[v][k];
        }
        return much > 0.25f;
    };
    f32 hem = top;
    for (u32 v = skirt->first; v < skirt->first + skirt->count; ++v) hem = min(hem, onArms(v) ? hem : whole.positions[v].y);
    if (hem > top - 0.25f) return;
    const u32 kRows = top - hem > 0.6f ? 4u : 3u; // shorter ones need fewer

    // How far the cloth is out, all around and down to the hem
    f32 far[kHeights][kColumns] = {}, much[kHeights][kColumns] = {};
    const f32 fall = (top - hem) / static_cast<f32>(kRows);
    const auto wayOf = [&](Vec3 p) { return atan2(p.x, -(p.z - hips.z)) / kTwoPi * static_cast<f32>(kColumns); }; // 0 is before, more is right
    for (u32 v = skirt->first; v < skirt->first + skirt->count; ++v) {
        const Vec3 p = whole.positions[v];
        if (p.y > top + 0.08f || onArms(v)) continue;
        const f32 down = (top - p.y) / fall, way = wayOf(p), out = length(Vec3{p.x, 0, p.z - hips.z});
        for (i32 row = 0; row <= static_cast<i32>(kRows); ++row) {
            const f32 near = 1.0f - abs(down - static_cast<f32>(row)) * 2.2f;
            if (near <= 0.0f) continue;
            for (i32 c = static_cast<i32>(floor(way)); c <= static_cast<i32>(floor(way)) + 1; ++c) {
                const f32 beside = near * (1.0f - abs(way - static_cast<f32>(c))), weight = beside * beside;
                const u32 column = static_cast<u32>((c + static_cast<i32>(kColumns) * 2) % static_cast<i32>(kColumns));
                far[row][column] += out * weight, much[row][column] += weight;
            }
        }
    }
    for (u32 row = 0; row <= kRows; ++row) {
        f32 sum = 0.0f, all = 0.0f;
        for (u32 c = 0; c < kColumns; ++c) sum += far[row][c], all += much[row][c];
        for (u32 c = 0; c < kColumns; ++c) far[row][c] = much[row][c] > 1e-4f ? far[row][c] / much[row][c] : all > 1e-4f ? sum / all : row ? far[row - 1][c] : 0.18f; // open before, as coats are
    }

    // Thighs and knees that a closed garment covers are not there: nothing of them can come through it
    if (much[1][0] > 1e-4f && much[2][0] > 1e-4f && hem < 0.15f) {
        const f32 highest = lerp(body.joint(kKneeR).translation.y, body.joint(kAnkleR).translation.y, 0.22f);
        for (const Worn& one : worn) {
            if (one.node != "BodyLegs") continue;
            // What is left of them is thinner, as far as the cloth hides that
            for (u32 v = one.first; v < one.first + one.count; ++v) {
                Vec3& p = whole.positions[v];
                const bool right = p.x > 0.0f;
                const Vec3 a = body.joint(right ? kKneeR : kKneeL).translation, b = body.joint(right ? kAnkleR : kAnkleL).translation, axis = p.y > a.y ? a : lerp(a, b, saturate(dot(p - a, b - a) / max(lengthSquared(b - a), 1e-6f)));
                const f32 thin = 0.5f * smoothstep(lerp(b.y, a.y, 0.25f), lerp(b.y, a.y, 0.75f), p.y);
                p.x = lerp(p.x, axis.x, thin), p.z = lerp(p.z, axis.z, thin);
            }
            for (u32 i = one.triangles; i + 2 < one.triangles + one.corners; i += 3) {
                u32* const corner = &whole.indices[i];
                if (min(whole.positions[corner[0]].y, min(whole.positions[corner[1]].y, whole.positions[corner[2]].y)) > highest) corner[1] = corner[2] = corner[0];
            }
        }
    }

    const auto placeOf = [&](u32 row, u32 column) {
        const f32 way = static_cast<f32>(column) / static_cast<f32>(kColumns) * kTwoPi;
        return Vec3{sin(way) * far[row][column], top - fall * static_cast<f32>(row), hips.z - cos(way) * far[row][column]};
    };
    u32 first[kColumns];
    for (u32 c = 0; c < kColumns; ++c) {
        first[c] = skeleton.jointCount();
        SwayChain& chain = making.kit.chains.emplace();
        chain.first = first[c], chain.count = kRows, chain.stiffness = 0.10f, chain.damping = 0.34f, chain.gravity = 1.0f, chain.wind = 0.7f, chain.radius = 0.04f, chain.around = true;
        Vec3 above = hips;
        for (u32 row = 0; row < kRows; ++row) {
            const Vec3 at = placeOf(row, c);
            const u32 joint = skeleton.addJoint(Name(String::format("skirt%u_%u", c, row).view()), row ? static_cast<i32>(first[c] + row - 1) : static_cast<i32>(kHips), Transform::fromTranslation(at - above));
            skeleton.inverseBind[joint] = Mat4::translation(-at);
            above = at;
        }
    }

    for (const Worn& one : worn) {
        if (one.kind != skirt->kind) continue;
        for (u32 v = one.first; v < one.first + one.count; ++v) {
            const Vec3 p = whole.positions[v];
            if (p.y > top + 0.04f || onArms(v)) continue;
            const f32 way = wayOf(p), column = floor(way), aside = way - column, down = (top - p.y) / fall - 0.5f;
            const f32 begins = smoothstep(top + 0.04f, top - 0.05f, p.y), row = clamp(floor(down), 0.0f, static_cast<f32>(kRows - 1)), below = row + 1.0f < static_cast<f32>(kRows) ? saturate(down - row) : 0.0f;
            const u32 a = static_cast<u32>((static_cast<i32>(column) + static_cast<i32>(kColumns) * 2) % static_cast<i32>(kColumns)), b = (a + 1) % kColumns, r = static_cast<u32>(row);
            geometry::JointIndices& joints = whole.joints[v];
            if (begins < 1.0f) joints = {{static_cast<u16>(first[a]), static_cast<u16>(first[b]), static_cast<u16>(kHips), 0}}, whole.weights[v] = {begins * (1.0f - aside), begins * aside, 1.0f - begins, 0.0f};
            else joints = {{static_cast<u16>(first[a] + r), static_cast<u16>(first[b] + r), static_cast<u16>(first[a] + min(r + 1, kRows - 1)), static_cast<u16>(first[b] + min(r + 1, kRows - 1))}}, whole.weights[v] = {(1.0f - aside) * (1.0f - below), aside * (1.0f - below), (1.0f - aside) * below, aside * below};
        }
    }
}

} // namespace nt::packs::models::shape
