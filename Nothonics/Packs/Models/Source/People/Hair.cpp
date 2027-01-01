#include "HairLook.h"

#include "FaceShape.h"
#include "Shape.h"

#include <Nothonics/Characters/Cape.h>

#include "HairStrands.material.h"

namespace nt::packs::models::hair {

namespace {
// Somebody in a crowd has fewer and broader locks: FolkLook::detail below 0.75
f32 detailOf(const characters::FolkLook& look) { return look.detail; }

struct Under {
    u32 worn = 0;
    f32 y = 9.0f, low = 9.0f; // where hair begins to show, and the lowest point of the hat
    bool wraps = false; // a hood or a scarf: the face looks out of it, and some hair
};
// A hat that hides the hair ends somewhere: hair comes out below it, unless the hat goes on down the neck
Under hatOf(const Outfit& outfit) {
    Under under;
    for (const Choice& part : outfit.parts) {
        // Hats that leave the hair as it is press it down all the same
        const StringView name = part.name.view();
        const bool hat = name == "WizardHat" || name == "TallHat" || name == "Straw" || name == "Cap" || name == "FlatCap";
        if (!(part.bits & (HidesHair | FlatHair | HidesFace)) && !hat) continue;
        const Aabb box = boundsOf(part.kind, part.version);
        if (box.max.y < 1.7f) continue; // not on the head
        under.worn |= part.bits | (hat ? static_cast<u32>(FlatHair) : 0u);
        if (name.startsWith("Hood") || name.startsWith("Scarf") || name.startsWith("Coif")) under.wraps = true;
        if (name == "Scarf") under.y = min(under.y, 1.655f); // wound around the head, and around the neck
        else if (part.bits & HidesHair) under.low = min(under.low, box.min.y + 0.012f), under.y = min(under.y, max(box.min.y + 0.012f, 1.655f)); // (the lowest may be a strap at the chin: behind, the hat ends higher, and hair begins inside it)
    }
    return under;
}

// Below a hat that leaves the hair nothing is thicker than there is room for, wherever locks cross: from the temples up
void press(const Skull& skull, geometry::Mesh& hair) {
    constexpr f32 kRoom = 0.0055f;
    for (Vec3& p : hair.positions) {
        const f32 inside = smoothstep(1.672f, 1.700f, p.y);
        if (inside <= 0.0f) continue;
        const Vec3 out = p - Skull::kMiddle;
        const f32 far = length(out);
        if (far < 1e-3f) continue;
        const Vec3 way = out / far;
        const f32 over = far - skull.radius(way) - kRoom;
        if (over > 0.0f) p -= way * (over * 0.92f * inside); // (not all of it, so that what lies above still does)
    }
}

render::MaterialId strands(const Making& making, bool beard, const Styled& styled) {
    if (making.engine.headless()) return {};
    const custom::Traits& traits = making.traits;
    const StringView texture = traits.choice("hair.texture");
    struct Kind {
        const char* name;
        f32 strands, fray, shine, restless, contrast;
    };
    static constexpr Kind kKinds[] = {{"usual", 15.0f, 0.34f, 0.55f, 0.35f, 0.55f}, {"fine", 24.0f, 0.42f, 0.55f, 0.25f, 0.35f}, {"silky", 21.0f, 0.24f, 1.0f, 0.12f, 0.35f}, {"coarse", 10.0f, 0.42f, 0.38f, 0.45f, 0.8f}, {"wiry", 9.0f, 0.55f, 0.26f, 1.1f, 0.9f}, {"frizzy", 13.0f, 0.75f, 0.16f, 1.6f, 0.7f}, {"mane", 9.0f, 0.60f, 0.40f, 0.7f, 0.9f}};
    const Kind* kind = &kKinds[0];
    for (const Kind& one : kKinds) {
        if (texture == one.name) kind = &one;
    }
    if (beard && kind->shine > 0.4f) kind = &kKinds[3]; // beards are coarser than the hair above them
    const f32 thick = traits.number(beard ? "hair.beardThickness" : "hair.thickness");
    render::MaterialDesc desc;
    desc.shader = making.library.shader("Hair", kHairStrandsMaterial);
    desc.alphaTest = true, desc.doubleSided = true, desc.leaf = true, desc.drawn = render::Drawn::Hair, desc.roughness = 0.6f;
    desc.custom[0] = {kind->strands * pow(2.0f, -0.55f * thick), kind->fray, kind->shine, kind->restless};
    desc.custom[1] = {beard ? saturate(0.75f - traits.number("hair.beardDensity") * 0.9f) : styled.style.cover, kind->contrast, 0.0f, beard ? 1.0f : 0.0f};
    making.own.materials.push(making.engine.scene().addMaterial(desc));
    return making.own.materials.back();
}

void add(StringView kind, geometry::Mesh& mesh, render::MaterialId material, Array<Grown>& grown) {
    if (mesh.indices.empty()) return;
    Grown& one = grown.emplace();
    one.mesh = move(mesh), one.materials.push(material), one.part = Part{kind, 1, kind, false, true};
}

// Polished, in the color that was chosen
render::MaterialId metal(const Making& making, u32 color) {
    if (making.engine.headless()) return {};
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(color), desc.metallic = 1.0f, desc.roughness = 0.32f, desc.drawn = render::Drawn::Plain;
    making.own.materials.push(making.engine.scene().addMaterial(desc));
    return making.own.materials.back();
}

// From where hair is made to this person: it goes with the head as a whole, also what hangs far below it. (shape::apply would shape what
// lies on the shoulders with them, which are somewhere else in that space.)
struct Seat {
    Vec3 from, to;
    f32 size;

