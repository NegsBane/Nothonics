#include "BeastKit.h"

// Claws on fingers, and feet that are none of a human. Feet are made in the space of the ankle: x away from the other leg, y up,
// z back. The leg ends above the ankle with a ring that they go on from; what lies between is one skin (Blob).
//
// On legs of an animal the ankle is the hock, high above the ground, and the foot below it is a bone that goes down and forward to
// the toes. If there is a joint for those, `toe.l` and `toe.r`, they move with it.
namespace nt::packs::models::beast {

using characters::PersonKit;

namespace {

struct Finger {
    Vec3 tip, along, back; // back: where the nail is
    f32 radius;
};

// Where the fingers of the hands end: the numbers are those they were modeled with (hand() in Blender/PeopleBody.py). In the space
// of the right wrist.
void fingers(bool fist, bool female, Finger (&out)[5]) {
    const f32 g = female ? 0.90f : 1.0f, low = female ? 0.97f : 1.0f;
    static constexpr f32 kAt[4][4] = {{0.0315f, -0.0865f, 0.94f, 0.0100f}, {0.0105f, -0.0905f, 1.04f, 0.0104f}, {-0.0105f, -0.0880f, 0.97f, 0.0098f}, {-0.0300f, -0.0810f, 0.78f, 0.0088f}}, kSpread[4] = {0.10f, 0.03f, -0.04f, -0.12f};
    for (u32 i = 0; i < 4; ++i) {
        const f32 long_ = kAt[i][2], n = static_cast<f32>(i), sizes[3] = {0.047f * long_ * g, 0.030f * long_ * g, 0.022f * long_ * g}, turns[3] = {fist ? 82.0f : 14.0f + 4.0f * n, fist ? 95.0f : 22.0f + 5.0f * n, fist ? 62.0f : 16.0f};
        Vec3 p{0.003f * g, kAt[i][1] * low, -kAt[i][0] * g}, v{};
        f32 f = 0.0f;
        for (u32 k = 0; k < 3; ++k) {
            f += turns[k] * kDegreesToRadians;
            v = {-sin(f), -cos(f), -(fist ? 0.0f : kSpread[i]) * cos(min(f, 1.5f))};
            p += v * sizes[k];
        }
        out[i] = {p, normalize(v), {}, kAt[i][3] * g * 0.80f};
        out[i].back = normalize(Vec3{cos(f), -sin(f), 0.0f} - out[i].along * dot(Vec3{cos(f), -sin(f), 0.0f}, out[i].along));
    }
    const Vec3 last = fist ? Vec3{-0.052f * g, -0.092f * low, -0.016f * g} : Vec3{-0.027f * g, -0.110f * low, -0.055f * g}, before = fist ? Vec3{-0.045f * g, -0.077f * low, -0.036f * g} : Vec3{-0.020f * g, -0.085f * low, -0.056f * g};
    const Vec3 along = normalize(last - before), out_ = fist ? Vec3{-0.8f, 0.0f, -0.6f} : Vec3{0.45f, 0.0f, -0.9f};
    out[4] = {last, along, normalize(out_ - along * dot(out_, along)), 0.0092f * g};
}

struct Claw {
    f32 length, width, bend;
};
Claw clawOf(const custom::Traits& traits) {
    const StringView id = traits.choice("species.claws");
    Claw claw{0.0f, 1.0f, 0.0f};
    if (id == "short") claw = {0.012f, 0.95f, 0.5f};
    else if (id == "sharp") claw = {0.021f, 0.92f, 0.65f};
    else if (id == "long") claw = {0.042f, 0.85f, 0.55f};
    else if (id == "hooked") claw = {0.030f, 0.98f, 1.75f};
    const f32 size = traits.share("species.clawSize");
    claw.length *= size > 0.0f ? 1.0f + 0.65f * size : 1.0f + 0.45f * size, claw.width *= 1.0f + 0.22f * size;
    return claw;
}

// A claw that lies on the end of a finger or a toe and goes on beyond it, bent down
void claw(Shaper& shaper, Vec3 tip, Vec3 along, Vec3 back, f32 radius, const Claw& how, Vec3 color, const Tie& tie, f32 more = 0.0f) {
    const f32 lies = radius * 1.35f, length = lies + how.length + more;
    const Vec3 beside = normalize(cross(back, along));
    Array<Ring> rings;
    sweep(tip - along * lies + back * (radius * 0.42f), normalize(along + back * 0.10f), back, length, Bends{{}, beside * (how.bend * 1.2f), beside * (how.bend * 1.8f)}, 10, rings);
    // `beside` turns towards the pad if the frame says so
    if (dot(rings.back().along, back) > dot(along, back) + 0.05f) {
        rings.clear();
        sweep(tip - along * lies + back * (radius * 0.42f), normalize(along + back * 0.10f), back, length, Bends{{}, beside * (how.bend * -1.2f), beside * (how.bend * -1.8f)}, 10, rings);
    }
    for (Ring& ring : rings) {
        const f32 taper = ring.t >= 1.0f ? 0.0f : max(pow(1.0f - ring.t, 0.72f), 0.08f) * (0.72f + 0.28f * smoothstep(0.0f, 0.2f, ring.t));
        ring.wide = radius * 0.86f * how.width * taper, ring.high = radius * 0.70f * how.width * taper, ring.tie = tie;
        ring.color = color * (0.7f + 0.45f * ring.t);
    }
    shaper.tube(rings.span(), 9, [&](u32, f32 angle, Vec3& c) { // sharper below than above, with a ridge on its back
        c = c * (1.0f + 0.12f * sin(angle));
        return 1.0f - 0.12f * pow(max(-sin(angle), 0.0f), 2.0f);
    });
}

const Choice* shoes(const Outfit& outfit) {
    for (const Choice& part : outfit.parts) {
        if ((part.bits & HidesFeet) && !(part.bits & (HidesTorso | HidesLegs))) return &part;
    }
    return nullptr;
}
bool open(const Making& making) { // hands that claws can be seen on
    if (!(making.outfit.bits & HidesHands)) return true;
    for (const Choice& part : making.outfit.parts) {
        if ((part.bits & HidesHands) && part.name.view().endsWith("Gloves")) return true;
    }
    return false;
}

Mat4 bindOf(const PersonKit& kit, u32 joint) { return inverse(kit.skeleton.inverseBind[joint]); }

} // namespace

bool ownFeet(const custom::Traits& traits) {
    const StringView id = traits.choice("species.feet");
    return !id.empty() && id != "usual";
}

// --- Shoes ------------------------------------------------------------------------------------------------------------------

// Where the leg ends and the foot that somebody has instead begins: above the modeled ankle. Everything around it is cut off level
constexpr f32 kCut = 0.075f;

// Takes away what is below a height over the ankle; triangles on the line are cut there
static void cutBelow(const Making& making, geometry::Mesh& mesh, f32 height, f32 far) {
    const u32 count = mesh.positions.size();
    Array<f32> over;
    over.resize(count);
    bool any = false;
    for (u32 i = 0; i < count; ++i) {
        const Vec3 p = making.made.inverseBind[mesh.positions[i].x > 0.0f ? characters::kAnkleR : characters::kAnkleL].transformPoint(mesh.positions[i]);
        over[i] = p.x * p.x + p.z * p.z < far * far ? p.y - height : 1.0f, any |= over[i] < 0.0f;
    }
    if (!any) return;
    struct Crossing {
        u32 a, b, at;
    };
    Array<Crossing> crossings;
    const auto between = [&](u32 from, u32 to) { // where an edge crosses the line: one corner for both sides of it, so that the surface stays one
        const u32 a = min(from, to), b = max(from, to);
        for (const Crossing& one : crossings) {
            if (one.a == a && one.b == b) return one.at;
        }
        const f32 t = over[a] / (over[a] - over[b]);
        const u32 added = mesh.positions.size(), nearer = t < 0.5f ? a : b;
        crossings.push({a, b, added});
        const auto again = [&](auto& stream) {
            if (!stream.empty()) {
                const auto one = stream[nearer];
                stream.push(one);
            }
        };
        again(mesh.positions), again(mesh.normals), again(mesh.tangents), again(mesh.uvs), again(mesh.uvs2), again(mesh.colors), again(mesh.joints), again(mesh.weights);
        mesh.positions[added] = lerp(mesh.positions[a], mesh.positions[b], t);
        if (!mesh.normals.empty()) mesh.normals[added] = normalize(lerp(mesh.normals[a], mesh.normals[b], t));
        if (!mesh.uvs.empty()) mesh.uvs[added] = mesh.uvs[a] + (mesh.uvs[b] - mesh.uvs[a]) * t;
        if (!mesh.colors.empty()) mesh.colors[added] = lerp(mesh.colors[a], mesh.colors[b], t);
        return added;
    };
    Array<u32> indices;
    Array<geometry::Submesh> parts = mesh.resolvedSubmeshes();
    for (geometry::Submesh& part : parts) {
        const u32 first = indices.size();
        for (u32 t = part.firstIndex; t + 2 < part.firstIndex + part.indexCount; t += 3) {
            u32 v[3] = {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]};
            const u32 in = (over[v[0]] >= 0.0f) + (over[v[1]] >= 0.0f) + (over[v[2]] >= 0.0f);
            if (in == 3) indices.pushAll(v[0], v[1], v[2]);
            if (in == 0 || in == 3) continue;
            // The one that is alone on its side comes first
            while ((over[v[0]] >= 0.0f) != (in == 1)) {
                const u32 a = v[0];
                v[0] = v[1], v[1] = v[2], v[2] = a;
            }
            const u32 ab = between(v[0], v[1]), ac = between(v[0], v[2]);
            if (in == 1) indices.pushAll(v[0], ab, ac);
            else indices.pushAll(ab, v[1], v[2]), indices.pushAll(ab, v[2], ac);
        }
        part.firstIndex = first, part.indexCount = indices.size() - first;
    }
    mesh.indices = move(indices), mesh.submeshes = move(parts);
}

