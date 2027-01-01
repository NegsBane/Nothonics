#include "BeastKit.h"

// Jewelry in the skin, on horns and on the tail: small things of metal, bone, wood and glass at places that are found on the
// face as it is, whatever its shape.
namespace nt::packs::models::beast {

namespace {

// Where a piece sits. `hang` is where things that dangle go, `across` how a bar lies
struct Place {
    Spot spot;
    Vec3 across{1, 0, 0};
    bool rim = false;     // of an ear: rings go around it
    f32 around = 0.0f;    // on a horn or a tail: how thick that is there
};

// A place on the skin of the face as it finally is. shift: meters on the face as it was modeled
bool onFace(const Making& making, face::Spot plain, Vec3 shift, Place& place) {
    if (lengthSquared(shift) > 0.0f) {
        const Vec3 wanted = plain.at + shift;
        face::Spot moved;
        if (face::onSkin(making, wanted + plain.out * 0.03f, wanted - plain.out * 0.02f, moved)) plain = moved;
    }
    const Vec3 out = plain.out, a = normalize(cross(abs(out.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, out)), b = cross(out, a), to = face::moved(making, plain.at);
    const Vec3 turns = cross(face::moved(making, plain.at + a * 0.003f) - to, face::moved(making, plain.at + b * 0.003f) - to);
    place.spot = {to, lengthSquared(turns) > 1e-16f ? normalize(turns) : out, tied(characters::kHead), 0.0f};
    // The net of the head has its own way between its points
    Spot skin;
    if (seen().head.look(to + place.spot.normal * 0.006f, -place.spot.normal, 0.014f, skin)) place.spot.at = skin.at;
    return true;
}

bool onEar(const Making& making, f32 side, f32 t, Place& place) {
    face::EarSpot ear;
    if (!face::onEar(making, side, t, ear)) return false;
    // Through it, a little inside of its edge
    place.rim = true, place.across = ear.along, place.spot = {ear.at - ear.out * 0.0022f, ear.out, tied(characters::kHead), 0.0f};
    // At a tip rings and cuffs go around the leaf itself
    if (t > 0.97f) place.across = ear.out, place.spot.normal = ear.along * (ear.along.y > 0.0f ? -1.0f : 1.0f), place.spot.at = ear.at - ear.out * 0.0055f + place.spot.normal * 0.0008f;
    return true;
}

bool find(const Making& making, StringView where, f32 side, f32 y, Place& place) {
    const Seen& all = seen();
    if (where == "lobe") return onEar(making, side, max(0.0f, 0.20f * y), place);
    if (where == "helix") return onEar(making, side, clamp(0.62f + 0.22f * y, 0.3f, 0.92f), place);
    if (where == "tip") return onEar(making, side, 1.0f - 0.10f * max(-y, 0.0f) - (y < 0.0f ? 0.03f : 0.0f), place);
    if (where == "navel" || where == "collar") {
        if (all.trunk.empty() || (making.outfit.bits & HidesTorso)) return false;
        place.across = where == "navel" ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        const Vec3 from = where == "navel" ? Vec3{0, 1.062f + 0.02f * y, 0.02f} : Vec3{side * (0.075f + 0.03f * y), 1.41f, 0.0f}, way = where == "navel" ? Vec3{0, 0, -1} : normalize(Vec3{0, 0.42f, -1});
        // (The front of the trunk is in two pieces)
        Spot other;
        bool found = all.trunk.look(from, way, 0.3f, place.spot, true);
        if (all.limbs.look(from, way, 0.3f, other, true) && (!found || other.far > place.spot.far)) place.spot = other, found = true;
        Spot linen; // not under the band on the chest
        return found && !(all.under.look({place.spot.at.x, place.spot.at.y, 0.0f}, {0, 0, -1}, 0.4f, linen, true) && linen.at.z < place.spot.at.z);
    }
    if (all.head.empty()) return false;
    face::Spot plain;
    if (where == "tongue") {
        if (!face::onTongue(making, plain)) return false; // behind closed lips
        place.spot = {plain.at, plain.out, tied(characters::kHead), 0.0f};
        return true;
    }
    if (where == "lip") {
        const face::Face f = face::faceOf(making.traits);
        const Vec3 at = lerp(f.lips[3], f.lipLow[3], 0.85f) + Vec3{0, 0.004f * y, 0}, from{at.x * side * 1.4f, at.y - 0.01f, at.z - 0.06f};
        return face::onSkin(making, from, {at.x * side, at.y, at.z}, plain) && onFace(making, plain, {}, place);
    }
    struct Known {
        const char* id;
        face::Place place;
        f32 reach; // how far `y` shifts it
        Vec3 across;
    };
    static constexpr Known kKnown[] = {{"nostril", face::Place::NoseWing, 0.003f, {0, 0, 1}}, {"septum", face::Place::Septum, 0.0f, {1, 0, 0}}, {"noseBridge", face::Place::NoseBridge, 0.007f, {1, 0, 0}}, {"brow", face::Place::BrowEnd, 0.005f, {0.35f, 1, 0}}, {"lipMiddle", face::Place::LipLower, 0.004f, {1, 0, 0}},
                                       {"chin", face::Place::Chin, 0.006f, {1, 0, 0}}, {"cheeks", face::Place::Cheek, 0.012f, {1, 0, 0}}};
    for (const Known& known : kKnown) {
        if (where != known.id) continue;
        place.across = Vec3{known.across.x * side, known.across.y, known.across.z};
        if (!face::onSkin(making, known.place, side, plain) || !onFace(making, plain, {0, known.reach * y, 0}, place)) return false;
        // Through the wall between the nostrils, and seen below it
        if (where == "septum") place.spot.normal = normalize(Vec3{0, -0.9f, -0.42f}), place.spot.at.y += 0.0012f;
        return true;
    }
    return false;
}

struct Metal {
    render::MaterialId material;
    Vec3 color;
};
Metal metalOf(const Making& making, const custom::Layer& layer) {
    const StringView id = custom::textOf(layer, "material");
    const bool own = custom::numberOf(layer, "ownColor") != 0.0f;
    const Vec3 color = own ? colorOf(custom::colorOf(layer, "color")) : Vec3{1.0f};
    // Colored metal is silver with a color; the others take it as it is
    const char* const name = id == "bone" ? "Bone" : id == "wood" ? own ? "WoodPale" : "WoodDark" : id == "glass" ? "Glaze" : own ? "Silver" : id == "silver" ? "Silver" : id == "copper" ? "Copper" : id == "steel" ? "Steel" : id == "black" ? "Iron" : "Gold";
    return {making.library.material(name), id == "glass" && !own ? Vec3{0.35f, 0.62f, 0.66f} : id == "black" && !own ? Vec3{0.35f} : color};
}

// A cut stone with its table towards `out`
void gem(Shaper& shaper, Vec3 at, Vec3 out, f32 size, Vec3 color, const Tie& tie) {
    out = normalize(out);
    const Vec3 a = normalize(cross(abs(out.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, out)), b = cross(out, a);
    constexpr u32 kFaces = 8;
    constexpr f32 kWide[] = {0.45f, 1.0f, 0.62f, 0.0f}, kUp[] = {-0.4f, 0.15f, 0.62f, 0.64f};
    for (u32 r = 0; r < 3; ++r) {
        for (u32 k = 0; k < kFaces; ++k) {
            const auto point = [&](u32 row, u32 column) {
                const f32 angle = kTwoPi * (static_cast<f32>(column) + (row % 2 ? 0.5f : 0.0f)) / static_cast<f32>(kFaces);
                Point p;
                p.at = at + (a * cos(angle) + b * sin(angle)) * (kWide[row] * size) + out * (kUp[row] * size);
                p.color = color * (0.55f + 0.55f * chance(k * 7 + r, 9)), p.tie = tie, p.uv = {0.1f, 0.1f};
                return p;
            };
            const auto flat = [&](const Point& p, const Point& q, const Point& s) {
                Vec3 n = cross(q.at - p.at, s.at - p.at);
                if (lengthSquared(n) < 1e-18f) return;
                const bool outside = dot(n, p.at - at + out * (0.1f * size)) > 0.0f;
                n = normalize(n) * (outside ? 1.0f : -1.0f);
                if (outside) shaper.triangle(p, q, s, n);
                else shaper.triangle(p, s, q, n);
            };
            flat(point(r, k), point(r, k + 1), point(r + 1, k)), flat(point(r, k + 1), point(r + 1, k + 1), point(r + 1, k));
        }
    }
}

// One piece, about as large as they are in life; `s` makes it larger
void piece(Shaper& shaper, const Making& making, const custom::Layer& layer, const Place& place, f32 side, const Vec3* ear) {
    const StringView id = custom::textOf(layer, "jewelry");
    const Metal metal = metalOf(making, layer);
    const Vec3 at = place.spot.at, n = place.spot.normal, down = normalize(Vec3{0, -1, 0} + n * 0.12f), stone = colorOf(custom::colorOf(layer, "gem"));
    const f32 s = clamp(custom::numberOf(layer, "size", 1.0f), 0.3f, 3.0f), m = 0.001f * s;
    const Tie& tie = place.spot.tie;
    const auto use = [&] { shaper.use(metal.material); };
    use();
    // Rings lie in a plane with the way out of the skin, seen from in front and from the side
    // (those in an ear go around its edge, large ones hang down from it)
    const Vec3 lies = place.rim ? id == "hoop" ? normalize(cross(n, normalize(Vec3{side * 0.55f, 0.0f, -0.83f}))) : place.across : normalize(cross(n, abs(n.y) > 0.8f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}));
    if (place.around > 0.0f) { // on a horn or a tail
        const f32 r = place.around;
        const Vec3 out = normalize(Vec3{0, 0, -1} - n * dot(Vec3{0, 0, -1}, n)), low = normalize(Vec3{0, -1, 0} - n * dot(Vec3{0, -1, 0}, n));
        if (id == "ring" || id == "smallRing" || id == "hoop") return shaper.torus(at, n, out, r * 1.07f + m, r * 1.07f + m, (id == "hoop" ? 2.6f : id == "ring" ? 1.9f : 1.2f) * m, metal.color, tie, 26, 8);
        if (id == "cuff" || id == "plug" || id == "bar") {
            for (const f32 k : few(-1.0f, 1.0f)) shaper.torus(at + n * (4.5f * m * k), n, out, r * 1.08f + m, r * 1.08f + m, 1.5f * m, metal.color, tie, 26, 7);
            Array<Ring> band;
            for (const f32 k : few(-1.0f, -0.4f, 0.4f, 1.0f)) {
                Ring ring;
                ring.at = at + n * (4.5f * m * k), ring.along = n, ring.side = cross(low, n), ring.up = cross(n, ring.side), ring.wide = ring.high = r * 1.09f + 0.6f * m, ring.color = metal.color * 0.85f, ring.tie = tie;
                band.push(ring);
            }
            return shaper.tube(band.span(), 20);
        }
        // The others hang on a ring
        shaper.torus(at, n, out, r * 1.07f + m, r * 1.07f + m, 1.2f * m, metal.color, tie, 24, 7);
        Place edge = place;
        edge.around = 0.0f, edge.spot.at = at + low * (r * 1.1f + m), edge.spot.normal = low;
        if (id == "stud" || id == "gem" || id == "spike") edge.spot.at = at + out * (r * 1.1f + m), edge.spot.normal = out;
        return piece(shaper, making, layer, edge, side, nullptr);
    }
    const auto hook = [&](Vec3 from) { // a small ring that something hangs on; its lowest place
        shaper.torus(from + (place.rim ? n : down) * (1.6f * m), lies, down, 2.4f * m, 2.4f * m, 0.45f * m, metal.color, tie, 14, 5);
        return from + (place.rim ? n : down) * (1.6f * m) + down * (2.6f * m);
    };
    if (id == "stud") {
        shaper.ball(at + n * (0.8f * m), Vec3{2.3f * m}, metal.color, tie, 12);
    } else if (id == "ring" || id == "smallRing" || id == "hoop") {
        const f32 r = (id == "hoop" ? 15.0f : id == "ring" ? 6.0f : 3.9f) * m, thick = (id == "hoop" ? 1.0f : id == "ring" ? 0.95f : 0.75f) * m;
        // An ear or a lip is inside of it; what hangs, hangs down
        const Vec3 way = place.rim ? normalize(n + down * (id == "hoop" ? 1.4f : 0.7f)) : normalize(n * 0.6f + down * 0.8f);
        const Vec3 axis = place.rim ? lies : normalize(cross(way, n) + lies * 1e-3f);
        shaper.torus(at + way * (r * (place.rim ? 0.86f : 0.55f)), axis, way, r, r, thick, metal.color, tie, id == "hoop" ? 34 : 22, 7);
        if (id == "ring") shaper.ball(at + way * (r * (place.rim ? 0.86f : 0.55f) + r), Vec3{1.7f * m}, metal.color, tie, 8);
    } else if (id == "bar") {
        // Two balls with a rod between, on or through the skin
        const Vec3 way = normalize(place.across - n * dot(place.across, n)), a = at + way * (5.0f * m) + n * (0.9f * m), b = at - way * (5.0f * m) + n * (0.9f * m);
        shaper.ball(a, Vec3{1.9f * m}, metal.color, tie, 10), shaper.ball(b, Vec3{1.9f * m}, metal.color, tie, 10);
        shaper.cone(a, b, 0.7f * m, 0.7f * m, metal.color, tie, 7);
    } else if (id == "drop") {
        const Vec3 low = hook(at);
        shaper.cone(low, low + down * (3.0f * m), 0.5f * m, 0.9f * m, metal.color, tie, 7);
        // A tear of stone in a cap of metal
        Array<Ring> tear;
        constexpr f32 kWide[] = {0.0f, 0.9f, 1.9f, 2.9f, 3.4f, 3.0f, 1.8f, 0.0f}, kDown[] = {0.0f, 0.6f, 2.2f, 4.2f, 6.6f, 8.6f, 9.9f, 10.3f};
        for (u32 i = 0; i < 8; ++i) {
            Ring ring;
            ring.at = low + down * ((2.4f + kDown[i]) * m), ring.wide = ring.high = kWide[i] * m, ring.color = stone * (0.7f + 0.4f * static_cast<f32>(i) / 7.0f), ring.tie = tie, tear.push(ring);
        }
        frames(tear, n);
        for (u32 i = 0; i < 3; ++i) tear[i].color = metal.color;
        shaper.use(making.library.material("Glaze")), shaper.tube(tear.span(), 12), use();
        shaper.torus(low + down * (4.0f * m), down, n, 1.7f * m, 1.7f * m, 0.5f * m, metal.color, tie, 12, 5);
    } else if (id == "chain") {
        shaper.ball(at + n * (0.7f * m), Vec3{1.6f * m}, metal.color, tie, 10);
        Array<Vec3> hang;
        const Vec3 from = at + n * (1.4f * m);
        const bool reaches = ear != nullptr;
        const Vec3 to = reaches ? *ear : from + down * (26.0f * m);
        const Seen& all = seen();
        for (u32 i = 0; i <= 12; ++i) {
            const f32 t = static_cast<f32>(i) / 12.0f;
            Vec3 p = lerp(from, to, t) + Vec3{0, reaches ? -0.055f * t * (1.0f - t) : 0.0f, 0};
            // Over the cheek and not through it
            Spot skin;
            const Vec3 middle{0, p.y, 0.0f}, way = normalize(Vec3{p.x, 0, p.z});
            if (abs(p.x) + abs(p.z) > 0.03f && all.head.look(middle, way, 0.3f, skin, true) && length(Vec3{p.x, 0, p.z}) < skin.far + 0.0012f) p = middle + way * (skin.far + 0.0014f);
            hang.push(p);
        }
        shaper.chain(hang.span(), 1.25f * m + 0.0002f, metal.color, tie, tie);
        shaper.ball(to, Vec3{1.6f * m}, metal.color, tie, 10);
    } else if (id == "spike") {
        shaper.ball(at + n * (0.5f * m), Vec3{2.6f * m}, metal.color, tie, 12);
        shaper.cone(at + n * (1.2f * m), at + n * (12.0f * m), 2.0f * m, 0.0f, metal.color, tie, 10);
    } else if (id == "gem") {
        shaper.torus(at + n * (0.9f * m), n, down, 3.1f * m, 3.1f * m, 0.75f * m, metal.color, tie, 18, 6);
        shaper.cone(at - n * m, at + n * (0.9f * m), 2.2f * m, 3.0f * m, metal.color * 0.7f, tie, 12);
        shaper.use(making.library.material("Glaze"));
        gem(shaper, at + n * (1.5f * m), n, 3.0f * m, stone, tie);
    } else if (id == "cuff") {
        if (place.rim) { // three rows around the edge of the ear, open behind
            for (const f32 k : few(-1.0f, 0.0f, 1.0f)) shaper.torus(at + place.across * (2.1f * m * k) - n * (1.0f * m), place.across, n, 4.6f * m, 3.4f * m, (k == 0.0f ? 1.35f : 0.95f) * m, metal.color, tie, 18, 6);
        } else {
            const Vec3 way = normalize(place.across - n * dot(place.across, n));
            for (const f32 k : few(-1.0f, 0.0f, 1.0f)) shaper.torus(at + way * (2.4f * m * k), way, n, 2.8f * m, 2.8f * m, 0.95f * m, metal.color, tie, 16, 6);
        }
    } else if (id == "plug") {
        const Vec3 out = place.rim ? normalize(Vec3{side, 0.0f, -0.25f}) : n, middle = place.rim ? at + Vec3{0, 3.0f * m, 0} : at;
        shaper.cone(middle - out * (2.6f * m), middle + out * (2.6f * m), 4.6f * m, 4.6f * m, metal.color * 0.8f, tie, 18);
        for (const f32 k : few(-1.0f, 1.0f)) shaper.torus(middle + out * (2.5f * m * k), out, down, 4.8f * m, 4.8f * m, 0.8f * m, metal.color, tie, 20, 6);
        shaper.use(making.library.material("Glaze")), shaper.ball(middle + out * (2.6f * m), Vec3{1.8f * m}, stone, tie, 10);
    } else if (id == "feather") {
        const Vec3 low = hook(at);
        shaper.ball(low + down * (1.8f * m), Vec3{1.7f * m, 2.3f * m, 1.7f * m}, metal.color, tie, 8);
        shaper.use(making.library.material("Feathers"));
        Shaper::Plume f;
        f.at = low + down * (2.5f * m), f.along = down, f.above = normalize(Vec3{side * 0.7f, 0, -0.7f}), f.length = 46.0f * m, f.width = 11.0f * m, f.bend = 0.35f, f.point = 0.55f, f.color = stone, f.tip = stone * 0.35f, f.tie = f.end = tie, f.fine = true;
        shaper.feather(f);
        f.length = 30.0f * m, f.width = 8.0f * m, f.along = normalize(down + Vec3{0, 0, 0.35f}), f.color = Vec3{0.85f, 0.82f, 0.75f}, f.tip = stone;
        shaper.feather(f);
    } else if (id == "bone") {
        // Hangs, or goes through the nose
        const bool through = !place.rim && abs(n.y) > 0.5f;
        const Vec3 low = through ? at : hook(at), way = through ? Vec3{1, 0, 0} : down, a = through ? low - way * (11.0f * m) : low + down * (1.0f * m), b = through ? low + way * (11.0f * m) : low + down * (19.0f * m), aside = normalize(cross(way, abs(way.x) > 0.5f ? Vec3{0, 0, 1} : Vec3{0.6f, 0, -0.8f}));
        shaper.use(making.library.material("Bone"));
        const Vec3 pale = custom::numberOf(layer, "ownColor") != 0.0f ? metal.color : Vec3{1.0f};
        shaper.cone(a, b, 1.25f * m, 1.25f * m, pale, tie, 9);
        for (const f32 k : few(-1.0f, 1.0f)) shaper.ball(a + aside * (1.5f * m * k), Vec3{1.9f * m}, pale, tie, 9), shaper.ball(b + aside * (1.5f * m * k), Vec3{1.9f * m}, pale, tie, 9);
    } else if (id == "charm") {
        const Vec3 low = hook(at), out = normalize(Vec3{side * (place.rim ? 0.75f : 0.05f), 0.0f, -0.66f});
        const Vec3 middle = low + down * (6.0f * m);
        const u32 which = mixLuck(making.traits.seed(), static_cast<u32>(custom::textOf(layer, "place").size()) + static_cast<u32>(s * 10.0f)) % 3;
        if (which == 0) { // a coin with a stone
            shaper.cone(middle - out * (0.6f * m), middle + out * (0.6f * m), 5.0f * m, 5.0f * m, metal.color * 0.85f, tie, 20);
            for (const f32 k : few(-1.0f, 1.0f)) shaper.torus(middle + out * (0.5f * m * k), out, down, 5.0f * m, 5.0f * m, 0.7f * m, metal.color, tie, 22, 6);
            shaper.use(making.library.material("Glaze")), gem(shaper, middle + out * (0.8f * m), out, 1.9f * m, stone, tie);
        } else { // a moon, or a sun with rays
            const Vec3 aside = cross(out, down);
            if (which == 1) {
                Array<Ring> moon;
                for (u32 i = 0; i <= 16; ++i) {
                    const f32 t = static_cast<f32>(i) / 16.0f, a = lerp(0.5f, kTwoPi - 0.5f, t) + kHalfPi;
                    Ring ring;
                    ring.at = middle + (aside * cos(a) + down * -sin(a)) * (4.6f * m), ring.wide = max(sin(kPi * t), 0.0f) * 1.7f * m + 0.05f * m, ring.high = ring.wide * 0.55f, ring.color = metal.color, ring.tie = tie, moon.push(ring);
                }
                frames(moon, out);
                shaper.tube(moon.span(), 8);
            } else {
                for (u32 i = 0; i < 8; ++i) {
                    const f32 a = kTwoPi * static_cast<f32>(i) / 8.0f;
                    const Vec3 way = aside * cos(a) + down * sin(a);
                    shaper.cone(middle + way * (2.0f * m), middle + way * ((i % 2 ? 5.0f : 6.6f) * m), 1.2f * m, 0.0f, metal.color, tie, 6);
                }
                shaper.ball(middle, Vec3{2.6f * m}, metal.color, tie, 12);
            }
        }
    }
}

} // namespace

void growJewels(const Making& making, Array<Grown>& grown) {
    const Span<const custom::Layer> layers = making.traits.layers("deco.piercings");
    if (layers.empty()) return;
    Grown onHead, onBody, onTail;
    {
        Shaper head(onHead), body(onBody), tail_(onTail);
        for (const custom::Layer& layer : layers) {
            const StringView place = custom::textOf(layer, "place");
            const f32 y = clamp(custom::numberOf(layer, "y"), -1.0f, 1.0f);
            struct Where {
                const char *id, *spot;
                bool left, right;
            };
            constexpr Where kWhere[] = {{"lobeL", "lobe", true, false},   {"lobeR", "lobe", false, true},       {"lobes", "lobe", true, true},     {"helixL", "helix", true, false}, {"helixR", "helix", false, true},   {"helices", "helix", true, true}, {"tipL", "tip", true, false},
                                        {"tipR", "tip", false, true},     {"tips", "tip", true, true},          {"nostrilL", "nostril", true, false}, {"nostrilR", "nostril", false, true}, {"septum", "septum", false, true}, {"noseBridge", "noseBridge", false, true}, {"browL", "brow", true, false},
                                        {"browR", "brow", false, true},   {"lipL", "lip", true, false},         {"lipR", "lip", false, true},      {"lipMiddle", "lipMiddle", false, true}, {"chin", "chin", false, true}, {"tongue", "tongue", false, true}, {"cheeks", "cheeks", true, true},
                                        {"navel", "navel", false, true},  {"collar", "collar", true, true},     {"hornL", "horn", true, false},    {"hornR", "horn", false, true},   {"horns", "horn", true, true},     {"tail", "tail", false, true}};
            const Where* where = nullptr;
            for (const Where& one : kWhere) where = StringView(one.id) == place ? &one : where;
            if (!where) continue;
            const StringView spot(where->spot);
            for (const f32 side : few(-1.0f, 1.0f)) {
                if (side < 0.0f ? !where->left : !where->right) continue;
                Place at;
                if (spot == "tail") {
                    if (tailAt(clamp(0.62f + 0.3f * y, 0.1f, 0.94f), at.spot, at.around)) piece(tail_, making, layer, at, side, nullptr);
                } else if (spot == "horn") {
                    if (hornAt(side, clamp(0.36f + 0.28f * y, 0.08f, 0.8f), at.spot, at.around)) piece(head, making, layer, at, side, nullptr);
                } else if (find(making, spot, side, y, at)) {
                    // A chain in the nose goes to the ear
                    Place lobe;
                    const bool reaches = spot == "nostril" && custom::textOf(layer, "jewelry") == "chain" && onEar(making, side, 0.0f, lobe);
                    piece(spot == "navel" || spot == "collar" ? body : head, making, layer, at, side, reaches ? &lobe.spot.at : nullptr);
                }
            }
        }
    }
    onTail.shaped = true;
    settle(making, onHead, true), settle(making, onBody, false);
    for (Grown* const one : few(&onHead, &onBody, &onTail)) {
        if (!one->mesh.positions.empty()) grown.push(move(*one));
    }
}

} // namespace nt::packs::models::beast
