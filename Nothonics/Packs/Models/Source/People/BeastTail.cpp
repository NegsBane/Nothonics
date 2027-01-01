#include "BeastKit.h"

// Tails: a curve from the lower back, in the space of the person, with eight joints along it. What people wear is cut around the
// root, and long clothes push it out.
namespace nt::packs::models::beast {

using characters::PersonKit;

namespace {

constexpr u32 kJoints = 8;
constexpr const char* kName = "tail";

struct Shape {
    const char* id;
    f32 slope;   // where it goes at first: radians above level
    Bends bends; // around x: more goes down
    f32 length;  // of its usual one
};
// The two peoples stand differently: heavy tails go down to the ground and along it, thin ones swing free
constexpr Shape kThin[] = {{"usual", -0.50f, {{2.3f, 0, 0}, {0.2f, 0, 0}, {-4.6f, 0, 0}}, 1.0f},     {"straight", -0.75f, {{0.1f, 0, 0}, {0.0f, 0, 0}, {-0.1f, 0, 0}}, 0.95f}, {"curled", -0.55f, {{1.2f, 0, 0}, {-3.2f, 0, 0}, {-13.0f, 0, 0}}, 1.15f},
                           {"low", -1.15f, {{0.7f, 0, 0}, {0.1f, 0, 0}, {-1.5f, 0, 0}}, 0.95f}, {"raised", 0.10f, {{-3.6f, 0, 0}, {-0.4f, 0, 0}, {5.6f, 0, 0}}, 1.0f}};
constexpr Shape kHeavy[] = {{"usual", -0.40f, {{1.5f, 0, 0}, {-0.2f, 0, 0}, {-2.2f, 0, 0}}, 1.0f},    {"straight", -0.62f, {{0.1f, 0, 0}, {0.0f, 0, 0}, {-0.2f, 0, 0}}, 0.95f}, {"curled", -0.35f, {{1.5f, 0, 0}, {-2.8f, 0, 0}, {-10.5f, 0, 0}}, 1.1f},
                            {"low", -0.95f, {{0.8f, 0, 0}, {-0.6f, 0, 0}, {-2.0f, 0, 0}}, 0.95f}, {"raised", 0.05f, {{-2.6f, 0, 0}, {-0.8f, 0, 0}, {4.0f, 0, 0}}, 1.0f}};

struct Kind {
    const char* id;
    f32 length, radius, taper; // of a thin one; heavy ones are thicker by themselves
};
constexpr Kind kKinds[] = {{"smooth", 1.0f, 1.0f, 0.95f}, {"spiked", 1.0f, 1.05f, 0.85f}, {"ridged", 1.0f, 1.1f, 0.85f}, {"club", 0.88f, 1.1f, 0.5f},   {"spade", 1.0f, 1.0f, 0.55f},   {"tufted", 0.95f, 0.9f, 0.45f}, {"furred", 0.88f, 0.9f, 0.5f},
                           {"forked", 0.95f, 1.0f, 0.75f}, {"rat", 1.12f, 0.72f, 0.75f}, {"finned", 1.0f, 1.0f, 0.8f}, {"feathered", 0.85f, 0.95f, 0.8f}, {"broad", 0.92f, 1.0f, 0.6f}};

struct Tail { // the one that was made last, for jewelry
    Array<Ring> rings;
    u32 first = 0;
};
Tail& tail() {
    static Tail one;
    return one;
}

Tie tieAt(f32 t, u32 first, f32 root) { // root: how much of the curve is inside of the body
    const f32 place = (t - root) / (1.0f - root) * static_cast<f32>(kJoints) - 0.5f;
    if (place <= -0.5f) return tied(characters::kHips);
    if (place < 0.0f) return between(tied(characters::kHips), tied(first), place + 1.0f);
    const u32 i = min(static_cast<u32>(place), kJoints - 1);
    return between(tied(first + i), tied(first + min(i + 1, kJoints - 1)), smoothstep(0.0f, 1.0f, place - static_cast<f32>(i)));
}

} // namespace

bool hasTail(const custom::Traits& traits) {
    const StringView id = traits.choice("species.tail");
    return !id.empty() && id != "none";
}

void tailJoints(const custom::Traits& traits, PersonKit& kit) {
    tail() = {};
    if (!hasTail(traits)) return;
    const f32 moves = traits.number("species.tailMoves"), heavy = traits.isSpecies("cinderscale") ? 1.0f : 0.0f;
    // (Each joint swings faster than people run, or eight in a row would be thrown about like a whip)
    addChain(kit, kName, characters::kHips, kJoints, {.stiffness = lerp(0.98f, lerp(0.92f, 0.95f, heavy), moves), .damping = lerp(0.95f, 0.9f, moves), .gravity = 0.0f, .wind = 0.35f * moves, .wag = moves * lerp(0.42f, 0.28f, heavy), .radius = lerp(0.03f, 0.05f, heavy)});
}

bool tailAt(f32 t, Spot& spot, f32& radius) {
    if (tail().rings.empty()) return false;
    const Ring ring = at(tail().rings.span(), t);
    spot.at = ring.at, spot.normal = ring.along, spot.tie = ring.tie, radius = max(ring.wide, ring.high);
    return true;
}

namespace {

// A hem of what they wear, where the tail comes out of it
void collar(Shaper& shaper, const Surface& worn, Span<const Ring> rings, f32 size) {
    constexpr u32 kAround = 28;
    Spot found[kAround];
    bool any = false, there[kAround] = {};
    for (u32 k = 0; k < kAround; ++k) {
        const f32 a = kTwoPi * static_cast<f32>(k) / static_cast<f32>(kAround);
        const auto place = [&](u32 r) { return rings[r].at + rings[r].side * (cos(a) * rings[r].wide * 1.03f) + rings[r].up * (sin(a) * rings[r].high * 1.03f); };
        // The last time that a line along it leaves the cloth
        for (u32 r = 0; r + 1 < rings.size() && rings[r].t < 0.5f; ++r) {
            const Vec3 from = place(r), way = place(r + 1) - from;
            const f32 far = length(way);
            Spot spot;
            if (far > 1e-5f && worn.look(from, way / far, far, spot, true)) found[k] = spot, there[k] = any = true;
        }
    }
    if (!any) return;
    for (u32 k = 0; k < kAround; ++k) { // small gaps are bridged
        if (there[k]) continue;
        for (u32 d = 1; d < kAround / 2; ++d) {
            const u32 a = (k + d) % kAround, b = (k + kAround - d) % kAround;
            if (there[a] || there[b]) {
                found[k] = found[there[a] ? a : b];
                break;
            }
        }
    }
    Vec3 middle{};
    for (const Spot& spot : found) middle += spot.at / static_cast<f32>(kAround);
    Array<Point> points;
    // From the tail outwards: up its side, a round hem, and flat down on the cloth
    constexpr f32 kOut[] = {-0.2f, 0.1f, 0.55f, 1.05f, 1.35f, 1.45f}, kUp[] = {-0.3f, 0.65f, 1.0f, 0.75f, 0.2f, -0.3f};
    for (u32 k = 0; k <= kAround; ++k) {
        const Spot &here = found[k % kAround], &before = found[(k + kAround - 1) % kAround], &after = found[(k + 1) % kAround];
        const Vec3 at = (before.at + here.at * 2.0f + after.at) * 0.25f, n = normalize(before.normal + here.normal * 2.0f + after.normal), out = normalize((at - middle) - n * dot(at - middle, n));
        const f32 even = 1.0f + 0.12f * sin(static_cast<f32>(k) * 1.9f);
        for (u32 r = 0; r < 6; ++r) {
            Point p;
            p.at = at + out * (kOut[r] * size * even) + n * (kUp[r] * size * 0.62f);
            p.color = Vec3{r == 0 || r == 5 ? 0.45f : r == 2 ? 0.9f : 0.78f}, p.uv = {static_cast<f32>(k) * 0.01f, static_cast<f32>(r) * 0.008f}, p.tie = here.tie;
            points.push(p);
        }
    }
    // Columns go along it, so rows are the places around
    Array<Point> turnedOver;
    for (u32 r = 0; r < 6; ++r) {
        for (u32 k = 0; k <= kAround; ++k) turnedOver.push(points[k * 6 + 5 - r]);
    }
    Array<Point> facing; // seen from outside
    const Vec3 test = cross(turnedOver[1].at - turnedOver[0].at, turnedOver[kAround + 1].at - turnedOver[0].at);
    const bool well = dot(test, normalize(found[0].at - middle) + found[0].normal) > 0.0f;
    for (u32 r = 0; r < 6; ++r) {
        for (u32 k = 0; k <= kAround; ++k) facing.push(turnedOver[r * (kAround + 1) + (well ? k : kAround - k)]);
    }
    shaper.sheet(facing.span(), kAround, true);
}

} // namespace

void growTail(const Making& making, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    PersonKit& kit = making.kit;
    const u32 first = findChain(kit, kName);
    if (first == animation::kNoJoint) return;
    const Seen& all = seen();
    const bool heavy = traits.isSpecies("cinderscale");
    const StringView id = traits.choice("species.tail"), bent = traits.choice("species.tailShape");
    const Kind* kind = &kKinds[0];
    for (const Kind& one : kKinds) kind = StringView(one.id) == id ? &one : kind;
    const Shape* shape = heavy ? &kHeavy[0] : &kThin[0];
    for (u32 i = 0; i < 5; ++i) shape = StringView((heavy ? kHeavy : kThin)[i].id) == bent ? &(heavy ? kHeavy : kThin)[i] : shape;

    // The back of the person with all that is worn there
    Surface back, cloth;
    const Aabb behind{{-0.16f, 0.0f, 0.0f}, {0.16f, 1.2f, 0.5f}};
    shaped(making, all.trunk, behind, back), shaped(making, all.over, behind, cloth), shaped(making, all.under, behind, cloth);
    const Vec3 hips = bindPlace(kit, characters::kHips);
    // (A thicker one grows lower, so that its upper side stays below the waist)
    const f32 height = hips.y + (heavy ? -0.012f - 0.030f * max(traits.share("species.tailWidth"), 0.0f) : 0.012f);
    Spot skin, worn;
    skin.at = {0.0f, height, hips.z + 0.105f};
    const bool bare = back.look({0.0f, height, hips.z}, {0, 0, 1}, 0.6f, skin, true), dressed = cloth.look({0.0f, height, hips.z}, {0, 0, 1}, 0.6f, worn, true);
    if (!bare && dressed) skin.at = worn.at - Vec3{0, 0, 0.012f};

    const f32 longer = traits.share("species.tailLength"), wider = traits.share("species.tailWidth"), size = hips.y / 0.96f;
    const f32 length = (heavy ? 1.02f : 1.0f) * kind->length * shape->length * size * (longer > 0.0f ? 1.0f + 0.4f * longer : 1.0f + 0.5f * longer);
    const f32 radius = (heavy ? 0.056f : 0.0235f) * kind->radius * size * (wider > 0.0f ? 1.0f + 0.5f * wider : 1.0f + 0.4f * wider);
    const f32 sunk = (heavy ? 0.085f : 0.055f) * size, root = sunk / (length + sunk);

    Array<Ring> rings;
    const Vec3 along{0.0f, sin(shape->slope), cos(shape->slope)};
    sweep(skin.at - along * sunk, along, {0, 1, 0}, length + sunk, shape->bends, heavy ? 40 : id == "rat" ? 88 : 44, rings);
    // Never into the ground, and out of long clothes and legs. A place that has to give way takes those after it with it
    Vec3 moved{};
    for (u32 i = 1; i < rings.size(); ++i) {
        const f32 t = rings[i].t, r = radius * pow(1.0f - t, kind->taper) + 0.006f;
        Vec3 p = rings[i].at + moved;
        Spot edge;
        if (t > root && cloth.look({0.0f, p.y, hips.z}, {0, 0, 1}, 1.2f, edge, true) && p.z < edge.at.z + r * 1.1f + 0.01f && t > root + 0.05f) p.z = lerp(p.z, edge.at.z + r * 1.1f + 0.01f, smoothstep(root + 0.05f, root + 0.15f, t));
        const f32 ground = r + (heavy ? 0.022f : 0.05f), low = 0.10f * size;
        if (p.y < ground + low) { // it lies down softly
            const f32 k = max((ground + low - p.y) / low, 0.0f);
            p.y = ground + low / (1.0f + k + k * k);
        }
        moved = p - rings[i].at;
        rings[i].at = p;
    }
    frames(rings, {0, 1, 0});
    const bool broad = id == "broad", club = id == "club", furred = id == "furred";
    for (Ring& ring : rings) {
        const f32 t = ring.t, free = saturate((t - root) / (1.0f - root));
        // Broad where it grows out of the back
        f32 r = radius * max(pow(1.0f - free, kind->taper), free < 1.0f ? 0.0016f / radius : 0.0f) * (1.0f + (heavy ? 0.24f : 0.4f) * exp(-square((t - root) * (length + sunk) / (radius * 1.2f)))) * smoothstep(-0.7f * root, root, t);
        if (club) r = max(r, radius * 0.52f * (1.0f - smoothstep(0.97f, 1.0f, free))) * (1.0f + 1.25f * exp(-square((free - 0.92f) * 13.0f)));
        ring.wide = r * (heavy ? 0.92f : 1.0f), ring.high = r;
        if (broad) {
            const f32 flat = smoothstep(0.08f, 0.45f, free);
            const f32 end = sqrt(max(1.0f - pow(free, 7.0f), 0.0f));
            ring.wide = lerp(r, radius * 1.75f * end, flat), ring.high = lerp(r, radius * 0.36f * end, flat);
        }
        ring.tie = tieAt(t, first, root);
    }
    tail().rings = rings, tail().first = first;
    // The joints: evenly from the skin to the tip
    Vec3 places[kJoints];
    for (u32 i = 0; i < kJoints; ++i) places[i] = at(rings.span(), root + (1.0f - root) * static_cast<f32>(i) / static_cast<f32>(kJoints)).at;
    placeChain(kit, first, {places, kJoints});

    Grown& out = grown.emplace();
    out.shaped = true;
    {
    Shaper shaper(out);
    const bool own = traits.on("species.tailOwnColor");
    const render::MaterialId hide = own ? making.library.material(heavy ? "Scales" : "Skin", traits.color("species.tailColor")) : skinOf(making, "Tail"), horn = stuffOf(making, "Horn");
    const Vec3 body = own ? colorOf(traits.color("species.tailColor")) : skinColor(making), hornColor = colorOf(traits.color("species.hornColor")), white{1.0f};
    const u32 seed = traits.seed();
    const auto free = [&](f32 t) { return root + (1.0f - root) * t; }; // of what is outside
    // (So much of the picture that its scales are some 7 mm wide at the root, and meet below: once around for that of the painters of
    // skin (PersonSkin.slang), two of the library's)
    shaper.use(hide), shaper.turns = heavy ? skinPainted(making) && !own ? 0.62831853f : 1.0f : 0.0f;
    const u32 sides = heavy ? 18 : 12;
    // The skin: darker folds at the root, and what each kind has
    const auto flesh = [&](Span<const Ring> all_) {
        shaper.tube(all_, sides, [&](u32 r, f32 angle, Vec3& color) {
            const f32 t = saturate((all_[r].t - root) / (1.0f - root));
            f32 o = 1.0f;
            color = white * (0.92f + 0.08f * sin(angle));
            if (heavy && !broad) { // a keel on top, flat below
                o += 0.10f * pow(max(sin(angle), 0.0f), 4.0f) - 0.10f * pow(max(-sin(angle), 0.0f), 3.0f);
                color = color * (1.0f - 0.12f * smoothstep(0.3f, 0.9f, -sin(angle)));
            }
            if (id == "rat") {
                const f32 way = t * 20.0f;
                o += 0.05f * sin(way * kTwoPi), color = color * (0.86f + 0.14f * cos(way * kTwoPi));
            }
            if (club) { // knobs on the end
                const f32 k = smoothstep(0.8f, 0.9f, t);
                o += k * 0.16f * rough({cos(angle) * 2.0f, sin(angle) * 2.0f, t * 22.0f}), color = color * (1.0f - 0.25f * k * (0.5f + 0.5f * rough({cos(angle) * 5.0f, sin(angle) * 5.0f, t * 50.0f})));
            }
            if (!heavy && !own) color = mix(color, color * 0.62f, smoothstep(0.75f, 1.0f, t)); // darker towards the tip
            return o;
        });
    };
    if (id == "forked") {
        // Two points from one root
        Array<Ring> stem;
        const f32 parts = free(0.60f);
        for (const Ring& ring : rings) {
            if (ring.t <= parts) stem.push(ring);
        }
        flesh(stem.span());
        const Ring start = stem.back();
        for (const f32 side : few(1.0f, -1.0f)) {
            Array<Ring> half;
            for (const Ring& ring : rings) {
                if (ring.t < start.t - 1e-4f) continue;
                Ring r = ring;
                const f32 t = (ring.t - start.t) / (1.0f - start.t);
                r.at += r.side * (side * radius * (0.32f + 3.6f * pow(t, 1.3f)) * (1.0f - 0.25f * t)) * (longer > 0.0f ? 1.0f + longer * 0.3f : 1.0f), r.wide = r.high = start.wide * 0.74f * max(pow(1.0f - t, 0.7f), t < 1.0f ? 0.06f : 0.0f), half.push(r);
            }
            Ring lap = half[0]; // begins inside the stem
            lap.at -= lap.along * start.wide * 0.8f, lap.at -= lap.side * (side * start.wide * 0.1f);
            Array<Ring> whole;
            whole.push(lap);
            for (const Ring& ring : half) whole.push(ring);
            frames(whole, start.up);
            for (u32 i = 0; i < whole.size(); ++i) whole[i].t = i ? half[i - 1].t : half[0].t;
            flesh(whole.span());
        }
    } else flesh(rings.span());

    shaper.turns = 0.0f;

    // What stands on it
    const auto spike = [&](f32 t, f32 angle, f32 length_, f32 radius_, f32 lean, Vec3 color) {
        const Ring r = at(rings.span(), free(t));
        const Vec3 up = r.side * cos(angle) + r.up * sin(angle), way = normalize(up + r.along * lean), foot = r.at + r.side * (cos(angle) * r.wide * 0.8f) + r.up * (sin(angle) * r.high * 0.8f);
        Array<Ring> thorn;
        sweep(foot, way, r.along, length_, Bends{{}, normalize(cross(way, r.along)) * 0.5f, normalize(cross(way, r.along)) * 0.9f}, 6, thorn);
        for (Ring& ring : thorn) {
            const f32 taper = pow(1.0f - ring.t, 0.8f);
            ring.wide = radius_ * 0.6f * taper, ring.high = radius_ * taper, ring.color = color * (0.6f + 0.5f * ring.t), ring.tie = r.tie;
        }
        shaper.tube(thorn.span(), 7);
    };
    if (id == "ridged" || (heavy && id == "smooth")) {
        shaper.use(horn);
        // A comb of plates along the back of it, highest a hand behind the root
        const u32 count = id == "smooth" ? 0 : heavy ? 17 : 22;
        for (u32 i = 0; i < count; ++i) {
            const f32 t = 0.05f + 0.88f * static_cast<f32>(i) / static_cast<f32>(count - 1), high = radius * (heavy ? 0.62f : 0.95f) * (0.45f + 0.75f * sin(kPi * pow(t, 0.6f))) * (1.0f - 0.45f * t);
            spike(t, kHalfPi, high + at(rings.span(), free(t)).high * 0.25f, high * 0.62f, 0.75f, mix(hornColor, body, 0.35f));
        }
    } else if (id == "spiked") {
        shaper.use(horn);
        const u32 count = heavy ? 9 : 11;
        for (u32 i = 0; i < count; ++i) {
            const f32 t = 0.08f + 0.74f * static_cast<f32>(i) / static_cast<f32>(count - 1), long_ = radius * (heavy ? 1.15f : 1.7f) * (1.0f - 0.5f * t);
            for (const f32 side : few(0.42f, -0.42f)) spike(t + (side > 0.0f ? 0.0f : 0.025f), kHalfPi + side, long_, long_ * 0.23f, 0.55f, hornColor);
        }
        for (u32 i = 0; i < 4; ++i) spike(i < 2 ? 0.88f : 0.95f, i % 2 ? 0.25f : kPi - 0.25f, radius * (heavy ? 2.4f : 3.0f), radius * (heavy ? 0.34f : 0.42f), 0.9f, hornColor);
    } else if (club) {
        shaper.use(horn);
        for (u32 i = 0; i < 9; ++i) {
            const f32 a = kTwoPi * static_cast<f32>(i) / 9.0f * 2.0f, t = 0.88f + 0.075f * static_cast<f32>(i % 3) / 2.0f;
            spike(t, a, radius * 0.75f, radius * 0.38f, 0.1f, hornColor);
        }
    } else if (id == "spade") {
        // A leaf like the head of an arrow, lying flat
        shaper.use(hide);
        const Ring end = at(rings.span(), 0.955f);
        const f32 long_ = 0.125f * size * (0.8f + 0.2f * radius / 0.0235f), wide = 0.047f * size * (0.6f + 0.4f * radius / 0.0235f);
        for (const f32 face : few(1.0f, -1.0f)) {
            constexpr u32 kRows = 12, kAcross = 8;
            Array<Point> points;
            for (u32 r = 0; r <= kRows; ++r) {
                const f32 t = static_cast<f32>(r) / static_cast<f32>(kRows);
                // Two barbs that point back, then a long point
                const f32 half = t < 0.24f ? wide * smoothstep(0.0f, 0.24f, t) : wide * pow(1.0f - (t - 0.24f) / 0.76f, 0.85f) * (1.0f - 0.18f * sin(kPi * (t - 0.24f) / 0.76f));
                for (u32 k = 0; k <= kAcross; ++k) {
                    const f32 s = (static_cast<f32>(k) / static_cast<f32>(kAcross) * 2.0f - 1.0f) * face;
                    const f32 thick = radius * 0.24f * (1.0f - s * s) * (1.0f - 0.8f * t) * (t > 0.0f ? 1.0f : 0.0f), back_ = t < 0.4f ? abs(s) * abs(s) * long_ * 0.2f * (1.0f - t / 0.4f) : 0.0f;
                    Point p;
                    p.at = end.at + end.along * (t * long_ - back_) + end.side * (s * half) + end.up * (thick * face + 0.012f * size * t * t), p.color = Vec3{0.62f - 0.12f * t + 0.1f * (1.0f - abs(s))}, p.uv = {s * 0.1f, t * 0.2f}, p.tie = end.tie;
                    points.push(p);
                }
            }
            // `side` × `along` looks down: turned over for the upper face
            Array<Point> seenFrom;
            for (u32 r = 0; r <= kRows; ++r) {
                for (u32 k = 0; k <= kAcross; ++k) seenFrom.push(points[r * (kAcross + 1) + kAcross - k]);
            }
            shaper.sheet(seenFrom.span(), kAcross, false);
        }
    } else if (id == "finned") {
        // Skin between rays: a comb above, a lower one below, and a fluke at the end
        shaper.use(hide);
        const auto fin = [&](f32 from, f32 to, f32 way, f32 high, f32 point) {
            const u32 across = max(12u, static_cast<u32>((to - from) * 60.0f));
            constexpr u32 kRows = 3;
            Array<Point> points;
            for (u32 r = 0; r <= kRows; ++r) {
                for (u32 k = 0; k <= across; ++k) {
                    const f32 s = static_cast<f32>(k) / static_cast<f32>(across), t = static_cast<f32>(r) / static_cast<f32>(kRows), ray = s * static_cast<f32>(across) / 3.0f, edge = 1.0f - abs(ray - floor(ray + 0.5f)) * 2.0f;
                    const Ring c = at(rings.span(), free(lerp(from, to, s)));
                    const f32 tall = high * pow(max(sin(kPi * saturate(lerp(0.04f, 1.0f, pow(s, point)))), 0.0f), 0.7f) * (0.86f + 0.14f * edge);
                    Point p;
                    p.at = c.at + c.up * (way * (c.high * 0.85f + tall * t)) + c.along * (tall * t * 0.55f) + c.side * (0.0025f * (edge - 0.5f)), p.color = Vec3{mix(Vec3{0.95f}, Vec3{0.55f}, t).x * (0.72f + 0.28f * edge)}, p.uv = {s * (to - from) * length, t * high}, p.tie = c.tie;
                    points.push(p);
                }
            }
            shaper.sheet(points.span(), across, false, true);
        };
        fin(0.03f, 0.8f, 1.0f, radius * (heavy ? 1.15f : 1.9f), 0.7f), fin(0.35f, 0.8f, -1.0f, radius * (heavy ? 0.6f : 1.0f), 1.0f);
        fin(0.72f, 1.0f, 1.0f, radius * (heavy ? 1.7f : 2.8f), 1.6f), fin(0.72f, 1.0f, -1.0f, radius * (heavy ? 1.5f : 2.4f), 1.6f);
    } else if (broad) {
        shaper.use(horn);
        // Knobs along both edges
        for (u32 i = 0; i < 12; ++i) {
            const f32 t = 0.3f + 0.62f * static_cast<f32>(i) / 11.0f;
            for (const f32 a : few(0.0f, kPi)) spike(t, a, radius * 0.6f, radius * 0.3f, 0.9f, mix(hornColor, body, 0.3f));
        }
    } else if (id == "tufted" || furred) {
        // (Drawn styles take the color of hair from its material. The points of dark locks are lighter.)
        const u32 fur = furred || traits.number("species.fur") > 0.0f ? traits.color("species.furColor") : traits.color("hair.color");
        shaper.use(making.library.material("Hair", fur));
        bool pale = false;
        const u32 count = furred ? 190 : 64;
        for (u32 i = 0; i < count; ++i) {
            const f32 share = (static_cast<f32>(i) + chance(seed, 500 + i)) / static_cast<f32>(count), t = furred ? lerp(0.0f, 0.985f, pow(share, 0.85f)) : lerp(0.86f, 0.99f, share), a = static_cast<f32>(i) * 2.39996f;
            if (furred && !pale && t > 0.84f) pale = true, shaper.use(making.library.material("Hair", 0xEDE4D4)); // like that of a fox
            const Ring r = at(rings.span(), free(t));
            const Vec3 way = r.side * cos(a) + r.up * sin(a);
            // Fuller in the middle, and pointed at the end
            const f32 full = furred ? 0.35f + 0.65f * sin(kPi * pow(t, 0.8f)) : 1.0f, light = 0.85f + 0.3f * chance(seed, 800 + i);
            Shaper::Plume f;
            f.at = r.at + way * (r.wide * 0.6f), f.above = way, f.along = normalize(r.along + way * (furred ? 0.62f * full : 0.5f * (1.0f - share)));
            f.length = (furred ? 0.13f * (0.6f + 0.5f * full) : 0.115f * (0.8f + 0.4f * chance(seed, 900 + i))) * size, f.width = (furred ? 0.040f : 0.020f) * size, f.bend = furred ? -0.55f : -0.35f, f.tie = f.end = r.tie;
            f.color = white * (light * 0.75f), f.tip = white * light;
            shaper.facing = way, shaper.faces = 0.55f;
            shaper.lock(f);
        }
        shaper.faces = 0.0f;
    } else if (id == "feathered") {
        shaper.use(stuffOf(making, "Feathers"));
        const Vec3 a = colorOf(traits.color("species.featherColor")), b = colorOf(traits.color("species.featherTip"));
        const f32 long_ = 1.0f + 0.4f * traits.share("species.featherLength");
        for (u32 i = 0; i < 13; ++i) { // rows from the middle to the end, on top and at both sides
            const f32 share = static_cast<f32>(i) / 12.0f, t = lerp(0.30f, 0.97f, share);
            const Ring r = at(rings.span(), free(t));
            for (i32 k = -2; k <= 2; ++k) {
                const f32 s = static_cast<f32>(k) / 2.0f;
                Shaper::Plume f;
                f.at = r.at + r.side * (s * r.wide * 0.7f) + r.up * (r.high * (0.75f - 0.75f * abs(s))), f.above = normalize(r.up + r.side * s * 0.5f), f.along = normalize(r.along + r.side * (s * lerp(0.55f, 0.85f, share)) + r.up * 0.12f);
                f.length = size * long_ * lerp(0.13f, 0.36f, share * share) * (1.0f - 0.14f * abs(s)), f.width = size * lerp(0.05f, 0.075f, share), f.bend = 0.25f, f.point = 0.35f, f.color = a * (0.8f + 0.25f * chance(seed, 700 + i * 5 + static_cast<u32>(k + 2))), f.tip = b, f.tie = f.end = r.tie, f.fine = true;
                shaper.feather(f);
            }
        }
    }
    // Clothes end around it
    if (!cloth.empty()) {
        shaper.use(making.library.material("Linen", all.clothed ? making.look.trim : 0xFFFFFF));
        collar(shaper, cloth, rings.span(), (heavy ? 0.011f : 0.0075f) * size);
    }
    }
}

} // namespace nt::packs::models::beast