// Legs end where the foot begins, and what is worn on the leg of an animal ends above its heel
void cutLegs(const Making& making, const Part& part, geometry::Mesh& mesh) {
    if (!ownFeet(making.traits)) return;
    if (part.node.startsWith("BodyLegs")) {
        cutBelow(making, mesh, kCut, 1.0f);
        // It is modeled dark where it goes into the foot of a human: here it goes on, and drawn styles would show flecks
        for (u32 i = 0; i < mesh.colors.size(); ++i) {
            const Vec3 p = making.made.inverseBind[mesh.positions[i].x > 0.0f ? characters::kAnkleR : characters::kAnkleL].transformPoint(mesh.positions[i]), c = mesh.colors[i].xyz();
            mesh.colors[i] = Vec4{lerp(c / max(max(c.x, max(c.y, c.z)), 0.1f), c, smoothstep(kCut + 0.03f, kCut + 0.16f, p.y)), mesh.colors[i].w};
        }
        return;
    }
    if (making.traits.is("species.legs", "animal") && (part.kind.startsWith("Trousers") || part.kind.startsWith("Greaves") || part.kind.startsWith("Schynbalds"))) cutBelow(making, mesh, 0.062f, 0.16f);
}

// Boots of those with other feet are cut: open in front for toes, and only their shafts for whoever has hooves
void cutShoes(const Making& making, const Part& part, geometry::Mesh& mesh) {
    if (!ownFeet(making.traits)) return;
    const Choice* const worn = shoes(making.outfit);
    if (!worn || worn->name.view() != part.kind) return;
    const StringView id = making.traits.choice("species.feet");
    const bool shaft = id == "hooves" || id == "horseHooves" || id == "talons";
    f32 top = -1.0f;
    for (const Vec3& p : mesh.positions) top = max(top, p.y);
    if (shaft && top >= 0.14f) return cutBelow(making, mesh, making.traits.is("species.legs", "animal") ? 0.058f : 0.030f, 1.0f);
    const auto gone = [&](u32 i) {
        const Vec3 p = making.made.inverseBind[mesh.positions[i].x > 0.0f ? characters::kAnkleR : characters::kAnkleL].transformPoint(mesh.positions[i]);
        if (top < 0.14f) return true; // low shoes are left at home
        return shaft || (p.z < -0.042f && p.y < 0.03f);
    };
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        if (gone(mesh.indices[t]) || gone(mesh.indices[t + 1]) || gone(mesh.indices[t + 2])) mesh.indices[t + 1] = mesh.indices[t + 2] = mesh.indices[t];
    }
}

