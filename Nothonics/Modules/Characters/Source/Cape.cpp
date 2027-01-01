#include <Nothonics/Characters/Cape.h>

#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;
using physics::RoundedCone;

namespace {
constexpr f32 kClear = 0.012f; // between the cloth and the body
constexpr f32 kDepth = 0.085f; // how far behind the neck it is fastened
}

// --- The cut -------------------------------------------------------------------------------------------------------------------------

CapeCut::Fan CapeCut::fan() const {
    // How long the line around the neck is, about
    f32 top = 0.0f;
    Vec2 last{};
    for (u32 i = 0; i <= 16; ++i) {
        const f32 a = nt::lerp(from, to, static_cast<f32>(i) / 16.0f);
        const Vec2 p{sin(a) * wide, cos(a) * kDepth};
        if (i > 0) top += nt::length(p - last);
        last = p;
    }
    top *= gathers;
    Fan f;
    f.angle = min(max(hem - top, 0.04f) / length, 3.0f);
    f.radius = top / f.angle;
    const f32 across = (f.radius + length) * sin(min(f.angle * 0.5f, kHalfPi));
    f.low = {-across, f.radius * cos(f.angle * 0.5f)}, f.high = {across, f.radius + length};
    return f;
}
Vec2 CapeCut::size() const {
    const Fan f = fan();
    return f.high - f.low;
}
Vec2 CapeCut::picture(f32 across, f32 down) const {
    const Fan f = fan();
    const f32 a = (across - 0.5f) * f.angle, r = f.radius + down * length;
    return (Vec2{sin(a), cos(a)} * r - f.low) / (f.high - f.low);
}
Vec2 CapeCut::cloth(Vec2 picture) const {
    const Fan f = fan();
    const Vec2 p = f.low + picture * (f.high - f.low);
    return {atan2(p.x, p.y) / f.angle + 0.5f, (nt::length(p) - f.radius) / length};
}

// --- The body ------------------------------------------------------------------------------------------------------------------------

