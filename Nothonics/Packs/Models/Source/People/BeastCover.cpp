#include "BeastKit.h"

// What covers the body: fur and feathers that are scattered over the skin that can be seen. (Plates: BeastScutes.cpp.)
// Clothes come first: skin that is not there has no fur.
namespace nt::packs::models::beast {

namespace {

// Which way hair lies: down the limb, and down the trunk
struct Flow {
    const Making& making;
    Vec3 down[characters::kJointCount];

    explicit Flow(const Making& of) : making(of) {
        for (u32 i = 0; i < characters::kJointCount; ++i) down[i] = normalize(inverse(of.made.inverseBind[i]).transformVector({0, -1, 0}));
    }
    Vec3 at(const Tie& tie, Vec3 normal) const {
        Vec3 way{};
        for (u32 k = 0; k < 4; ++k) {
            if (tie.joint[k] < characters::kJointCount) way += down[tie.joint[k]] * tie.weight[k];
        }
        way = way - normal * dot(way, normal);
        return lengthSquared(way) > 1e-4f ? normalize(way) : normalize(Vec3{0, 0, 1} - normal * normal.z);
    }
};

f32 share(const Tie& tie, u32 from, u32 to) { // of joints from .. to
    f32 sum = 0.0f;
    for (u32 k = 0; k < 4; ++k) sum += tie.joint[k] >= from && tie.joint[k] <= to ? tie.weight[k] : 0.0f;
    return sum;
}

// How much of a place is covered, 0 to 1, by the name of the region
f32 region(StringView id, Vec3 p, Vec3 n, const Tie& tie) {
    using namespace characters;
    const f32 leg = share(tie, kThighL, kAnkleR), arm = share(tie, kShoulderL, kWristR), side = abs(p.x);
    const f32 palm = share(tie, kWristL, kWristL) + share(tie, kWristR, kWristR);
    if (id == "legs") return leg * (1.0f - smoothstep(0.80f, 0.90f, p.y));
    if (id == "legsHips") return max(leg, 1.0f - smoothstep(0.98f, 1.10f, p.y + 0.35f * max(-n.z, 0.0f) * side)) * (1.0f - arm);
    if (id == "shoulders") return max(smoothstep(1.16f, 1.34f, p.y) * smoothstep(-0.25f, 0.35f, n.z), max(smoothstep(1.36f, 1.44f, p.y) * smoothstep(0.05f, 0.12f, side), arm * smoothstep(1.22f, 1.34f, p.y)));
    if (id == "chest") return (1.0f - arm) * smoothstep(1.12f, 1.28f, p.y) * max(smoothstep(0.1f, -0.4f, n.z) * (1.0f - smoothstep(0.10f, 0.17f, side)), smoothstep(1.44f, 1.50f, p.y));
    if (id == "neck") return max(smoothstep(1.36f, 1.45f, p.y) * (1.0f - 0.5f * smoothstep(1.52f, 1.56f, p.y)), arm * smoothstep(1.28f, 1.36f, p.y));
    if (id == "arms") return arm * (1.0f - palm * 0.8f) * smoothstep(-0.55f, 0.15f, n.z * 0.7f + n.y * 0.7f);
    if (id == "crest") return smoothstep(1.38f, 1.47f, p.y) * smoothstep(-0.3f, 0.4f, n.z);
    // Everywhere: less in front of the trunk, and none in the hands
    return (1.0f - palm) * lerp(1.0f, 0.55f, smoothstep(0.2f, 0.8f, -n.z) * (1.0f - leg) * (1.0f - arm));
}

struct Coat {
    StringView where;
    f32 much, length, width;       // how much of the region; of one tuft or feather, meters
    f32 apart;                     // how close they are: of their width
    bool feathers;
    render::MaterialId material;
    Vec3 color, tip;
    u32 seed;
    f32 rises = 0.25f;             // from the skin
    u32 most = 900;
    f32 under = 0.0022f;           // how thick the coat under the tufts is
};

using Region = FunctionRef<f32(Vec3 at, Vec3 normal, const Tie& tie)>;

// (worn: clothes over it, under which there are no tufts)
// A coat on one surface: the skin itself a little farther out in the color of the coat, and tufts or feathers all over it
void coat(Shaper& shaper, const Surface& skin, const Surface* linen, const Surface* worn, const Flow& flow, const Coat& how, Region where) {
    if (skin.empty() || how.much <= 0.0f) return;
    shaper.use(how.material);
    const Span<const Vec3> points = skin.points(), normals = skin.normals();
    const Span<const u32> corners = skin.corners();
    Array<f32> covered;
    Array<bool> hidden; // under the linen
    hidden.resize(static_cast<u32>(points.size()));
    covered.resize(static_cast<u32>(points.size()));
    f32 area = 0.0f;
    for (u32 i = 0; i < covered.size(); ++i) {
        const f32 r = where(points[i], normals[i], skin.tie(i)), edge = 0.5f + 0.5f * rough(points[i] * 9.0f + Vec3{static_cast<f32>(how.seed % 13), 0, 0});
        // Little of it grows in patches from the middle of the region outwards
        covered[i] = r <= 0.02f ? 0.0f : saturate((r - (1.0f - how.much) * (0.35f + 0.65f * edge)) * 4.0f);
        if (covered[i] > 0.0f && linen && !linen->empty()) {
            Spot cloth;
            hidden[i] = linen->look(points[i] - normals[i] * 0.004f, normals[i], 0.03f, cloth);
        }
    }
    const auto areaOf = [&](u32 t) { return length(cross(points[corners[t + 1]] - points[corners[t]], points[corners[t + 2]] - points[corners[t]])) * 0.5f; };
    // (Corners are shared as on the skin: loose triangles would be taken for buckles, which keep their size on a larger body)
    Array<u32> place;
    place.resize(static_cast<u32>(points.size()));
    const auto put = [&](u32 i) {
        if (!place[i]) {
            Point p;
            p.at = points[i] + normals[i] * (how.under * smoothstep(0.35f, 0.9f, covered[i])), p.tie = skin.tie(i), p.uv = skin.uv(i), p.color = how.color * 0.62f;
            place[i] = shaper.corner(p, normals[i]) + 1;
        }
        return place[i] - 1;
    };
    for (u32 t = 0; t + 2 < corners.size(); t += 3) {
        const u32 a = corners[t], b = corners[t + 1], c = corners[t + 2];
        const f32 much = (covered[a] + covered[b] + covered[c]) / 3.0f;
        if (hidden[a] && hidden[b] && hidden[c]) continue;
        area += areaOf(t) * much;
        if (covered[a] < 0.35f || covered[b] < 0.35f || covered[c] < 0.35f) continue;
        const u32 ia = put(a), ib = put(b), ic = put(c);
        shaper.join(ia, ib, ic);
    }
    if (area <= 0.0f) return;
    // One for so much skin: what is left over goes on to the next triangle, so that they are spread evenly
    const f32 each = max(how.length * how.width * how.apart, area / static_cast<f32>(how.most));
    const f32 larger = min(sqrt(each / (how.length * how.width * how.apart)), 1.35f); // fewer of them are broader instead
    f32 due = 0.5f;
    u32 n = 0;
    for (u32 t = 0; t + 2 < corners.size(); t += 3) {
        const u32 a = corners[t], b = corners[t + 1], c = corners[t + 2];
        const f32 much = (covered[a] + covered[b] + covered[c]) / 3.0f;
        const bool edge = hidden[a] || hidden[b] || hidden[c];
        if (hidden[a] && hidden[b] && hidden[c]) continue;
        due += areaOf(t) * much / each;
        while (due >= 1.0f) {
            due -= 1.0f, ++n;
            f32 u = chance(how.seed + n * 2, 71), v = chance(how.seed + n * 2 + 1, 72);
            if (u + v > 1.0f) u = 1.0f - u, v = 1.0f - v;
            const Vec3 at = points[a] * (1.0f - u - v) + points[b] * u + points[c] * v, normal = normalize(normals[a] * (1.0f - u - v) + normals[b] * u + normals[c] * v);
            const Tie& tie = u > 0.5f ? skin.tie(b) : v > 0.5f ? skin.tie(c) : skin.tie(a);
            Spot cloth;
            if (edge && linen->look(at - normal * 0.004f, normal, 0.03f, cloth)) continue;
            if (worn && !worn->empty() && worn->look(at - normal * 0.004f, normal, 0.10f, cloth)) continue; // pressed flat: it would come through with each step
            const f32 luck = chance(how.seed + n, 73), light = 0.82f + 0.3f * luck, thin = 0.6f + 0.4f * much;
            const Vec3 down = flow.at(tie, normal), aside = cross(down, normal);
            Shaper::Plume f;
            f.at = at + normal * (how.under * 0.4f) - down * (how.length * 0.15f), f.above = normal, f.along = normalize(down + normal * (how.rises * (0.7f + 0.6f * chance(how.seed + n, 74))) + aside * (0.5f * (chance(how.seed + n, 75) - 0.5f)));
            f.length = how.length * thin * (0.75f + 0.5f * luck), f.width = how.width * larger * (0.85f + 0.3f * chance(how.seed + n, 76)) * lerp(0.8f, 1.0f, much), f.bend = -how.rises * 1.5f, f.point = 0.3f, f.color = how.color * light, f.tip = how.tip * light, f.tie = f.end = tie;
            shaper.facing = normal, shaper.faces = how.feathers ? 0.45f : 0.65f;
            if (how.feathers) shaper.feather(f);
            else shaper.lock(f, 2, 3);
        }
    }
    shaper.faces = 0.0f;
}

} // namespace

void growCover(const Making& making, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    const Seen& all = seen();
    const f32 fur = traits.number("species.fur"), feathers = traits.number("species.feathers"), faceFur = traits.number("species.faceFur"), faceFeathers = traits.number("species.faceFeathers");
    const StringView shell = traits.choice("species.shell");
    if (fur <= 0.0f && feathers <= 0.0f && faceFur <= 0.0f && faceFeathers <= 0.0f && (shell.empty() || shell == "none")) return;
    const Flow flow(making);
    const Vec3 white{1.0f};
    Grown body, head, feet;
    feet.shaped = true;
    {
        Shaper shaper(body), onHead(head), onFeet(feet);
        growShell(making, shaper);
        const f32 furLong = traits.share("species.furLength"), featherLong = traits.share("species.featherLength");
        const Vec3 plume = colorOf(traits.color("species.featherColor")), plumeTip = colorOf(traits.color("species.featherTip"));
        if (fur > 0.0f) {
            Coat how{traits.choice("species.furPlace"), 0.25f + 0.75f * fur, 0.052f * (furLong > 0.0f ? 1.0f + 0.9f * furLong : 1.0f + 0.55f * furLong), 0.0155f, 0.62f, false, making.library.material("Hair", traits.color("species.furColor")), white * 0.9f, white, traits.seed()};
            how.rises = 0.22f + 0.1f * furLong;
            const auto where = [&](Vec3 p, Vec3 n, const Tie& tie) { return region(how.where, p, n, tie); };
            how.most = 1000;
            coat(shaper, all.limbs, &all.under, &all.over, flow, how, where);
            how.most = 760, how.seed += 5;
            coat(shaper, all.trunk, &all.under, &all.over, flow, how, where);
            if (how.where == "legs" || how.where == "legsHips" || how.where == "all") {
                // Over the feet, longest at the ankles
                how.most = 260, how.length *= 0.8f;
                const auto ankles = [&](Vec3 p, Vec3, const Tie&) { return smoothstep(0.035f, 0.07f, p.y); };
                coat(shaper, all.feet, nullptr, nullptr, flow, how, ankles), coat(onFeet, all.ownFeet, nullptr, nullptr, flow, how, ankles);
            }
        }
        if (feathers > 0.0f) {
            Coat how{traits.choice("species.featherPlace"), 0.25f + 0.75f * feathers, 0.075f * (featherLong > 0.0f ? 1.0f + 0.8f * featherLong : 1.0f + 0.5f * featherLong), 0.034f, 0.42f, true, stuffOf(making, "Feathers"), plume, plumeTip, traits.seed() + 9};
            how.rises = 0.16f, how.most = 420;
            const auto where = [&](Vec3 p, Vec3 n, const Tie& tie) { return region(how.where, p, n, tie); };
            coat(shaper, all.limbs, &all.under, &all.over, flow, how, where);
            how.most = 380, how.seed += 5;
            coat(shaper, all.trunk, &all.under, &all.over, flow, how, where);
            if ((how.where == "arms" || how.where == "all") && !all.limbs.empty()) {
                // Long ones along the back of the arm, as on a wing
                for (const f32 side : few(1.0f, -1.0f)) {
                    const bool right = side > 0.0f;
                    for (u32 i = 0; i < 15; ++i) {
                        const f32 t = static_cast<f32>(i) / 14.0f, on = t * 2.0f;
                        const u32 joint = on < 1.0f ? right ? characters::kShoulderR : characters::kShoulderL : right ? characters::kElbowR : characters::kElbowL;
                        const Mat4 frame = inverse(making.made.inverseBind[joint]);
                        const Vec3 from = frame.transformPoint({0, -(on < 1.0f ? 0.10f + 0.18f * on : 0.225f * (on - 1.0f)), 0}), back = frame.transformVector({side * 0.35f, 0, 1});
                        Spot spot;
                        if (!all.limbs.look(from, normalize(back), 0.2f, spot, true)) continue;
                        Shaper::Plume f;
                        f.at = spot.at - spot.normal * 0.004f, f.along = normalize(flow.at(spot.tie, spot.normal) * 0.95f + spot.normal * 0.55f), f.above = normalize(cross(f.along, cross(spot.normal, f.along)) + frame.transformVector({side, 0, 0}) * 0.8f);
                        f.length = how.length * lerp(1.3f, 2.5f, sin(kPi * lerp(0.15f, 0.8f, t))) * (0.6f + 0.4f * feathers), f.width = 0.040f, f.bend = -0.25f, f.point = 0.4f, f.color = plume * (0.85f + 0.2f * chance(traits.seed(), 950 + i)), f.tip = plumeTip, f.tie = f.end = spot.tie, f.fine = true;
                        shaper.use(how.material), shaper.feather(f);
                    }
                }
            }
        }
        // The face: less in front, and nothing on eyes, nose and lips
        if ((faceFur > 0.0f || faceFeathers > 0.0f || (feathers > 0.0f && (traits.is("species.featherPlace", "crest") || traits.is("species.featherPlace", "all")))) && !all.head.empty()) {
            const face::Face marks = face::shapedFace(making);
            const Vec3 eye = marks.eye + Vec3{0, 0, -marks.ball};
            Spot nose;
            nose.at = marks.noseTip;
            // It ends on the neck, or goes on where the body is covered too
            const auto goesOn = [&](f32 much, StringView id) { return much > 0.0f && id != "legs" && id != "legsHips" && id != "arms"; };
            const f32 covered = goesOn(fur, traits.choice("species.furPlace")) || goesOn(feathers, traits.choice("species.featherPlace")) ? 1.0f : 0.0f;
            const auto face = [&](Vec3 p, Vec3 n, const Tie&) {
                const Vec3 q{abs(p.x), p.y, p.z};
                const f32 bare = min(min(length((q - eye) * Vec3{0.75f, 1.35f, 0.6f}) / 0.027f, length((p - nose.at) * Vec3{1.0f, 0.8f, 0.8f}) / 0.024f), length((p - nose.at + Vec3{0, 0.030f, -0.004f}) * Vec3{0.72f, 1.2f, 0.8f}) / 0.022f);
                // It grows from the jaw and the cheeks to the middle; the crown belongs to the hair
                const f32 sides = max(smoothstep(0.55f, -0.35f, -n.z), smoothstep(eye.y - 0.05f, eye.y - 0.095f, p.y)), top = 1.0f - smoothstep(eye.y + 0.075f, eye.y + 0.100f, p.y), neck = max(covered, smoothstep(eye.y - 0.215f, eye.y - 0.165f, p.y));
                return smoothstep(0.85f, 1.25f, bare) * top * neck * (0.45f + 0.55f * max(sides, smoothstep(eye.y + 0.030f, eye.y + 0.055f, p.y)));
            };
            // Hair on a face goes back and down from the nose
            Flow back = flow;
            back.down[characters::kHead] = normalize(Vec3{0, -0.75f, 0.65f}), back.down[characters::kNeck] = {0, -1, 0};
            if (faceFur > 0.0f) {
                Coat how{"", 0.2f + 0.8f * faceFur, 0.021f * (1.0f + 0.5f * furLong), 0.0115f, 0.55f, false, making.library.material("Hair", traits.color("species.furColor")), white * 0.9f, white, traits.seed() + 21};
                how.under = 0.0012f, how.most = 520, how.rises = 0.2f;
                coat(onHead, all.head, nullptr, nullptr, back, how, face);
            }
            if (faceFeathers > 0.0f) {
                Coat how{"", 0.2f + 0.8f * faceFeathers, 0.030f * (1.0f + 0.5f * featherLong), 0.0155f, 0.42f, true, stuffOf(making, "Feathers"), plume, plumeTip, traits.seed() + 23};
                how.under = 0.0010f, how.most = 360, how.rises = 0.14f;
                coat(onHead, all.head, nullptr, nullptr, back, how, face);
            }
            if (feathers > 0.0f && !traits.is("species.featherPlace", "neck") && !traits.is("species.featherPlace", "arms") && !traits.is("species.featherPlace", "legs") && all.hat.empty()) {
                // A crest over the head: from above the brow to the nape, in three rows
                onHead.use(stuffOf(making, "Feathers"));
                const Vec3 middle{0, eye.y + 0.022f, eye.z + 0.085f};
                for (u32 i = 0; i < 39; ++i) {
                    const f32 t = static_cast<f32>(i / 3) / 12.0f, row = static_cast<f32>(i % 3) - 1.0f, a = lerp(0.75f, 2.75f, t);
                    Spot spot;
                    if (!all.head.look(middle, normalize(Vec3{row * 0.13f, sin(a), -cos(a)}), 0.3f, spot, true)) continue;
                    Shaper::Plume f;
                    const f32 luck = chance(traits.seed(), 980 + i);
                    f.at = spot.at - spot.normal * 0.005f, f.along = normalize(spot.normal * lerp(0.95f, 0.55f, t) + Vec3{row * 0.20f, 0.1f, 0.85f}), f.above = normalize(Vec3{row * 0.5f, 0.9f, -0.35f});
                    f.length = (0.115f + 0.075f * sin(kPi * lerp(0.1f, 0.85f, t))) * (0.55f + 0.45f * feathers) * (1.0f + 0.6f * featherLong) * (0.9f + 0.2f * luck) * (row == 0.0f ? 1.12f : 0.92f), f.width = 0.030f, f.bend = 0.35f, f.point = 0.35f;
                    f.color = plume * (0.85f + 0.25f * luck), f.tip = plumeTip, f.tie = f.end = tied(characters::kHead), f.fine = true;
                    onHead.feather(f);
                }
            }
        }
    }
    settle(making, body, false), settle(making, head, true);
    if (!body.mesh.positions.empty()) grown.push(move(body));
    if (!head.mesh.positions.empty()) grown.push(move(head));
    if (!feet.mesh.positions.empty()) grown.push(move(feet));
}

} // namespace nt::packs::models::beast