// --- Feet -------------------------------------------------------------------------------------------------------------------------

namespace {

struct Leg {
    f32 side;
    Mat4 frame, back;     // from the space of the ankle to the mesh, and back
    Vec3 ring;            // the middle of the end of the leg
    Vec3 down;            // which way it looks there
    Vec3 edge[2][18], out[2][18], shade[18]; // its last two rings, the first a little inside of it; which way they look, and the color of the leg
    Array<f32> radii;     // around it, from +x over +z
    Array<Tie> ties;
    f32 ground;           // below the ankle, negative
    bool animal;
    Vec3 toe;             // the ball of the foot
    f32 around = 0.25f;   // how much of the picture of the skin goes around it
    u32 ankle, toes;      // joints
};
constexpr u32 kSides = 18;

void legOf(const Making& making, f32 side, Leg& leg) {
    const PersonKit& kit = making.kit;
    const bool right = side > 0.0f;
    leg.side = side, leg.ankle = right ? characters::kAnkleR : characters::kAnkleL, leg.toes = kit.skeleton.find(Name(right ? "toe.r" : "toe.l"));
    leg.frame = bindOf(kit, leg.ankle), leg.back = kit.skeleton.inverseBind[leg.ankle];
    Array<Transform> model;
    model.resize(kit.skeleton.jointCount());
    animation::localToModel(kit.skeleton, kit.skeleton.rest.span(), model.span());
    leg.ground = -model[leg.ankle].translation.y;
    leg.animal = making.traits.is("species.legs", "animal") && leg.ground < -0.14f;
    // Its end as the leg was modeled, and where the shape of the person takes that
    geometry::Mesh edge;
    const Mat4 was = inverse(making.made.inverseBind[leg.ankle]);
    for (u32 ring = 0; ring < 2; ++ring) {
        const f32 height = ring ? kCut + 0.0002f : kCut + 0.009f; // (little of it is inside of the leg, and steeply: it would come through where the leg is flat)
        for (u32 i = 0; i < kSides; ++i) {
            const f32 a = kTwoPi * static_cast<f32>(i) / static_cast<f32>(kSides);
            const Vec3 way{cos(a) * side, 0.0f, -sin(a)};
            Spot spot;
            const bool found = seen().limbs.look(was.transformPoint({0, height, 0}), was.transformVector(way), 0.09f, spot, true);
            const Tie tie = found ? spot.tie : between(tied(leg.ankle - 1), tied(leg.ankle), 0.5f);
            edge.positions.push(was.transformPoint(Vec3{0, height, 0} + way * ((found ? spot.far : 0.034f) * (ring ? 1.0f : 0.84f)))), edge.normals.push(was.transformVector(way)), edge.uvs.push({}), edge.colors.push(Vec4{1.0f});
            geometry::JointIndices joints;
            for (u32 k = 0; k < 4; ++k) joints.index[k] = tie.joint[k];
            edge.joints.push(joints), edge.weights.push(Vec4{tie.weight[0], tie.weight[1], tie.weight[2], tie.weight[3]});
            if (ring) leg.ties.push(tie), leg.shade[i] = found ? spot.color / max(max(spot.color.x, max(spot.color.y, spot.color.z)), 0.1f) : Vec3{1.0f};
            if (found) edge.normals.back() = spot.normal;
        }
    }
    shape::apply(making, Part{"Beast", 1, "Beast", false, false}, edge);
    Vec3 middle[2]{};
    for (u32 i = 0; i < kSides * 2; ++i) {
        const Vec3 p = leg.back.transformPoint(edge.positions[i]);
        leg.edge[i / kSides][i % kSides] = {p.x * side, p.y, p.z}, leg.out[i / kSides][i % kSides] = [&] {
            const Vec3 n = leg.back.transformVector(edge.normals[i]);
            return Vec3{n.x * side, n.y, n.z};
        }(), middle[i / kSides] += Vec3{p.x * side, p.y, p.z} / static_cast<f32>(kSides);
    }
    leg.ring = middle[1], leg.down = normalize(middle[1] - middle[0]);
    for (u32 i = 0; i < kSides; ++i) leg.radii.push(distance(leg.edge[1][i], leg.ring));
    // Where it stands: below the hock a little in front of it, and flat on the ground otherwise
    leg.toe = leg.animal ? Vec3{0.004f, leg.ground + 0.03f, 0.44f * leg.ground} : Vec3{0.004f, leg.ground + 0.032f, -0.085f};
    if (leg.toes != animation::kNoJoint) {
        const Vec3 at = leg.back.transformPoint(bindPlace(kit, leg.toes));
        leg.toe = {at.x * side, max(at.y, leg.ground + 0.028f), at.z};
    }
}

// Lays a tube around a line onto the skin of a blob. reach: how far out the skin is looked for, of the radius
void lay(Shaper& shaper, const Blob& blob, f32 fine, Span<const Ring> rings, u32 sides, f32 reach, f32 ground, Vec3 color) {
    Array<Point> points;
    f32 v = 0.0f;
    for (u32 r = 0; r < rings.size(); ++r) {
        const Ring& ring = rings[r];
        if (r) v += distance(ring.at, rings[r - 1].at) * fine;
        for (u32 k = 0; k <= sides; ++k) {
            const f32 a = k == sides ? 0.0f : kTwoPi * static_cast<f32>(k) / static_cast<f32>(sides);
            Point p;
            const Vec3 way = ring.side * cos(a) + ring.up * sin(a);
            p.at = ring.wide <= 0.0f ? ring.at : blob.skin(ring.at, way, ring.wide * reach);
            p.color = color * ring.color, p.tie = ring.tie, p.uv = {static_cast<f32>(k) / static_cast<f32>(sides) * 0.10f * fine, v};
            if (p.at.y < ground) p.at.y = ground, p.color = p.color * 0.8f; // flat on the ground
            points.push(p);
        }
    }
    shaper.blob = &blob;
    shaper.sheet(points.span(), sides, true);
    shaper.blob = nullptr;
}

Ring ringAt(Vec3 at, f32 radius, const Tie& tie) {
    Ring ring;
    ring.at = at, ring.wide = ring.high = radius, ring.tie = tie;
    return ring;
}

// The leg goes on from its end to the ball of the foot. bones: places and radii on the way
void shank(Shaper& shaper, const Blob& blob, const Leg& leg, Span<const Vec4> bones, f32 ground, Vec3 color) {
    const f32 fine = leg.around / 0.24f; // of the picture, against a meter
    Array<Ring> line, rings;
    for (const Vec4& bone : bones) line.push(ringAt(bone.xyz(), bone.w, tied(leg.ankle)));
    const Vec3 x{1, 0, 0};
    // The first rings are those of the leg itself
    Array<Point> points;
    Array<Vec3> own;
    const auto shade = [&](u32 i, f32 far) { return lerp(leg.shade[i], Vec3{1.0f}, smoothstep(0.0f, 0.09f, far)) * color; }; // as dark as the leg where it begins
    f32 v = 0.0f;
    for (u32 row = 0; row < 3; ++row) {
        const Vec3 middle = leg.ring + leg.down * 0.020f;
        for (u32 k = 0; k <= kSides; ++k) {
            const u32 i = k % kSides;
            Point p;
            if (row < 2) p.at = leg.edge[row][i];
            else { // halfway from the leg to the skin of the foot
                const Vec3 on = leg.edge[1][i] + leg.down * 0.020f, way = normalize(on - middle);
                p.at = lerp(on, blob.skin(middle, way, leg.radii[i] * 1.5f), 0.55f);
            }
            p.color = shade(i, row < 2 ? 0.0f : 0.02f), p.uv = {static_cast<f32>(k) / static_cast<f32>(kSides) * leg.around, v}, p.tie = row < 2 ? leg.ties[i] : between(leg.ties[i], tied(leg.ankle), 0.5f);
            points.push(p), own.push(row < 2 ? leg.out[row][i] : Vec3{});
        }
        v += 0.02f * fine;
    }
    // Then along the bones
    for (u32 i = 0; i + 1 < line.size(); ++i) {
        const u32 steps = max(2u, static_cast<u32>(distance(line[i].at, line[i + 1].at) / 0.014f));
        for (u32 s = i ? 1 : 0; s <= steps; ++s) rings.push(at(line.span().subspan(i, 2), static_cast<f32>(s) / static_cast<f32>(steps)));
    }
    // Rings lie across: from level at the leg to upright in the foot
    for (u32 i = 0; i < rings.size(); ++i) {
        Vec3 along = normalize(rings[min(i + 2, rings.size() - 1)].at - rings[i > 1 ? i - 2 : 0].at);
        if (i < 3) along = normalize(lerp(leg.down, along, static_cast<f32>(i) / 3.0f));
        rings[i].along = along, rings[i].side = normalize(x - along * along.x), rings[i].up = cross(along, rings[i].side); // `up` is behind the leg, and then above the foot
    }
    for (const Ring& ring : rings) {
        v += 0.014f * fine;
        for (u32 k = 0; k <= kSides; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k % kSides) / static_cast<f32>(kSides);
            Point p;
            // (The same way around as the rings of the leg)
            const Vec3 way = ring.side * cos(a) - ring.up * sin(a);
            p.at = ring.wide <= 0.0f ? ring.at : blob.skin(ring.at, way, ring.wide * 1.9f), p.color = shade(k % kSides, 0.03f + distance(ring.at, leg.ring)), p.uv = {static_cast<f32>(k) / static_cast<f32>(kSides) * leg.around, v}, p.tie = ring.tie;
            if (p.at.y < ground) p.at.y = ground, p.color = p.color * 0.8f;
            points.push(p);
        }
    }
    Array<Point> outward;
    Array<Vec3> looks;
    own.resize(points.size());
    const u32 rows = points.size() / (kSides + 1);
    const Vec3 test = cross(points[1].at - points[0].at, points[kSides + 1].at - points[0].at);
    const bool well = dot(test, points[0].at - leg.ring) > 0.0f;
    for (u32 r = 0; r < rows; ++r) {
        for (u32 k = 0; k <= kSides; ++k) outward.push(points[r * (kSides + 1) + (well ? k : kSides - k)]), looks.push(own[r * (kSides + 1) + (well ? k : kSides - k)]);
    }
    shaper.blob = &blob, shaper.own = looks.span();
    shaper.sheet(outward.span(), kSides, true);
    shaper.blob = nullptr, shaper.own = {};
}