void limbsOf(const HumanoidLook& look, const Proportions& built, Span<const Transform> joints, Array<RoundedCone>& out) {
    if (built == Proportions{}) return limbsOf(look, joints, out);
    out.clear();
    if (joints.size() < kJointCount) return;
    const f32 chest = built.chest, waist = built.waist, arm = built.arm, leg = built.leg, tall = built.torso, head = built.head, hand = built.hand, foot = built.foot, torso = look.armor ? 0.045f : 0.018f, sleeve = look.coat ? 0.026f : 0.006f, bag = max(sleeve, look.armor ? 0.02f + 0.03f * max(arm - 1.0f, 0.0f) : 0.0f), ahead = -0.07f * max(chest - 1.0f, 0.0f); // broad chests are deep before all
    const auto cone = [&](u32 from, Vec3 a, f32 ra, u32 to, Vec3 c, f32 rc) { out.push(RoundedCone{joints[from].transformPoint(a), joints[to].transformPoint(c), ra, rc}); };
    for (u32 side = 0; side < 2; ++side) {
        const f32 m = side ? 1.0f : -1.0f;
        const u32 s = side ? kShoulderR : kShoulderL, e = side ? kElbowR : kElbowL, w = side ? kWristR : kWristL, t = side ? kThighR : kThighL, k = side ? kKneeR : kKneeL, a = side ? kAnkleR : kAnkleL;
        cone(kHips, {m * 0.05f * waist, 0, 0.006f}, 0.105f * waist + torso, kSpine, {m * 0.04f * waist, 0.05f * tall, 0}, 0.093f * waist + torso);
        cone(kSpine, {m * 0.04f * waist, 0.05f * tall, 0}, 0.093f * waist + torso, kChest, {m * 0.062f * chest, 0.075f * tall, 0.002f}, 0.108f * chest + torso);
        cone(s, {0, -0.01f, 0}, (look.armor ? 0.1f : 0.074f) * arm + sleeve, e, {}, 0.045f * arm + bag);
        cone(e, {}, 0.05f * arm + bag, w, {}, 0.036f * arm + bag);
        cone(w, {0, -0.02f * hand, 0}, 0.036f * hand, w, {0, -0.12f * hand, 0}, 0.038f * hand);
        cone(t, {0, 0.0f, 0.03f * leg}, 0.09f * leg + (look.armor ? 0.028f : 0.006f), k, {0, 0, 0}, (look.armor ? 0.075f : 0.058f) * leg);
        if (look.coat) cone(t, {0, -0.02f, 0.02f}, 0.13f * leg, t, {m * 0.045f, -0.4f * built.thigh, 0.05f}, 0.165f * leg);
        cone(k, {}, (look.armor ? 0.072f : 0.06f) * leg, a, {}, (look.armor ? 0.06f : 0.05f) * leg);
        if (built.animal > 0.0f) cone(a, {}, 0.045f * foot, a, kAnimalFoot * foot, 0.045f * foot);
        else cone(a, Vec3{0, -0.045f, 0.025f} * foot, 0.045f * foot, a, Vec3{0, -0.055f, -0.13f} * foot, 0.038f * foot);
    }
    const Vec3 left = inverse(joints[kChest]).transformPoint(joints[kShoulderL].translation), right{-left.x, left.y, left.z}; // where the shoulders are
    const f32 bulge = left.y * 0.2f + 0.015f * max(arm - 1.0f, 0.0f);
    cone(kChest, left * 0.76f + Vec3{0, bulge, 0}, 0.05f * arm + torso, kChest, right * 0.76f + Vec3{0, bulge, 0}, 0.05f * arm + torso);
    cone(kChest, {0, 0.06f * tall, 0.004f + ahead}, 0.105f * chest + torso, kChest, {0, 0.15f * tall, 0.018f + ahead}, 0.075f * chest + torso);
    cone(kChest, {0, 0.17f * tall, 0.012f}, 0.066f * lerp(1.0f, chest, 0.5f), kNeck, {0, 0.06f * built.neck, 0}, 0.055f * lerp(1.0f, chest, 0.4f));
    cone(kHead, Vec3{0, 0.05f, 0} * head, 0.085f * head, kHead, Vec3{0, 0.125f, 0.012f} * head, (look.armor ? 0.115f : 0.103f) * head);
    if (built.belly > 0.02f) cone(kSpine, {0, -0.03f * tall, -0.03f - built.belly * 0.6f}, 0.1f * waist, kSpine, {0, 0.02f * tall, -0.03f - built.belly * 0.5f}, 0.1f * waist);
}

u32 legsAmong(const HumanoidLook& look) {
    const u32 each = look.coat ? 9 : 8, side = look.coat ? 0x1E1u : 0xE1u; // hips, spine, arm, forearm, hand, and then the leg
    return side | side << each | ~0u << (2 * each + 4);
}

