#include <Nothonics/Packs/Places/Wildlife.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Places/Land.h>

namespace nt::packs::places {

using namespace runtime;

namespace {
using Kind = Wildlife::Kind;
using Doing = Wildlife::Doing;
struct Row {
    const char* model; // of the library; of those that walk: the name of their body for the wardrobe
    u32 wanted;        // around whoever travels
    f32 near, far;     // m: where they appear
    f32 gone;          // m: where they are taken away
    u32 group;         // so many come together at most
    f32 fears;         // m: how near somebody may come
    f32 speed;         // m/s, in the air or in flight
    f32 size;
    f32 beat;          // of its wings, radians per second
    u32 colors[3];     // of its versions
};
constexpr Row kRows[] = {
    {"Wildlife/Songbird", 6, 14, 40, 85, 3, 7.0f, 9.0f, 1.0f, 52.0f, {0x8A6B4A, 0x6E5A48, 0x9A8A5A}},
    {"Wildlife/Rook", 3, 18, 46, 95, 3, 10.0f, 10.0f, 1.0f, 22.0f, {0x202024, 0x26262C, 0x1C1C20}},
    {"Wildlife/Gull", 4, 22, 60, 120, 2, 9.0f, 9.0f, 1.0f, 15.0f, {0xE8E8E4, 0xDCDCD8, 0xF0F0EC}},
    {"Wildlife/Raptor", 2, 60, 120, 200, 1, 0.0f, 11.0f, 1.0f, 2.5f, {0x6A4E36, 0x4A3A2E, 0x7A5A3A}},
    {"Wildlife/Butterfly", 7, 4, 20, 34, 1, 0.0f, 1.3f, 1.0f, 55.0f, {0xFFFFFF, 0xFFFFFF, 0xFFFFFF}},
    {"Wildlife/Firefly", 14, 3, 26, 38, 2, 0.0f, 0.35f, 1.0f, 0.0f, {0xD8FF70, 0xE8FF80, 0xC8F060}},
    {"Wildlife/Frog", 3, 6, 28, 44, 1, 4.0f, 2.6f, 1.0f, 0.0f, {0x5E7A3A, 0x6A6A3A, 0x7A5A3A}},
    {"Wildlife/Minnow", 1, 6, 34, 60, 1, 0.0f, 1.6f, 1.0f, 0.0f, {0x9AA6A8, 0xA8A890, 0x8A9AA0}},
    {"Stag", 2, 44, 75, 125, 2, 16.0f, 9.0f, 1.0f, 0.0f, {}},
    {"Hare", 2, 30, 60, 105, 1, 13.0f, 8.5f, 0.45f, 0.0f, {}},
    {"Fox", 1, 40, 70, 115, 1, 15.0f, 7.5f, 0.6f, 0.0f, {}},
    {"Goat", 2, 40, 75, 125, 2, 14.0f, 6.5f, 0.8f, 0.0f, {}},
};
constexpr u32 kWings[4][2] = {{0xF2F0E6, 0xF2F0E6}, {0xE8C84A, 0xF0DA7A}, {0xE0703A, 0xC85A2A}, {0x7F9AE0, 0x9AB0F0}}; // of butterflies: fore and hind
constexpr u32 kVersions = 3, kTones = 4;
constexpr u32 kBeasts = 3; // that walk, at a time: each is a whole body
const Row& rowOf(Kind kind) { return kRows[static_cast<u32>(kind)]; }
Vec3 level(Vec3 v) { return {v.x, 0, v.z}; }
Vec3 toward(f32 angle) { return {sin(angle), 0, cos(angle)}; }
// The walker who is nearest, and how far away
f32 nearest(Span<const Vec3> walkers, Vec3 at, Vec3* who = nullptr) {
    f32 best = 1e9f;
    for (const Vec3 w : walkers) {
        const f32 off = length(level(w - at));
        if (off >= best) continue;
        best = off;
        if (who) *who = w;
    }
    return best;
}
bool bird(Kind kind) { return kind <= Kind::Raptor; }
bool tiny(Kind kind) { return kind == Kind::Butterfly || kind == Kind::Firefly; }
} // namespace

f32 Wildlife::fears(Kind kind) { return rowOf(kind).fears; }

u32 Wildlife::count(Kind kind) const {
    u32 n = 0;
    for (const UniquePtr<Being>& b : m_beings) n += b->animal.kind == kind;
    return n;
}

bool Wildlife::lives(Kind kind, const Site& s, f32 hour, f32 rain) {
    constexpr u32 C = 1u << 1, G = 1u << 2, F = 1u << 3, H = 1u << 4, M = 1u << 5, D = 1u << 6, S = 1u << 7, T = 1u << 8, O = 1u;
    const u32 bit = 1u << static_cast<u32>(s.biome);
    const bool day = hour > 5.5f && hour < 20.5f, night = hour >= 21.0f || hour <= 4.5f, wild = s.road > 12.0f; // away from roads and towns
    switch (kind) {
    case Kind::Songbird: return day && rain < 0.6f && (bit & (C | G | F | H | M | S | T));
    case Kind::Rook: return day && rain < 0.8f && (bit & (G | H | T));
    case Kind::Gull: return day && (bit & (C | O));
    case Kind::Raptor: return day && rain < 0.5f && (bit & (H | M | D | G | T));
    case Kind::Butterfly: return hour > 7.0f && hour < 19.0f && rain < 0.1f && s.snow < 0.2f && (bit & (G | F | H | S));
    case Kind::Firefly: return night && rain < 0.4f && s.snow < 0.2f && (bit & (F | S | G));
    case Kind::Frog: return s.snow < 0.2f && s.water > 0.05f && s.water < 3.5f && (bit & (S | G | F | H));
    case Kind::Fish: return s.water <= 0.0f && s.snow < 0.7f;
    case Kind::Deer: return wild && ((bit & F) || ((bit & (G | H)) && s.woods > 0.2f));
    case Kind::Hare: return wild && (bit & (G | H | T));
    case Kind::Fox: return wild && (bit & (F | T | H));
    case Kind::Goat: return wild && (bit & (M | H));
    default: return false;
    }
}

void Wildlife::create(Engine& engine, models::ModelLibrary& library, models::Wardrobe* wardrobe) {
    clear();
    m_engine = &engine, m_library = &library, m_wardrobe = wardrobe;
    m_shapes.resize(static_cast<u32>(Kind::Count) * kVersions * kTones);
}

void Wildlife::clear() {
    while (!m_beings.empty()) remove(m_beings.size() - 1);
    m_shapes.clear();
    for (UniquePtr<characters::CreatureKit>& kit : m_kits) {
        if (kit && m_wardrobe) m_wardrobe->forget(kit.get());
        kit.reset();
    }
    m_engine = nullptr, m_library = nullptr, m_wardrobe = nullptr;
}

void Wildlife::remove(u32 index) {
    Being& b = *m_beings[index];
    if (b.body.exists()) b.body.destroy();
    for (const render::InstanceId id : b.parts) {
        if (id != render::kInvalidId) m_engine->scene().removeInstance(id);
    }
    m_beings[index] = move(m_beings.back()), m_beings.pop();
}

void Wildlife::fly(Being& b, Vec3 to, f32 high, f32 speed) {
    b.from = b.animal.at, b.animal.home = to, b.high = high, b.t = 0.0f;
    b.span = max(distance(b.from, to) / max(speed, 0.1f), 0.4f);
    b.animal.doing = Doing::Flies;
    if (const Vec3 way = level(to - b.from); length(way) > 0.01f) b.animal.heading = normalize(way);
}

bool Wildlife::spawn(Kind kind, Vec3 seen, Span<const Vec3> walkers, SiteOf site) {
    const Row& row = rowOf(kind);
    const f32 angle = between(0.0f, kTwoPi);
    Vec3 p = level(seen) + toward(angle) * between(row.near, row.far) * range;
    Site s;
    if (!site(p.x, p.z, s) || !lives(kind, s, hour, rain)) return false;
    const bool circles = kind == Kind::Raptor || (kind == Kind::Gull && chance() < 0.6f), swims = kind == Kind::Fish;
    if (!circles && !swims && (!s.free || s.water < 0.3f || nearest(walkers, p) < (row.fears + 5.0f) * range)) return false;
    p.y = s.height;
    const u32 group = 1 + m_random.nextU32() % row.group;
    for (u32 g = 0; g < group && m_beings.size() < most; ++g) {
        Vec3 at = p;
        if (g > 0 && !circles) { // beside the first one
            at = p + toward(between(0.0f, kTwoPi)) * (walks(kind) ? between(3.0f, 7.0f) : between(0.6f, 2.5f));
            Site beside;
            if (!site(at.x, at.z, beside) || !beside.free || beside.water < 0.3f) continue;
            at.y = beside.height;
        }
        m_beings.push(makeUnique<Being>());
        Being& b = *m_beings.back();
        b.animal.kind = kind, b.animal.home = b.animal.at = at, b.animal.heading = toward(between(0.0f, kTwoPi));
        b.luck = m_random.nextU32(), b.size = row.size * between(0.9f, 1.12f), b.phase = between(0.0f, 6.0f), b.clock = between(1.0f, 5.0f);
        b.shape = (static_cast<u32>(kind) * kVersions + b.luck % kVersions) * kTones + (kind == Kind::Butterfly ? b.luck / 8 % kTones : 0u);
        b.grown = tiny(kind) || kind == Kind::Frog ? 0.0f : 1.0f;
        if (circles) {
            const bool hawk = kind == Kind::Raptor;
            b.wide = hawk ? between(25.0f, 55.0f) : between(14.0f, 34.0f), b.high = hawk ? between(45.0f, 80.0f) : between(11.0f, 26.0f);
            b.t = between(0.0f, kTwoPi) + static_cast<f32>(g), b.animal.doing = Doing::Circles;
            b.animal.at = at + toward(b.t) * b.wide + Vec3{0, b.high, 0};
        } else if (bird(kind)) { // it comes through the air and sits down
            b.animal.at = at + toward(angle + between(-0.8f, 0.8f)) * between(24.0f, 40.0f) + Vec3{0, between(7.0f, 14.0f), 0};
            fly(b, at, between(1.0f, 4.0f), row.speed);
        } else if (tiny(kind)) {
            b.animal.at.y += between(0.4f, 1.3f), b.from = b.animal.at, b.animal.doing = Doing::Moves;
        } else if (swims) { // out of the water and in again
            b.animal.at.y = s.surface - 0.1f, b.from = b.animal.at, b.animal.home = b.animal.at + b.animal.heading * between(0.9f, 1.5f);
            b.high = between(0.4f, 0.7f), b.span = 0.85f, b.animal.doing = Doing::Leaps;
            m_fish = between(2.5f, 8.0f);
        } else if (walks(kind) && m_wardrobe && m_engine && !m_engine->headless()) {
            UniquePtr<characters::CreatureKit>& kit = m_kits[static_cast<u32>(kind)];
            if (!kit) {
                kit = makeUnique<characters::CreatureKit>();
                characters::CreatureLook look;
                look.model = Name(row.model), look.detail = 1.35f;
                m_wardrobe->dress(look, b.luck, *kit);
            }
            b.body.create(*m_engine, *kit, at + Vec3{0, 0.05f, 0}, atan2(-b.animal.heading.x, -b.animal.heading.z), b.size);
        }
    }
    return true;
}

void Wildlife::think(Vec3 seen, Span<const Vec3> walkers, SiteOf site) {
    u32 beasts = 0;
    for (u32 i = m_beings.size(); i-- > 0;) {
        Being& b = *m_beings[i];
        const Kind kind = b.animal.kind;
        if (length(level((b.animal.doing == Doing::Circles ? b.animal.home : b.animal.at) - seen)) > rowOf(kind).gone * range) {
            remove(i);
            continue;
        }
        beasts += walks(kind);
        // Night falls, rain comes: who does not live here now goes. Those that walk stay: they have nowhere to go
        Site s;
        if (!b.goes && !walks(kind) && kind != Kind::Fish && site(b.animal.home.x, b.animal.home.z, s) && !lives(kind, s, hour, rain) && b.animal.doing != Doing::Leaps) b.goes = true;
    }
    for (u32 k = 0; k < static_cast<u32>(Kind::Count); ++k) {
        const Kind kind = static_cast<Kind>(k);
        if (count(kind) >= static_cast<u32>(static_cast<f32>(kRows[k].wanted) * much + 0.5f) || m_beings.size() >= most) continue;
        if ((walks(kind) && beasts >= kBeasts) || (kind == Kind::Fish && m_fish > 0.0f)) continue;
        spawn(kind, seen, walkers, site);
    }
}

void Wildlife::live(Being& b, f32 dt, Vec3 seen, Span<const Vec3> walkers, SiteOf site) {
    (void)seen;
    Animal& a = b.animal;
    const Kind kind = a.kind;
    const Row& row = rowOf(kind);
    Vec3 who{};
    const f32 near = nearest(walkers, a.at, &who), fear = row.fears * range;
    const Vec3 flight = near < 1e8f && length(level(a.at - who)) > 0.01f ? normalize(level(a.at - who)) : a.heading; // away from them
    const auto arc = [&]() { // along a flight or a leap; true at its end
        b.t += dt / b.span;
        const f32 s = min(b.t, 1.0f), before = a.at.y;
        a.at = lerp(b.from, a.home, s);
        a.at.y += b.high * 4.0f * s * (1.0f - s);
        b.pitch = clamp((a.at.y - before) / max(dt * row.speed, 0.001f), -0.8f, 0.8f);
        return b.t >= 1.0f;
    };
    if (tiny(kind) || kind == Kind::Frog) b.grown = saturate(b.grown + (b.goes ? -dt : dt) * 1.2f);
    b.phase += row.beat * dt;

    if (bird(kind)) {
        switch (a.doing) {
        case Doing::Circles: {
            if (b.goes) {
                fly(b, a.at + a.heading * 150.0f + Vec3{0, 20.0f, 0}, 0.0f, row.speed);
                a.doing = Doing::Leaves;
                break;
            }
            b.t += dt * row.speed / b.wide;
            a.at = a.home + toward(b.t) * b.wide + Vec3{0, b.high + 1.5f * sin(m_time * 0.3f + b.phase * 0.01f), 0};
            a.heading = toward(b.t + kHalfPi), b.roll = -0.3f, b.pitch = 0.0f;
            break;
        }
        case Doing::Flies:
        case Doing::Leaves: {
            if (!arc()) break;
            if (a.doing == Doing::Leaves) {
                b.grown = -1.0f; // gone
                break;
            }
            Site s;
            if (!b.goes && site(a.home.x, a.home.z, s) && s.free && s.water > 0.3f && nearest(walkers, a.home) > fear) {
                a.at = {a.home.x, s.height, a.home.z}, a.doing = Doing::Rests, b.clock = between(0.5f, 2.0f), b.pitch = b.roll = 0.0f, b.t = 1.0f;
            } else if (!b.goes && ++b.tries < 3) fly(b, a.at + toward(atan2(flight.x, flight.z) + between(-0.9f, 0.9f)) * between(20.0f, 34.0f), between(3.0f, 7.0f), row.speed);
            else fly(b, a.at + a.heading * 140.0f + Vec3{0, 45.0f, 0}, 0.0f, row.speed), a.doing = Doing::Leaves;
            break;
        }
        default: { // on the ground: it hops about, until somebody comes
            if (b.goes || near < fear) {
                b.tries = 0;
                const Vec3 to = a.at + toward(atan2(flight.x, flight.z) + between(-0.9f, 0.9f)) * between(22.0f, 40.0f);
                Site s;
                fly(b, {to.x, site(to.x, to.z, s) ? s.height : a.at.y, to.z}, between(4.0f, 9.0f), row.speed);
                if (b.goes) fly(b, a.at + a.heading * 140.0f + Vec3{0, 45.0f, 0}, 0.0f, row.speed), a.doing = Doing::Leaves;
                break;
            }
            if (b.t < 1.0f) { // a hop
                b.t += dt / b.span;
                const f32 s = min(b.t, 1.0f);
                a.at = lerp(b.from, a.home, s);
                a.at.y += 0.07f * b.size * sin(s * kPi);
            } else if ((b.clock -= dt) < 0.0f) {
                b.clock = between(0.6f, 2.6f), a.heading = toward(between(0.0f, kTwoPi));
                const Vec3 to = a.at + a.heading * between(0.15f, 0.5f);
                Site s;
                if (site(to.x, to.z, s) && s.free && s.water > 0.3f) b.from = a.at, a.home = {to.x, s.height, to.z}, b.t = 0.0f, b.span = 0.26f;
            }
        }
        }
        return;
    }
    if (tiny(kind)) { // they wander around where they live
        if (a.doing == Doing::Rests) {
            if ((b.clock -= dt) < 0.0f) a.doing = Doing::Moves, b.clock = 0.0f;
            return;
        }
        const Vec3 way = b.from - a.at;
        if (length(way) < 0.25f || (b.clock -= dt) < 0.0f) {
            if (kind == Kind::Butterfly && length(way) < 0.25f && chance() < 0.3f) a.doing = Doing::Rests; // on a flower
            const Vec3 p = a.home + toward(between(0.0f, kTwoPi)) * between(0.5f, 4.5f);
            Site s;
            const bool low = kind == Kind::Butterfly && chance() < 0.3f;
            b.from = site(p.x, p.z, s) && s.free ? Vec3{p.x, s.height + (low ? 0.3f : between(0.4f, 1.6f)), p.z} : a.home + Vec3{0, 0.8f, 0};
            b.clock = between(1.5f, 4.5f);
            return;
        }
        const Vec3 to = normalize(way);
        a.at += (to * row.speed + Vec3{0.5f * cos(m_time * 5.0f + b.phase), 0.7f * sin(m_time * 7.0f + b.phase), 0.5f * sin(m_time * 4.3f + b.phase)} * (kind == Kind::Butterfly ? 1.0f : 0.25f)) * dt;
        if (length(level(to)) > 0.2f) a.heading = normalize(level(to));
        return;
    }
    if (kind == Kind::Fish) {
        if (arc()) {
            b.grown = -1.0f;
            if (m_engine) m_engine->ripple({.at = a.at, .strength = 0.9f, .seconds = 2.2f});
        }
        return;
    }
    if (kind == Kind::Frog) {
        if (a.doing == Doing::Leaps) {
            if (!arc()) return;
            Site s;
            if (!site(a.home.x, a.home.z, s) || s.water <= 0.05f) { // it is in the water
                b.grown = -1.0f;
                if (m_engine) m_engine->ripple({.at = a.home, .strength = 0.7f});
            } else a.at.y = s.height, a.doing = Doing::Rests, b.pitch = 0.0f;
        }
        if (near > fear + 3.0f) b.tries = 0;
        if (b.grown < 0.0f || near >= fear || b.tries > 5) return;
        // To the water, in a few leaps
        Vec3 best = flight;
        f32 wet = 1e9f;
        for (u32 i = 0; i < 8; ++i) {
            const Vec3 d = toward(static_cast<f32>(i) * kPi * 0.25f);
            Site s;
            if (site(a.at.x + d.x * 1.5f, a.at.z + d.z * 1.5f, s) && s.water - 0.3f * dot(d, flight) < wet) wet = s.water - 0.3f * dot(d, flight), best = d;
        }
        const Vec3 to = a.at + best * 1.1f;
        Site s;
        a.heading = best, b.from = a.at, a.home = {to.x, site(to.x, to.z, s) ? (s.water <= 0.0f ? s.surface : s.height) : a.at.y, to.z};
        b.t = 0.0f, b.span = 0.42f, b.high = 0.32f, a.doing = Doing::Leaps, ++b.tries;
        return;
    }
    // Those that walk: they graze, look up, and run
    if (b.body.exists()) a.at = b.body.feet();
    const auto fine = [&](Vec3 p) {
        Site s;
        return site(p.x, p.z, s) && s.free && s.water > 0.8f;
    };
    b.clock -= dt;
    if (near < fear && a.doing != Doing::Flees) a.doing = Doing::Flees, b.clock = 0.0f;
    if (a.doing == Doing::Flees) {
        if (near > 42.0f * range) a.doing = Doing::Rests, b.clock = between(2.0f, 5.0f), b.velocity = {};
        else if (b.clock <= 0.0f) { // away from them, but not into a river or a house
            b.clock = 0.3f;
            Vec3 way = flight;
            for (u32 i = 0; i < 5 && !fine(a.at + way * 5.0f); ++i) way = Quat::fromAxisAngle({0, 1, 0}, (i % 2 ? -0.8f : 0.8f) * static_cast<f32>(i / 2 + 1)).rotate(flight);
            a.heading = way, b.velocity = way * row.speed;
        }
    } else if (a.doing == Doing::Moves) {
        const Vec3 way = level(a.home - a.at);
        if (length(way) < 0.6f || b.clock <= 0.0f) a.doing = Doing::Rests, b.clock = between(3.0f, 9.0f), b.velocity = {};
        else a.heading = normalize(way), b.velocity = a.heading * 1.3f;
    } else {
        b.velocity = {};
        if (near < fear + 12.0f && b.body.exists()) b.body.lookAt(who + Vec3{0, 1.4f, 0});
        if (b.clock <= 0.0f) {
            const Vec3 to = a.at + toward(between(0.0f, kTwoPi)) * between(3.0f, 8.0f);
            if (fine(to)) a.home = to, a.doing = Doing::Moves, b.clock = 7.0f;
            else b.clock = 1.0f;
        }
    }
    if (b.body.exists()) return b.body.update(dt);
    a.at += b.velocity * dt;
    Site s;
    if (site(a.at.x, a.at.z, s)) a.at.y = s.height;
}

void Wildlife::step(f32 dt) {
    for (const UniquePtr<Being>& b : m_beings) {
        if (b->body.exists()) b->body.walk(b->velocity, atan2(-b->animal.heading.x, -b->animal.heading.z), dt);
    }
}

void Wildlife::show(Being& b) {
    const Kind kind = b.animal.kind;
    if (walks(kind)) return;
    Shape& shape = m_shapes[b.shape];
    const Row& row = rowOf(kind);
    const u32 version = 1 + b.shape / kTones % kVersions, tone = b.shape % kTones;
    if (!shape.asked) shape.asked = true, shape.model = m_library->load(models::findKind(row.model), version);
    const Model* const model = shape.model.get();
    if (!model) return;
    render::Scene& scene = m_engine->scene();
    if (shape.parts.empty()) {
        const u32 color = row.colors[version - 1];
        const models::Tint tints[] = {{Name("main"), kind == Kind::Butterfly ? kWings[tone][0] : color}, {Name("light"), kWings[tone][1]}, {Name("glow"), color}};
        const Array<render::MaterialId> looks = m_library->looksOf(*model, 1, tints);
        model->forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId> materials, const Mat4& node) {
            Shape::Part& part = shape.parts.emplace();
            part.mesh = mesh, part.node = node;
            const f32 x = node.transformPoint({}).x;
            part.side = abs(x) < 1e-4f ? 0.0f : sign(x);
            for (u32 i = 0; i < materials.size(); ++i) part.looks.push(i < looks.size() && looks[i] != render::kInvalidId ? looks[i] : materials[i]);
        });
    }
    // Wings: spread and beating in the air, laid back on the ground. Butterflies fold them up
    const bool air = b.animal.doing == Doing::Flies || b.animal.doing == Doing::Leaves || b.animal.doing == Doing::Circles || b.animal.doing == Doing::Moves;
    f32 lift = 0.0f;
    if (kind == Kind::Butterfly) lift = air ? 0.6f + 0.85f * sin(b.phase) : 1.35f + 0.1f * sin(m_time * 2.0f + b.phase);
    else if (b.animal.doing == Doing::Circles) lift = 0.12f + (kind == Kind::Gull ? 0.35f : 0.1f) * sin(b.phase);
    else if (air) lift = (kind == Kind::Songbird ? 0.95f : 0.7f) * sin(b.phase);
    f32 size = b.size * max(b.grown, 0.001f);
    if (kind == Kind::Firefly) size *= 0.15f + 0.85f * smoothstep(0.35f, 0.75f, 0.5f + 0.5f * sin(m_time * 1.4f + static_cast<f32>(b.luck % 64))); // it glows and goes dark
    const Vec3 ahead = b.animal.heading;
    const Quat turn = Quat::fromAxisAngle({0, 1, 0}, atan2(ahead.x, ahead.z)) * Quat::fromAxisAngle({1, 0, 0}, -b.pitch - (bird(kind) && !air ? 0.45f : 0.0f)) * Quat::fromAxisAngle({0, 0, 1}, b.roll);
    const Mat4 body = Transform{b.animal.at, turn, Vec3{size}}.toMat4();
    for (u32 i = 0; i < shape.parts.size() && i < 3; ++i) {
        const Shape::Part& part = shape.parts[i];
        Mat4 place = body * part.node;
        if (part.side != 0.0f) {
            const bool folded = !air && kind != Kind::Butterfly;
            place = place * (folded ? Transform{{}, Quat::fromAxisAngle({0, 1, 0}, 1.4f * part.side) * Quat::fromAxisAngle({0, 0, 1}, -0.35f * part.side), Vec3{0.7f, 1.0f, 1.0f}} : Transform::fromRotation(Quat::fromAxisAngle({0, 0, 1}, lift * part.side))).toMat4();
        }
        if (b.parts[i] == render::kInvalidId) b.parts[i] = scene.addInstance(part.mesh, part.looks.span(), place, false);
        else scene.setTransform(b.parts[i], place);
    }
}

void Wildlife::update(f32 dt, Vec3 seen, Span<const Vec3> walkers, SiteOf site) {
    m_time += dt, m_fish -= dt;
    if ((m_think -= dt) <= 0.0f) m_think = 0.2f, think(seen, walkers, site);
    const bool seenAtAll = m_engine && !m_engine->headless() && m_library;
    for (u32 i = m_beings.size(); i-- > 0;) {
        Being& b = *m_beings[i];
        live(b, dt, seen, walkers, site);
        if (b.grown < 0.0f || (b.goes && b.grown <= 0.0f && (tiny(b.animal.kind) || b.animal.kind == Kind::Frog))) {
            remove(i);
            continue;
        }
        if (seenAtAll) show(b);
    }
}

} // namespace nt::packs::places