struct Toe {
    Vec3 root, knuckle, tip;
    f32 a, b, c; // radii
};
void toes(Shaper& shaper, const Blob& blob, const Leg& leg, Span<const Toe> all, f32 ground, const Tie& tie) {
    for (const Toe& toe : all) {
        Array<Ring> rings;
        const auto put = [&](Vec3 from, Vec3 to, f32 ra, f32 rb, u32 steps, bool last) {
            for (u32 s = 0; s < steps + (last ? 1u : 0u); ++s) rings.push(ringAt(lerp(from, to, static_cast<f32>(s) / static_cast<f32>(steps)), lerp(ra, rb, static_cast<f32>(s) / static_cast<f32>(steps)), tie));
        };
        put(toe.root, toe.knuckle, toe.a, toe.b, 4, false), put(toe.knuckle, toe.tip, toe.b, toe.c, 4, true);
        // Round at the end
        const Vec3 along = normalize(toe.tip - toe.knuckle);
        rings.push(ringAt(toe.tip + along * (toe.c * 0.55f), toe.c, tie)), rings.push(ringAt(toe.tip + along * (toe.c * 0.86f), toe.c, tie));
        Ring end = ringAt(toe.tip + along * toe.c, 0.0f, tie);
        end.at = blob.skin(toe.tip, along, toe.c * 1.6f), rings.push(end);
        for (u32 i = 0; i < rings.size(); ++i) {
            const Vec3 way = normalize(rings[min(i + 1, rings.size() - 1)].at - rings[i ? i - 1 : 0].at);
            rings[i].along = way, rings[i].side = normalize(cross(Vec3{0, 1, 0}, way)), rings[i].up = cross(way, rings[i].side);
        }
        lay(shaper, blob, leg.around / 0.24f, rings.span(), 12, 1.16f, ground, Vec3{1.0f});
    }
}