void limbsOf(const HumanoidLook& look, Span<const Transform> joints, Array<RoundedCone>& out) {
    out.clear();
    if (joints.size() < kJointCount) return;
    const f32 b = look.build, torso = look.armor || look.coat ? 0.026f : 0.009f, sleeve = look.coat ? 0.026f : 0.006f;
    const auto cone = [&](u32 from, Vec3 a, f32 ra, u32 to, Vec3 c, f32 rc) {
        out.push(RoundedCone{joints[from].transformPoint(a), joints[to].transformPoint(c), ra, rc});
    };
    for (u32 side = 0; side < 2; ++side) {
        const f32 m = side ? 1.0f : -1.0f;
        const u32 s = side ? kShoulderR : kShoulderL, e = side ? kElbowR : kElbowL, w = side ? kWristR : kWristL, t = side ? kThighR : kThighL, k = side ? kKneeR : kKneeL, a = side ? kAnkleR : kAnkleL;
        cone(kHips, {m * 0.05f * b, 0, 0.006f}, 0.105f * b + torso, kSpine, {m * 0.04f * b, 0.05f, 0}, 0.093f * b + torso);
        cone(kSpine, {m * 0.04f * b, 0.05f, 0}, 0.093f * b + torso, kChest, {m * 0.062f * b, 0.075f, 0.002f}, 0.108f * b + torso);
        cone(s, {0, -0.01f, 0}, look.armor ? 0.1f : 0.074f + sleeve, e, {}, 0.045f + sleeve);
        cone(e, {}, 0.05f + sleeve, w, {}, (look.armor ? 0.046f : 0.036f) + sleeve);
        cone(w, {0, -0.02f, 0}, 0.036f, w, {0, -0.12f, 0}, 0.038f);
        cone(t, {0, 0.0f, 0.04f}, 0.09f + (look.armor ? 0.028f : 0.006f), k, {0, 0, 0}, look.armor ? 0.075f : 0.058f);
        if (look.coat) cone(t, {0, -0.02f, 0.02f}, 0.13f, t, {m * 0.045f, -0.4f, 0.05f}, 0.165f);
        cone(k, {}, look.armor ? 0.072f : 0.06f, a, {}, look.armor ? 0.06f : 0.05f);
        cone(a, {0, -0.045f, 0.025f}, 0.045f, a, {0, -0.055f, -0.13f}, 0.038f);
    }
    cone(kChest, {-0.14f * b, 0.158f, 0.004f}, 0.054f + torso, kChest, {0.14f * b, 0.158f, 0.004f}, 0.054f + torso);
    cone(kChest, {0, 0.06f, 0.004f}, 0.105f * b + torso, kChest, {0, 0.16f, 0.018f}, 0.078f + torso);
    cone(kChest, {0, 0.17f, 0.012f}, 0.07f, kNeck, {0, 0.06f, 0}, 0.058f);
    cone(kHead, {0, 0.05f, 0}, 0.085f, kHead, {0, 0.125f, 0.012f}, look.armor ? 0.115f : 0.103f);
}

// --- The cloth -----------------------------------------------------------------------------------------------------------------------

