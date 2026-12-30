#include <Nothonics/Packs/Medieval/Kit.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>

namespace nt::packs::medieval {

using namespace runtime;

bool MedievalKit::make(Engine& engine) {
    m_engine = &engine;
    m_count = 0;
    m_stocked = m_shapes.create(engine);
    if (!models.make(engine, m_stocked ? &m_shapes : nullptr)) return false;

    constexpr LinearColor kWood{0.62f, 0.42f, 0.22f, 1}, kClay{0.6f, 0.36f, 0.24f, 1}, kStone{0.55f, 0.5f, 0.43f, 1};
    flame = basics::makeFlames({.wide = 0.075f, .high = 0.42f});
    fire = basics::makeFlames({.wide = 0.25f, .high = 0.62f});
    candle = basics::makeCandle();
    sparks = basics::makeSparks();
    burst = basics::makeSparkBurst();
    splinters = basics::makeSplinters(kWood, 34, 0.017f, 4.5f);
    basics::addDust(splinters, kWood, 5, 0.4f, 0.12f, 0.9f, 0.13f);
    shards = basics::makeSplinters(kClay, 30, 0.013f, 4.0f);
    basics::addDust(shards, kClay, 5, 0.4f, 0.12f, 0.9f, 0.14f);
    dust = basics::makeSplinters(kStone, 26, 0.018f, 3.5f);
    basics::addDust(dust, kStone, 9, 0.8f, 0.2f, 1.6f, 0.2f);
    cloud = {};
    basics::addDust(cloud, kStone, 26, 1.9f, 0.9f, 3.2f, 0.24f);

    for (u32 i = 0; i < 3; ++i) {
        crack[i] = basics::makeCrack(0.85f + 0.17f * static_cast<f32>(i), 40 + i);
        shatter[i] = basics::makeShatter(0.8f + 0.2f * static_cast<f32>(i), 50 + i);
    }
    crumble[0] = basics::makeCrumble(0.9f, 60), crumble[1] = basics::makeCrumble(2.2f, 61);
    clang[0] = basics::makeClang(0.6f, 70), clang[1] = basics::makeClang(1.15f, 71);
    knock = basics::makeKnock(0.8f, 4);
    burning = basics::makeFire();
    creak = basics::makeCreak(1.5f, 21);

    for (SmashStyle& style : styles) style = {};
    const auto noise = [](SmashStyle& style, f32 volume, f32 pitch, bool alone, SmashStyle::When when = SmashStyle::When::Always) -> SmashStyle::Noise& {
        SmashStyle::Noise& n = style.noises.emplace();
        n.volume = volume, n.pitch = pitch, n.alone = alone, n.when = when;
        return n;
    };
    SmashStyle &ofWood = styles[static_cast<u32>(Stuff::Wood)], &ofClay = styles[static_cast<u32>(Stuff::Clay)], &ofStone = styles[static_cast<u32>(Stuff::Stone)], &ofMetal = styles[static_cast<u32>(Stuff::Metal)];
    noise(ofWood, 0.72f, 1.0f, true).sounds.pushAll(&crack[0], &crack[1], &crack[2]);
    noise(ofWood, 0.45f, 0.7f, false).sounds.push(&knock);
    ofWood.effects.push(&splinters);
    noise(ofClay, 0.58f, 1.0f, true).sounds.pushAll(&shatter[0], &shatter[1], &shatter[2]);
    ofClay.effects.push(&shards);
    noise(ofStone, 0.8f, 1.0f, true, SmashStyle::When::Early).sounds.push(&crumble[0]);
    noise(ofStone, 0.75f, 1.0f, false, SmashStyle::When::Last).sounds.push(&crumble[1]);
    noise(ofStone, 0.22f, 0.8f, false).sounds.push(&clang[1]);
    ofStone.effects.push(&dust), ofStone.sparks = &sparks, ofStone.cloud = &cloud;
    noise(ofMetal, 0.65f, 1.0f, true).sounds.push(&clang[0]);
    ofMetal.effects.push(&sparks), ofMetal.lightOut = &burst;
    masonry = {};
    noise(masonry, 0.4f, 1.0f, false).sounds.push(&clang[1]);
    masonry.effects.push(&sparks);
    return true;
}

void MedievalKit::update() { m_shapes.update({}); }

Aabb MedievalKit::boundsOf(Kind kind, u32 luck) const {
    const u32 better = m_stocked ? modelOf(kind) : packs::models::kNoKind;
    return better != packs::models::kNoKind && luck ? packs::models::boundsOf(better, packs::models::versionBy(better, luck)) : models.bounds(kind);
}

Entity MedievalKit::place(Kind kind, Vec3 at, f32 yaw, const Aabb& anchors, u32 luck) {
    const KindInfo& info = infoOf(kind);
    ecs::World& world = m_engine->world();
    Breakable breakable;
    breakable.desc.density = info.density;
    breakable.desc.toughness = info.toughness;
    breakable.desc.anchors = anchors;
    breakable.desc.crackRadius = max(0.5f, 0.45f * length(models.bounds(kind).max - models.bounds(kind).min));
    breakable.desc.debrisMass = info.debrisMass;
    breakable.desc.debrisFilter.layers = kDebrisLayer;
    breakable.desc.material.friction = 0.6f;
    breakable.desc.material.restitution = info.stuff == Stuff::Metal ? 0.25f : 0.12f;
    Smashable thing;
    thing.style = &styles[static_cast<u32>(info.stuff)];
    thing.blows = info.blows;
    thing.speed = info.speed;
    thing.pitch = kind == Kind::Urn || kind == Kind::GearLarge ? 0.75f : kind == Kind::Jug ? 1.25f : 1.0f;
    thing.looseAtLast = kind == Kind::Wall || kind == Kind::Door;
    thing.collapse = kind == Kind::Wall ? 3.2f : 0.0f;
    const Transform where{at, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}};
    ++m_count;
    if (kind == Kind::Torch || kind == Kind::Brazier) {
        const bool torch = kind == Kind::Torch;
        LightSource light;
        light.light.color = {1, 0.64f, 0.36f, 1};
        light.light.range = torch ? 8.5f : 10.0f;
        light.light.castShadows = !torch;
        light.light.intensity = torch ? 330.0f : 560.0f;
        const LightFlicker flicker{.intensity = light.light.intensity, .phase = static_cast<f32>(m_count) * 1.7f};
        AudioSource sound(burning, true);
        sound.voice.volume = torch ? 0.25f : 0.5f, sound.voice.pitch = 0.9f + 0.03f * static_cast<f32>(m_count % 8), sound.voice.minDistance = 1.0f;
        // The light is a little off the wall, so that it does not burn a hole into it
        const Vec3 top = torch ? Vec3{0, 0.36f, 0.3f} : Vec3{0, 0.82f, 0};
        thing.light = world.create(LocalTransform{Transform::fromTranslation(top)}, EffectPlayer{torch ? &flame : &fire}, light, flicker, move(sound));
    }
    if (!luck) luck = m_count * 7919u + 1u;
    const u32 better = m_stocked ? modelOf(kind) : packs::models::kNoKind;
    Entity entity;
    if (better != packs::models::kNoKind) {
        entity = m_shapes.placeBreakable(better, luck, where, breakable.desc);
        world.add(entity, thing), world.add(entity, Placed{kind});
    } else {
        breakable.model = &models.model(kind);
        entity = world.create(LocalTransform{where}, breakable, thing, Placed{kind});
    }
    if (!thing.light.isNull()) ecs::setParent(world, thing.light, entity); // whoever pushes it pushes its fire
    return entity;
}

bool MedievalKit::open(Entity chest, f32 seconds) {
    if (!m_stocked || !m_shapes.open(chest, seconds)) return false;
    const LocalTransform* const at = m_engine->world().get<LocalTransform>(chest);
    // The latch, and the hinges
    if (seconds > 0.0f && at && !m_engine->headless()) m_engine->playAt(at->value.translation, knock, 0.35f, 1.5f), m_engine->playAt(at->value.translation, creak, 0.5f, 1.0f);
    return true;
}

Kind MedievalKit::kindOf(Entity entity) const {
    const Placed* const placed = m_engine->world().get<Placed>(entity);
    return placed ? placed->kind : Kind::Count;
}

} // namespace nt::packs::medieval