// A hoof, or half of one: from the ring where the hair ends down to the ground
void hoof(Shaper& shaper, Vec3 at, f32 high, f32 out, f32 in, f32 ahead, f32 behind, f32 lean, Vec3 color, const Tie& tie) {
    constexpr u32 kAround = 20, kRows = 9;
    Array<Point> points;
    for (u32 r = 0; r <= kRows; ++r) {
        // Below, up the wall, over the edge, and closed on top
        constexpr f32 kUp[kRows + 1] = {0.0f, 0.0f, 0.03f, 0.25f, 0.5f, 0.75f, 0.92f, 1.0f, 1.06f, 1.07f}, kWide[kRows + 1] = {0.0f, 0.93f, 1.0f, 0.95f, 0.89f, 0.83f, 0.79f, 0.78f, 0.6f, 0.0f};
        for (u32 k = 0; k <= kAround; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k % kAround) / static_cast<f32>(kAround), c = cos(a), s = sin(a);
            // Rounder than a rectangle, flatter than an egg; pointed in front
            const f32 power = 0.80f, x = (c > 0.0f ? out : in) * sign(c) * pow(abs(c), power), z = (s > 0.0f ? behind : ahead) * sign(s) * pow(abs(s), s > 0.0f ? power : 1.0f);
            Point p;
            p.at = at + Vec3{x * kWide[r], high * kUp[r], z * kWide[r] + lean * kUp[r]};
            const f32 ring = 0.5f + 0.5f * sin(kUp[r] * 30.0f + 2.0f * z / ahead);
            p.color = color * ((r < 2 ? 0.45f : 0.72f + 0.35f * kUp[r]) - 0.14f * ring), p.tie = tie, p.uv = {static_cast<f32>(k) / static_cast<f32>(kAround) * 0.5f, high * kUp[r]};
            points.push(p);
        }
    }
    Array<Point> turned_;
    for (u32 r = 0; r <= kRows; ++r) {
        for (u32 k = 0; k <= kAround; ++k) turned_.push(points[r * (kAround + 1) + kAround - k]);
    }
    shaper.sheet(turned_.span(), kAround, true);
}