void Cape::create(Engine& engine, Person& wearer, const CapeCut& cut, render::MaterialId outside, render::MaterialId inside) {
    destroy();
    m_engine = &engine;
    m_wearer = &wearer;
    m_cut = cut;
    const Proportions& built = wearer.kit().built;
    m_size = wearer.size(), m_wide = wearer.lengths().shoulder / 0.185f;

    // The cut laid flat is what it wants to be.
    cloth.clear();
    const Vec2 size = cut.size() * Vec2{m_size * m_wide, m_size}; // a small person has a small cape
    Array<Vec2> flat;
    f32 area = 0.0f;
    for (u32 r = 0; r < kRows; ++r) {
        for (u32 c = 0; c < kColumns; ++c) flat.push(cut.picture(static_cast<f32>(c) / (kColumns - 1), static_cast<f32>(r) / (kRows - 1)) * size);
    }
    const auto index = [](u32 r, u32 c) { return r * kColumns + c; };
    for (u32 r = 0; r + 1 < kRows; ++r) {
        for (u32 c = 0; c + 1 < kColumns; ++c) {
            const Vec2 d = flat[index(r + 1, c + 1)] - flat[index(r, c)], e = flat[index(r, c + 1)] - flat[index(r + 1, c)];
            area += 0.5f * abs(d.x * e.y - d.y * e.x);
        }
    }
    const f32 mass = area * cut.weight / static_cast<f32>(kRows * kColumns);
    for (const Vec2 p : flat) cloth.addParticle({p.x, -p.y, 0}, mass);
    const f32 bends = 2.5e-2f / max(cut.stiffness, 0.01f);
    for (u32 r = 0; r < kRows; ++r) {
        for (u32 c = 0; c < kColumns; ++c) {
            if (c + 1 < kColumns) cloth.addDistance(index(r, c), index(r, c + 1), 0.0f);
            if (r + 1 < kRows) cloth.addDistance(index(r, c), index(r + 1, c), 0.0f);
            if (c + 1 < kColumns && r + 1 < kRows) cloth.addDistance(index(r, c), index(r + 1, c + 1), 2e-3f), cloth.addDistance(index(r, c + 1), index(r + 1, c), 2e-3f);
            if (c + 2 < kColumns) cloth.addDistance(index(r, c), index(r, c + 2), bends);
            if (r + 2 < kRows) cloth.addDistance(index(r, c), index(r + 2, c), bends);
            // The sides do not stay folded over the back.
            for (u32 far = 7; far <= 14; far += 7) {
                if (r % 3 == 1 && c + far < kColumns) cloth.addStrut(index(r, c), index(r, c + far), 0.55f * nt::length(flat[index(r, c + far)] - flat[index(r, c)]), 0.12f * bends);
            }
        }
    }
    for (u32 r = 0; r + 1 < kRows; ++r) {
        for (u32 c = 0; c + 1 < kColumns; ++c) {
            const u32 a = index(r, c), b = index(r, c + 1), d = index(r + 1, c), e = index(r + 1, c + 1);
            if ((r + c) % 2) cloth.addTriangle(a, d, e), cloth.addTriangle(a, e, b);
            else cloth.addTriangle(a, d, b), cloth.addTriangle(b, d, e);
        }
    }
    cloth.finish();
    cloth.settings.substeps = 8;
    cloth.settings.damping = 1.1f;
    cloth.settings.friction = 0.25f;
    cloth.settings.thickness = kClear;
    cloth.settings.airResistance = 0.7f;
    cloth.settings.turbulence = 0.25f;

    // What is drawn: twice as fine, and with two sides
    m_mesh.clear();
    m_binding.clear();
    constexpr u32 kWide = 2 * kColumns - 1, kHigh = 2 * kRows - 1;
    for (u32 side = 0; side < 2; ++side) {
        for (u32 y = 0; y < kHigh; ++y) {
            for (u32 x = 0; x < kWide; ++x) {
                const u32 r = y / 2, c = x / 2;
                physics::SoftBinding bound{};
                // Halfway between two, on the curve through four
                const auto along = [&](u32 at, u32 count, auto&& particle) {
                    const bool ends = at == 0 || at + 2 >= count;
                    const f32 out = ends ? 0.0f : -0.0625f;
                    const u32 all[4] = {particle(at > 0 ? at - 1 : at), particle(at), particle(at + 1), particle(min(at + 2, count - 1))};
                    for (u32 i = 0; i < 4; ++i) bound.particles[i] = all[i], bound.weights[i] = i == 0 || i == 3 ? out : 0.5f - out;
                };
                if (x % 2 && y % 2) {
                    const u32 all[4] = {index(r, c), index(r, c + 1), index(r + 1, c), index(r + 1, c + 1)};
                    for (u32 i = 0; i < 4; ++i) bound.particles[i] = all[i], bound.weights[i] = 0.25f;
                } else if (x % 2) {
                    along(c, kColumns, [&](u32 i) { return index(r, i); });
                } else if (y % 2) {
                    along(r, kRows, [&](u32 i) { return index(i, c); });
                } else {
                    for (u32& particle : bound.particles) particle = index(r, c);
                    bound.weights[0] = 1.0f;
                }
                m_binding.push(bound);
                m_mesh.positions.push({});
                m_mesh.normals.push({0, 1, 0});
                m_mesh.uvs.push(cut.picture(static_cast<f32>(x) / (kWide - 1), static_cast<f32>(y) / (kHigh - 1)));
            }
        }
        geometry::Submesh part;
        part.firstIndex = m_mesh.indices.size();
        part.material = side;
        for (u32 y = 0; y + 1 < kHigh; ++y) {
            for (u32 x = 0; x + 1 < kWide; ++x) {
                const u32 a = (side * kHigh + y) * kWide + x, b = a + 1, d = a + kWide, e = d + 1;
                if (side == 0) m_mesh.indices.pushAll(a, d, b, b, d, e);
                else m_mesh.indices.pushAll(a, b, d, b, e, d);
            }
        }
        part.indexCount = m_mesh.indices.size() - part.firstIndex;
        m_mesh.submeshes.push(part);
        if (inside == render::kInvalidId) break;
    }

    // Where it is fastened: around the neck, on top of what is there
    const Span<const Transform> joints = wearer.joints();
    limbsOf(wearer.look(), built, joints, m_limbs);
    const Transform unchest = inverse(joints[kChest]);
    m_pins.clear();
    m_line.clear();
    // Folds in which the line becomes as long as the cloth: each goes this far out.
    const f32 line = cut.wide * abs(cut.to - cut.from) * 0.8f, deep = cut.folds > 0.0f ? line * sqrt(max(cut.gathers * cut.gathers - 1.0f, 0.0f)) / (2.0f * cut.folds) : 0.0f;
    for (u32 c = 0; c < kColumns; ++c) {
        const f32 a = nt::lerp(cut.from, cut.to, static_cast<f32>(c) / (kColumns - 1));
        Vec3 p = joints[kChest].transformPoint({sin(a) * cut.wide * m_wide, 0.215f * built.torso - 0.5f * built.lowered, 0.015f + cos(a) * kDepth * built.chest});
        for (u32 pass = 0; pass < 6; ++pass) {
            for (const RoundedCone& limb : m_limbs) physics::pushOut(limb, kClear * 0.8f, p);
        }
        m_line.push(unchest.transformPoint(p));
        p += normalize(Vec3{sin(a), 0.25f, cos(a)}) * (deep * (0.5f - 0.5f * cos(static_cast<f32>(c) / (kColumns - 1) * cut.folds * kTwoPi)));
        m_pins.push(unchest.transformPoint(p));
    }
    reset();

    SoftBody shows;
    shows.body = &cloth;
    shows.mesh = &m_mesh;
    shows.binding = &m_binding;
    shows.materials.push(outside);
    if (inside != render::kInvalidId) shows.materials.push(inside);
    shows.before = &Cape::before, shows.shown = &Cape::shown, shows.user = this;
    entity = engine.world().create(LocalTransform{}, move(shows));
}