    explicit Seat(const custom::Traits& traits) {
        const shape::Body body(traits);
        from = shape::Body::modeledJoint(characters::kHead).translation, to = body.joint(characters::kHead).translation, size = body.head();
    }
    Vec3 there(Vec3 p) const { return to + (p - from) * size; }
    Vec3 back(Vec3 p) const { return from + (p - to) / size; }
};
void seat(const Making& making, const Seat& seat, StringView kind, geometry::Mesh& mesh) {
    face::apply(making, Part{kind, 1, kind, false, true}, mesh);
    for (Vec3& p : mesh.positions) p = seat.there(p);
}

// What hair lies on below the head: the body of this person in what they wear
void dress(Skull& skull, const Seat& seat, const geometry::Mesh& sewn) {
    skull.begin();
    Array<bool> counts;
    Array<Vec3> places;
    counts.resize(sewn.positions.size()), places.resize(sewn.positions.size());
    for (u32 i = 0; i < sewn.positions.size(); ++i) {
        f32 head = 0.0f;
        for (u32 k = 0; k < 4; ++k) head += sewn.joints[i].index[k] == characters::kHead || sewn.joints[i].index[k] >= characters::kJointCount ? (&sewn.weights[i].x)[k] : 0.0f;
        places[i] = seat.back(sewn.positions[i]), counts[i] = head < 0.5f && (sewn.colors.size() != sewn.positions.size() || sewn.colors[i].w > 0.0f) && places[i].y > 0.84f && abs(places[i].x) < 0.32f;
    }
    for (u32 t = 0; t + 2 < sewn.indices.size(); t += 3) {
        const u32 i = sewn.indices[t], j = sewn.indices[t + 1], k = sewn.indices[t + 2];
        if (!counts[i] || !counts[j] || !counts[k]) continue;
        const Vec3 a = places[i], b = places[j], c = places[k];
        const u32 parts = min(1u + static_cast<u32>(sqrt(max(distanceSquared(a, b), max(distanceSquared(b, c), distanceSquared(c, a)))) / 0.014f), 8u);
        for (u32 u = 0; u <= parts; ++u) {
            for (u32 v = 0; u + v <= parts; ++v) skull.add(a + (b - a) * (static_cast<f32>(u) / static_cast<f32>(parts)) + (c - a) * (static_cast<f32>(v) / static_cast<f32>(parts)));
        }
    }
    skull.end();
}

// Ears and horns are where the face has put them: back to where hair is made, which the face moves in its own way
void roomsAround(const Making& making, Span<const Grown> grown, bool covers, Array<Room>& rooms, Wish& wish) {
    const face::Shaper shaper(making.traits, making.made);
    const auto plain = [&](Vec3 at) {
        Vec3 p = at;
        for (u32 i = 0; i < 3; ++i) p += at - shaper.move(p, false);
        return p;
    };
    for (const Grown& one : grown) {
        if (one.part.kind != "Ears") continue;
        const u32 half = one.mesh.positions.size() / 2;
        for (u32 side = 0; side < 2 && half > 1; ++side) {
            // Each side ends with the ground of its opening (FaceEars.cpp)
            const Vec3 opening = one.mesh.positions[half * (side + 1) - 1];
            Vec3 tip = opening;
            f32 low = 0.0f, out = 0.0f;
            for (u32 i = half * side; i < half * (side + 1); ++i) {
                const Vec3 p = one.mesh.positions[i];
                if (distanceSquared(p, opening) > distanceSquared(tip, opening)) tip = p;
                if (p.y < opening.y) low = max(low, sqrt(square(p.y - opening.y) + square(p.z - opening.z)));
                out = max(out, abs(p.x) - abs(opening.x));
            }
            const bool leaf = distance(tip, opening) > 0.045f;
            const Vec3 at = plain(opening) + Vec3{0.0f, 0.0f, 0.004f};
            if (leaf) {
                rooms.push(Room{at, max(low * 0.72f, 0.012f), 0.02f, true});
                rooms.back().leaf = true, rooms.back().tip = plain(tip);
            } else if (covers) wish.ears = clamp(out + 0.008f, 0.020f, 0.050f), wish.ear = {abs(at.x), at.y, at.z};
            else rooms.push(Room{at, low + 0.004f, 0.04f, true});
        }
    }
    Array<beast::Horned> horns;
    beast::hornsNear(horns);
    for (const beast::Horned& horn : horns) {
        rooms.push(Room{plain(horn.at), horn.radius * (horn.foot ? 1.12f : 1.0f) + 0.0025f});
        rooms.back().above = !horn.foot;
    }
}

// The joints get their place when the shape of the person is known: they go the same way as the hair itself
void place(const Making& making, const Seat& there, Span<const Swing> swings) {
    animation::Skeleton& skeleton = making.kit.skeleton;
    Array<Transform> joints;
    joints.resize(skeleton.jointCount());
    for (u32 i = 0; i < joints.size(); ++i) joints[i] = Transform::fromMat4(inverse(skeleton.inverseBind[i]));
    Array<physics::RoundedCone> body;
    characters::limbsOf(making.kit.look, making.kit.built, joints.span(), body);
    // Arms swing beside it and through it: what gave way to an elbow would fly up at every step of somebody who runs
    u32 arms = 0;
    const u32 each = (body.size() - 4) / 2;
    for (u32 side = 0; side < 2; ++side) arms |= 7u << (side * each + 2);
    for (const Swing& swing : swings) {
        geometry::Mesh points;
        for (u32 i = 0; i < swing.count; ++i) points.positions.push(swing.at[i]);
        if (swing.beard) fitJaw(making, points.positions.span());
        seat(making, there, swing.beard ? "Beard" : "Hair", points);
        for (u32 i = 0; i < swing.count; ++i) {
            const u32 joint = swing.first + i;
            if (joint >= skeleton.jointCount()) return;
            const u32 parent = static_cast<u32>(skeleton.parents[joint]);
            skeleton.rest[joint].translation = skeleton.inverseBind[parent].transformPoint(points.positions[i]);
            skeleton.inverseBind[joint] = inverse(inverse(skeleton.inverseBind[parent]) * skeleton.rest[joint].toMat4());
        }
        for (characters::SwayChain& chain : making.kit.chains) {
            if (chain.first == swing.first) chain.radius = 0.10f, chain.close = true, chain.give = swing.open ? 0.03f : 0.008f, chain.passes = arms; // as near to the body as it rests on what they wear
        }
    }
}

// Where the joints of joints() are in the skeleton
void find(const animation::Skeleton& skeleton, Array<Swing>& swings) {
    for (u32 i = 0; i < swings.size();) {
        const u32 first = skeleton.find(Name(String::format("hair%u_0", i).view()));
        if (first == animation::kNoJoint) swings.removeAt(i);
        else swings[i].first = first, ++i;
    }
}
} // namespace

void joints(const custom::Traits& traits, characters::PersonKit& kit) {
    const Skull skull(traits.female());
    Hairline line;
    line.make(skull, &traits);
    const Styled hair = styled(traits, traits.female(), 1.0f, 0, 9.0f);
    Array<Swing> swings;
    swingsOf(traits, hair, bearded(traits, 1.0f), skull, line, swings);
    const f32 stiff = traits.number("hair.stiffness"), heavy = traits.number("hair.gravity"), wind = traits.number("hair.wind");
    for (u32 i = 0; i < swings.size(); ++i) {
        const Swing& swing = swings[i];
        Vec3 last{0.0f, 1.58f, 0.005f}; // where the head is in the rest pose of all parts
        i32 parent = characters::kHead;
        const u32 first = kit.skeleton.jointCount();
        for (u32 k = 0; k < swing.count; ++k) {
            parent = static_cast<i32>(kit.skeleton.addJoint(Name(String::format("hair%u_%u", i, k).view()), parent, Transform::fromTranslation(swing.at[k] - last)));
            last = swing.at[k];
        }
        characters::SwayChain& chain = kit.chains.emplace();
        chain.first = first, chain.count = swing.count;
        // What hangs before the shoulders would be in the face of who runs, since heads tilt: it is heavy and slow
        const bool before = swing.open && !swing.beard && swing.at[swing.count - 1].z < -0.02f;
        chain.stiffness = clamp((before ? 0.22f : 0.04f) + 0.96f * stiff * (before ? 0.5f : swing.open ? 1.0f : 0.8f) + (swing.beard ? 0.1f : 0.0f), 0.0f, 1.0f), chain.damping = before ? 0.9f : 0.5f, chain.carried = before ? 0.95f : 0.6f, chain.gravity = (before ? 0.12f : 0.35f) + 0.8f * heavy, chain.wind = 0.75f * wind * (0.7f + 0.3f * wind) * (swing.beard || before ? 0.7f : 1.0f), chain.radius = swing.open ? 0.010f : 0.020f;
    }
}

void choose(const custom::Traits&, const characters::FolkLook&, u32, Outfit&) {} // hair is made, not taken from a file
// The shader takes longer to get ready than all the hair of a person: that is done before the first one comes
void prepare(ModelLibrary& library) { library.shader("Hair", kHairStrandsMaterial); }

void apply(const Making&, const Part& part, geometry::Mesh& mesh) {
    if (!part.kind.startsWith("Backpack")) return;
    // Hair goes down behind what is carried on the back, and not over it: dress() leaves out what is marked so
    if (mesh.colors.size() != mesh.positions.size()) {
        mesh.colors.clear();
        for (u32 i = 0; i < mesh.positions.size(); ++i) mesh.colors.push(Vec4{1.0f});
    }
    for (Vec4& color : mesh.colors) color.w = 0.0f;
}

void grow(const Making& making, const geometry::Mesh& sewn, Array<Grown>& grown) {
    const custom::Traits& traits = making.traits;
    const bool female = traits.female();
    paint(making);
    const Under under = hatOf(making.outfit);
    if (making.look.headless || (making.outfit.bits & NoHair) || (under.worn & HidesFace)) return;
    Styled look = styled(traits, female, detailOf(making.look), under.worn, under.y);
    const Styled beard = bearded(traits, min(detailOf(making.look), 1.0f));
    if (beard.any) look.wish.budget = 0.66f;
    if (!look.any && !beard.any) return;
    Skull skull(female);
    skull.room = 0.005f;
    const Seat there(traits);
    dress(skull, there, sewn);
    Hairline line;
    line.make(skull, &traits);
    Array<Room> rooms;
    roomsOf(traits, rooms);
    roomsAround(making, grown.span(), look.style.covers, rooms, look.wish);
    Array<Swing> swings;
    swingsOf(traits, look, beard, skull, line, swings);
    find(making.kit.skeleton, swings);
    const auto give = [&](StringView kind, geometry::Mesh& mesh, render::MaterialId material) {
        if (mesh.indices.empty()) return;
        seat(making, there, kind, mesh);
        add(kind, mesh, material, grown);
        grown.back().shaped = true;
    };
    if (under.wraps) {
        look.wish.front = true, look.wish.under = 9.0f;
        // Long hair comes out of a hood before the shoulders
        if (look.any && look.style.open) {
            f32 bottom = 1.45f;
            for (const Piece& piece : look.style.pieces) bottom = piece.bottom > 0.0f ? max(piece.bottom, 1.30f) : bottom;
            Piece one;
            one.from = 42.0f, one.to = 60.0f, one.rowCount = 2, one.rows[0] = 0.03f, one.rows[1] = 0.12f, one.count = 10, one.bottom = bottom, one.width[0] = one.width[1] = 0.022f, one.lift[0] = one.lift[1] = 0.006f;
            one.down = 1.0f, one.fall = 1.0f, one.wave = 0.003f, one.tip = 0.2f, one.uneven = 0.2f, one.over = true;
            look.style.pieces.push(one);
        }
    }
    // A helmet that goes on below the jaw has all of it inside: only the ends would show, loose on the chest
    if (look.any && (under.wraps || !(under.worn & HidesHair) || under.low > 1.56f)) {
        Colors colors;
        colors.hair(traits);
        colors.scalp = look.style.shorn > 0.0f ? 0.42f : 0.10f;
        Weaver weaver(skull, line, look.wish, rooms.span(), swings.span(), [&](const Shade& shade) { return colors.at(shade); }, traits.seed());
        weaver.weave(look.style);
        if (under.worn & FlatHair) press(skull, weaver.hair), press(skull, weaver.ties), press(skull, weaver.metal);
        give("Hair", weaver.hair, strands(making, false, look));
        give("Hair", weaver.ties, making.library.material("LeatherDark"));
        give("Hair", weaver.metal, making.library.material("Gold"));
    }
    if (beard.any) {
        Colors colors;
        colors.beard(traits);
        Weaver weaver(skull, line, beard.wish, {}, swings.span(), [&](const Shade& shade) { return colors.at(shade); }, traits.seed() + 91u);
        const StringView worn = traits.choice("hair.beardJewelry");
        weaver.jewelry = worn == "rings" ? 1u : worn == "beads" ? 2u : worn == "clasps" ? 3u : worn == "bones" ? 4u : 0u;
        weaver.weave(beard.style);
        fitJaw(making, weaver.hair.positions.span()), fitJaw(making, weaver.ties.positions.span()), fitJaw(making, weaver.metal.positions.span());
        give("Beard", weaver.hair, strands(making, true, beard));
        give("Beard", weaver.ties, making.library.material("LeatherDark"));
        give("Beard", weaver.metal, weaver.jewelry == 4 ? making.library.material("Bone") : metal(making, traits.color("hair.beardMetal")));
    }
    place(making, there, swings.span());
}

render::MaterialId material(const Making&, const Part&, StringView) { return kNotMine; }

} // namespace nt::packs::models::hair