void foot(Shaper& shaper, const Making& making, const Leg& leg, render::MaterialId hide, render::MaterialId horn) {
    const custom::Traits& traits = making.traits;
    const StringView id = traits.choice("species.feet");
    const Tie ankle = tied(leg.ankle), front = leg.toes != animation::kNoJoint ? tied(leg.toes) : ankle;
    const Vec3 claws = colorOf(traits.color("species.clawColor")), white{1.0f};
    const f32 ground = leg.ground + 0.001f, size = clamp(-leg.ground / 0.085f, 0.75f, 1.25f), big = leg.animal ? 1.0f : size;
    shaper.side = leg.side, shaper.frame = &leg.frame, shaper.swaps = false;
    const Vec3 b = leg.toe;
    Blob blob;
    // The end of the leg belongs to all of them
    const f32 thick = [&] {
        f32 sum = 0.0f;
        for (const f32 r : leg.radii) sum += r;
        return sum / static_cast<f32>(kSides);
    }();
    const Vec3 above = leg.ring + leg.down * 0.02f;

    if (id == "hooves" || id == "horseHooves") {
        const bool cloven = id == "hooves";
        const f32 high = 0.054f * big, top = ground + high;
        const Vec3 neck{b.x, top + 0.004f, b.z + 0.012f}, fetlock{b.x, top + (leg.animal ? 0.040f : 0.020f), b.z + 0.030f};
        blob.cone(above, {0, 0, 0}, thick * 0.94f, 0.031f * big, 0.02f);
        if (leg.animal) {
            blob.cone({0, 0.012f, 0.012f}, {0, -0.02f, 0.010f}, 0.024f, 0.020f, 0.02f); // the hock
            blob.cone({0, 0, 0}, lerp(Vec3{}, fetlock, 0.5f), 0.029f, 0.0205f, 0.02f), blob.cone(lerp(Vec3{}, fetlock, 0.5f), fetlock, 0.0205f, 0.026f, 0.02f);
        } else blob.cone({0, 0, 0}, fetlock, 0.031f * big, 0.029f * big, 0.02f);
        blob.cone(fetlock, neck, 0.0265f * big, 0.031f * big, 0.015f), blob.cone(neck, neck + Vec3{0, 0, -0.022f * big}, 0.030f * big, 0.026f * big, 0.015f);
        const Vec4 bones[] = {{Vec3{0, 0, 0}, 0.030f * big}, {lerp(Vec3{}, fetlock, 0.5f), 0.024f * big}, {fetlock, 0.027f * big}, {neck, 0.030f * big}, {neck + Vec3{0, -0.012f, -0.006f}, 0.028f * big}, {neck + Vec3{0, -0.016f, -0.006f}, 0.0f}};
        shaper.use(hide);
        shank(shaper, blob, leg, bones, ground, white);
        shaper.use(horn);
        const Vec3 at{b.x, ground, b.z - 0.006f};
        if (cloven) {
            // Two halves, a little apart in front
            for (const f32 half : few(1.0f, -1.0f)) {
                Shaper& s = shaper;
                const Vec3 mid = at + Vec3{0.0205f * half * big, 0, 0};
                if (half > 0.0f) hoof(s, mid, high * 1.12f, 0.023f * big, 0.0185f * big, 0.070f * big, 0.040f * big, 0.026f * big, claws, front);
                else hoof(s, mid, high * 1.12f, 0.0185f * big, 0.023f * big, 0.070f * big, 0.040f * big, 0.026f * big, claws, front);
            }
            // And two small ones behind, above the ground
            for (const f32 half : few(1.0f, -1.0f)) shaper.cone(fetlock + Vec3{0.012f * half, 0.002f, 0.020f}, fetlock + Vec3{0.016f * half, -0.026f, 0.036f}, 0.0095f, 0.004f, claws * 0.9f, front, 8);
        } else hoof(shaper, at, high * 1.14f, 0.045f * big, 0.045f * big, 0.066f * big, 0.044f * big, 0.026f * big, claws, front);
        return;
    }

    const Claw how = clawOf(traits);
    Array<Toe> all;
    const f32 low = ground;
    const auto toe = [&](f32 x, f32 ahead, f32 x2, f32 ahead2, f32 a, f32 k, f32 c, f32 arch) {
        all.push(Toe{b + Vec3{x * 0.45f, 0.004f, 0.004f}, {b.x + lerp(x, x2, 0.45f), low + k + arch, b.z - lerp(ahead, ahead2, 0.42f)}, {b.x + x2, low + c * 0.92f, b.z - ahead2}, a, k, c});
    };
    const bool bird = id == "talons", paw = id == "paws";
    if (bird) {
        toe(-0.018f, 0.02f, -0.052f, 0.095f, 0.0125f, 0.0115f, 0.0095f, 0.012f), toe(0.0f, 0.03f, 0.002f, 0.118f, 0.0135f, 0.0125f, 0.0100f, 0.013f), toe(0.018f, 0.02f, 0.056f, 0.092f, 0.0125f, 0.0115f, 0.0095f, 0.012f);
        all.push(Toe{b + Vec3{0, 0.002f, 0.01f}, {b.x - 0.004f, low + 0.018f, b.z + 0.036f}, {b.x - 0.008f, low + 0.009f, b.z + 0.062f}, 0.0115f, 0.0105f, 0.0085f});
    } else if (paw) {
        toe(-0.030f, 0.020f, -0.036f, 0.048f, 0.018f, 0.0175f, 0.0155f, 0.004f), toe(-0.011f, 0.030f, -0.0125f, 0.066f, 0.0185f, 0.0185f, 0.0165f, 0.005f), toe(0.011f, 0.030f, 0.0135f, 0.065f, 0.0185f, 0.0185f, 0.0165f, 0.005f), toe(0.030f, 0.018f, 0.0385f, 0.044f, 0.018f, 0.0175f, 0.0155f, 0.004f);
    } else {
        toe(-0.026f, 0.022f, -0.046f, 0.078f, 0.0175f, 0.0170f, 0.0140f, 0.008f), toe(0.002f, 0.030f, 0.005f, 0.098f, 0.0190f, 0.0180f, 0.0145f, 0.010f), toe(0.028f, 0.020f, 0.056f, 0.074f, 0.0175f, 0.0170f, 0.0135f, 0.008f);
    }
    if (!leg.animal) {
        for (Toe& t : all) t.root = b + (t.root - b) * size, t.knuckle = Vec3{b.x, low, b.z} + (t.knuckle - Vec3{b.x, low, b.z}) * size, t.tip = Vec3{b.x, low, b.z} + (t.tip - Vec3{b.x, low, b.z}) * size, t.a *= size, t.b *= size, t.c *= size;
    }
    for (const Toe& t : all) blob.cone(t.root, t.knuckle, t.a, t.b, 0.007f), blob.cone(t.knuckle, t.tip, t.b, t.c, 0.005f), blob.cone(t.knuckle, t.knuckle, t.b * 1.12f, t.b * 1.12f, 0.004f);
    blob.cone(above, {0, 0, 0}, thick * 0.95f, (bird ? 0.021f : 0.032f) * big, 0.02f);
    Array<Vec4> bones;
    if (leg.animal) {
        const Vec3 half = lerp(Vec3{}, b, 0.52f);
        const f32 slim = bird ? 0.0145f : paw ? 0.025f : 0.0235f;
        blob.cone({0, 0.014f, 0.012f}, {0, -0.014f, 0.010f}, bird ? 0.018f : 0.025f, bird ? 0.015f : 0.021f, 0.018f); // the hock
        blob.cone({0, 0, 0}, half, bird ? 0.019f : 0.030f, slim, 0.02f), blob.cone(half, b, slim, bird ? 0.017f : 0.027f, 0.02f);
        if (!bird) blob.cone(b + Vec3{-0.014f, -0.004f, 0}, b + Vec3{0.014f, -0.004f, 0}, 0.024f, 0.024f, 0.015f);
        bones.push(Vec4{Vec3{}, bird ? 0.019f : 0.029f}), bones.push(Vec4{half, slim}), bones.push(Vec4{b + Vec3{0, 0.006f, 0.006f}, bird ? 0.017f : 0.027f});
    } else {
        // A heel, an arch and the ball
        const f32 heel = (bird ? 0.016f : 0.0285f) * size;
        blob.cone({0, -0.01f, 0.008f}, {0, ground + heel * 0.95f, 0.030f * size}, 0.028f * size, heel, 0.02f);
        blob.cone({0, -0.004f, -0.006f}, b + Vec3{0, 0.006f, 0.010f}, 0.032f * size, 0.027f * size, 0.02f, 0.92f);
        blob.cone({0, ground + heel, 0.024f * size}, b + Vec3{0.004f, 0, 0}, heel * 0.95f, 0.025f * size, 0.02f, 0.9f);
        if (!bird) blob.cone(b + Vec3{-0.020f * size, 0, 0}, b + Vec3{0.022f * size, 0, 0}, 0.026f * size, 0.025f * size, 0.015f, 0.9f);
        bones.push(Vec4{Vec3{0, -0.004f, 0.002f}, 0.034f * size}), bones.push(Vec4{Vec3{0, -0.030f * size, -0.006f}, 0.040f * size}), bones.push(Vec4{Vec3{0, lerp(-0.03f * size, b.y, 0.55f), lerp(-0.006f, b.z, 0.45f)}, 0.036f * size}), bones.push(Vec4{b + Vec3{0, 0.002f, 0.012f}, 0.036f * size});
    }
    const Vec3 end = b + Vec3{0, 0, -0.016f * size};
    bones.push(Vec4{end, bird ? 0.014f : 0.03f * size}), bones.push(Vec4{end + Vec3{0, 0, -0.008f}, 0.0f});
    shaper.use(hide);
    shank(shaper, blob, leg, bones.span(), ground, white);
    toes(shaper, blob, leg, all.span(), ground, front);
    shaper.use(horn);
    for (u32 i = 0; i < all.size(); ++i) {
        const Toe& t = all[i];
        const Vec3 flat = normalize(Vec3{t.tip.x - t.knuckle.x, 0.0f, t.tip.z - t.knuckle.z});
        Claw one{bird ? 0.034f : paw ? 0.010f : 0.027f, bird ? 1.05f : paw ? 0.6f : 1.0f, bird ? 1.05f : 0.5f};
        if (how.length > 0.0f) one.length *= clamp(how.length / 0.021f, 0.55f, 1.7f), one.width *= clamp(how.width / 0.92f, 0.8f, 1.2f);
        claw(shaper, t.tip + Vec3{0, t.c * 0.12f, 0} + flat * (t.c * 0.55f), normalize(flat + Vec3{0, 0.12f, 0}), {0, 1, 0}, t.c, one, claws, front);
    }
}

} // namespace