void Cape::destroy() {
    if (m_engine && m_engine->world().alive(entity)) m_engine->world().destroy(entity);
    m_engine = nullptr;
}

void Cape::setMaterials(render::MaterialId outside, render::MaterialId inside) {
    SoftBody* const shows = m_engine ? m_engine->world().getMut<SoftBody>(entity) : nullptr;
    if (!shows) return;
    shows->materials[0] = outside;
    if (shows->materials.size() > 1) shows->materials[1] = inside;
}

Transform Cape::place() const {
    const Transform& at = m_engine->world().get<LocalTransform>(m_wearer->entity)->value;
    return {at.translation - Vec3{0, m_wearer->height(), 0}, at.rotation, Vec3{m_size}};
}

void Cape::limbs(const Transform& place) {
    limbsOf(m_wearer->look(), m_wearer->kit().built, m_wearer->joints(), m_limbs);
    for (RoundedCone& c : m_limbs) c.a = place.transformPoint(c.a), c.b = place.transformPoint(c.b), c.radiusA *= m_size, c.radiusB *= m_size;
}

void Cape::reset() {
    // Spread out behind as wide as it is, and then it falls.
    const Transform at = m_last = place();
    const Transform chest = at * m_wearer->joints()[kChest];
    Array<Vec3> positions;
    const f32 around = abs(m_cut.to - m_cut.from), spread = min(around, max(0.62f * around, around - 1.3f));
    for (u32 r = 0; r < kRows; ++r) {
        const f32 v = static_cast<f32>(r) / (kRows - 1), down = v * m_cut.length;
        const f32 radius = min(nt::lerp(m_cut.wide * around, m_cut.hem, v) / spread, m_cut.wide + 0.8f * down);
        for (u32 c = 0; c < kColumns; ++c) {
            const Vec3 pin = m_pins[c];
            const f32 t = static_cast<f32>(c) / (kColumns - 1), a = nt::lerp(m_cut.from, m_cut.to, 0.5f) + (t - 0.5f) * spread;
            const Vec3 hangs{sin(a) * radius, pin.y - sqrt(max(down * down - square(radius - m_cut.wide), 0.0f)), 0.02f + cos(a) * radius};
            positions.push(chest.transformPoint(nt::lerp(pin, hangs, saturate(v * 8.0f))));
        }
    }
    cloth.place(positions.span());
    for (u32 c = 0; c < kColumns; ++c) cloth.pin(c);
    limbs(at);
    cloth.setLimbs(m_limbs.span());
    cloth.settings.wind = {0, 0, 1e-3f};
    if (physics::CharacterController* const walker = m_wearer->controller()) cloth.settings.ignore = walker->body();
    const f32 damping = cloth.settings.damping;
    cloth.settings.damping = 4.0f;
    for (u32 i = 0; i < 100; ++i) cloth.step(m_engine->physics(), 1.0f / 60.0f);
    cloth.settings.damping = damping;
}

void Cape::before(f32 dt, void* user) {
    Cape& cape = *static_cast<Cape*>(user);
    ecs::World& world = cape.m_engine->world();
    if (!world.alive(cape.m_wearer->entity)) return;
    const Transform at = cape.place();
    if (length(at.translation - cape.m_last.translation) > max(40.0f * dt, 1.0f)) {
        // Somewhere else all at once: it comes along as it is.
        const Transform change = at * inverse(cape.m_last);
        Array<Vec3> positions;
        for (const Vec3 p : cape.cloth.positions()) positions.push(change.transformPoint(p));
        cape.cloth.place(positions.span());
    }
    cape.m_last = at;
    const Transform chest = at * cape.m_wearer->joints()[kChest];
    for (u32 c = 0; c < kColumns; ++c) cape.cloth.pinTo(c, chest.transformPoint(cape.m_pins[c]));
    cape.limbs(at);
    cape.cloth.setLimbs(cape.m_limbs.span());
    if (physics::CharacterController* const walker = cape.m_wearer->controller()) cape.cloth.settings.ignore = walker->body();
    // It comes and goes, now from here and now from there.
    cape.m_time = modulo(cape.m_time + dt, 2000.0f);
    const f32 t = cape.m_time, strength = cape.breeze * (0.6f + 0.4f * sin(t * 0.53f) + 0.25f * sin(t * 1.37f + 1.0f)), way = 1.1f * sin(t * 0.21f) + 0.7f * sin(t * 0.47f + 2.0f);
    cape.cloth.settings.wind = cape.wind + Vec3{sin(way), 0.12f * sin(t * 0.91f), cos(way)} * strength + Vec3{0, 0, 1e-3f};
}

// The body is drawn as it moves now, which is a little further than the cloth knows.
void Cape::shown(Span<Vec3> particles, void* user) {
    Cape& cape = *static_cast<Cape*>(user);
    if (!cape.m_engine->world().alive(cape.m_wearer->entity) || particles.size() != kColumns * kRows) return;
    NT_PROFILE_ZONE("cape");
    const Transform at = cape.m_wearer->shownPlace();
    const Transform chest = at * cape.m_wearer->joints()[kChest];
    for (u32 c = 0; c < kColumns; ++c) {
        const Vec3 off = chest.transformPoint(cape.m_pins[c]) - particles[c];
        for (u32 r = 0; r < kRows / 2; ++r) particles[r * kColumns + c] += off * square(1.0f - static_cast<f32>(r) / (kRows / 2));
    }
    cape.limbs(at);
    for (const RoundedCone& limb : cape.m_limbs) {
        Aabb box = Aabb::empty();
        box.expand(limb.a), box.expand(limb.b);
        box = box.inflated(max(limb.radiusA, limb.radiusB) + kClear);
        for (u32 i = kColumns; i < particles.size(); ++i) {
            if (box.contains(particles[i])) physics::pushOut(limb, kClear * 0.7f, particles[i]);
        }
    }
}

} // namespace nt::characters