void growLimbs(const Making& making, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    const Claw how = clawOf(traits);
    if (how.length > 0.0f && open(making)) {
        Grown& out = grown.emplace();
        {
            Shaper shaper(out);
            shaper.use(stuffOf(making, "Horn"));
            Finger all[5];
            fingers(making.look.fists, traits.female(), all);
            const Mat4 wrist = inverse(making.made.inverseBind[characters::kWristR]); // in the space of the parts: settle() does the rest
            const f32 glove = making.outfit.bits & HidesHands ? 0.0035f : 0.0f;
            const Vec3 color = colorOf(traits.color("species.clawColor"));
            for (const f32 side : few(1.0f, -1.0f)) {
                shaper.side = side;
                for (const Finger& finger : all) claw(shaper, wrist.transformPoint(finger.tip), wrist.transformVector(finger.along), wrist.transformVector(finger.back), finger.radius + glove * 0.4f, how, color, tied(characters::kWristR), glove);
            }
        }
        settle(making, out, false);
    }
    if (!ownFeet(traits) || (making.look.noLegs)) return;
    Grown& out = grown.emplace();
    out.shaped = true;
    Shaper shaper(out);
    const render::MaterialId hide = skinOf(making, "Feet"), horn = stuffOf(making, "Horn");
    for (const f32 side : few(1.0f, -1.0f)) {
        Leg leg;
        legOf(making, side, leg);
        if (traits.isSpecies("cinderscale")) leg.around = skinPainted(making) ? 0.31415927f : 0.5f; // scales as small as those of the tail
        foot(shaper, making, leg, hide, horn);
        // The edge of a boot that is cut open
        const Choice* const worn = shoes(making.outfit);
        if (!worn || boundsOf(worn->kind, worn->version).max.y < 0.14f) continue;
        const StringView id = traits.choice("species.feet");
        shaper.use(making.library.material("LeatherDark"));
        if (id == "clawed" || id == "paws") shaper.torus({0.004f, (leg.ground + 0.028f) * 0.5f - 0.004f, -0.043f}, {0, 0.25f, -1.0f}, {1, 0, 0}, 0.046f, 0.050f, 0.0045f, Vec3{0.9f}, tied(leg.ankle), 24, 7);
        else if (!leg.animal) shaper.torus(leg.ring * 0.7f, leg.down, {1, 0, 0}, 0.050f, 0.054f, 0.0045f, Vec3{0.9f}, tied(leg.ankle), 24, 7);
    }
    // Their skin, for fur
    shaper.use(hide);
    geometry::Mesh skin = out.mesh;
    skin.indices.clear();
    for (const geometry::Submesh& part : out.mesh.submeshes) {
        for (u32 i = 0; part.material == 0 && i < part.indexCount; ++i) skin.indices.push(out.mesh.indices[part.firstIndex + i]);
    }
    seen().ownFeet.add(skin);
}

} // namespace nt::packs::models::beast
