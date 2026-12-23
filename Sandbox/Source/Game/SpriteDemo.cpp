#include <Game/SpriteDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::packs::pixels;
using namespace nt::runtime;
using input::Control;
using physics::Joint2DDesc;
using physics::Shape2D;
using render::SpriteTexture;

namespace {
constexpr u32 kColumns = 60, kRows = 14;
constexpr Vec2 kCorner{-30.0f, 7.0f}; // the top left one of the map
constexpr StringView kKinds[] = {"Crate", "Ball", "Slime"};
u32 pictureOf(Picture p) { return static_cast<u32>(p); }
// Height of the ground in every column, in tiles
u32 heightAt(u32 x) { return x < 2 || x > kColumns - 3 ? 9 : x < 9 ? 4 : x < 11 ? 3 : x < 36 ? 2 : x < 42 ? 0 : x < 47 ? 2 : 3; }
} // namespace

bool SpriteDemo::build() {
    engine().physics2D().setGravity({0, -15.0f});
    for (u32 i = 0; i < pictureOf(Picture::Count); ++i) m_pictures[i] = engine().sprites().addTexture(drawPicture(static_cast<Picture>(i)), true);
    m_dot = engine().sprites().addTexture(drawDot(64));
    m_hills = engine().sprites().addTexture(drawHills(3, 512, 96), true);
    viewHeight = 14.0f;
    center = {0, 0.0f};
    m_waiting.clear(), m_things.clear(), m_slimes.clear(), m_lamps.clear();
    m_drag = {};
    buildLand();
    buildMachines();
    m_take = &controls().addAction("take", input::ActionType::Button);
    m_take->bind(Control::mouse(input::MouseControl::Left));
    m_add = &controls().addAction("add", input::ActionType::Button);
    m_add->bind(Control::mouse(input::MouseControl::Right));
    m_drive = &controls().addAction("drive", input::ActionType::Axis);
    m_drive->bindComposite1D(Control::key(platform::Key::A), Control::key(platform::Key::D));
    m_drive->bind(Control::gamepadAxis(platform::GamepadAxis::LeftX)).process(input::Processor::deadZone(0.2f));
    return true;
}

ecs::Entity SpriteDemo::sprite(SpriteTexture texture, Vec2 at, Vec2 size, f32 layer, LinearColor color) {
    SpriteRenderer look;
    look.texture = texture;
    look.sprite.size = size;
    look.sprite.layer = layer;
    look.sprite.color = color;
    return world().create(LocalTransform{Transform::fromTranslation({at.x, at.y, 0})}, move(look));
}

ecs::Entity SpriteDemo::solid(Entity entity, const Shape2D& shape, bool moves, f32 bounce) {
    Collider2D collider;
    collider.shape = shape;
    collider.desc.density = 1.0f;
    collider.desc.material.restitution = bounce;
    world().add(entity, move(collider));
    if (moves) world().add(entity, RigidBody2D{});
    return entity;
}

void SpriteDemo::buildLand() {
    for (u32 i = 0; i < 3; ++i) { // hills behind hills
        const f32 far = static_cast<f32>(2 - i);
        const LinearColor colors[] = {colorFromHex(0x5E7FA8), colorFromHex(0x49708A), colorFromHex(0x3A6152)};
        for (i32 x = -1; x <= 1; ++x) sprite(m_hills, {static_cast<f32>(x) * 34.0f + static_cast<f32>(i) * 9.0f, -3.6f + far * 1.5f}, {34.0f, 8.4f}, -20.0f + static_cast<f32>(i), colors[i]);
    }
    m_set.texture = engine().sprites().addTexture(drawTiles(), true);
    m_map.resize(kColumns, kRows);
    for (u32 x = 0; x < kColumns; ++x) {
        const u32 h = heightAt(x);
        for (u32 y = 0; y < h; ++y) m_map.set(x, kRows - 1 - y, render::tile(static_cast<u32>(y + 1 == h ? TilePicture::Grass : TilePicture::Earth)));
    }
    for (u32 x = 47; x < 52; ++x) m_map.set(x, 5, render::tile(static_cast<u32>(TilePicture::Stone)));
    world().create(LocalTransform{Transform::fromTranslation({kCorner.x, kCorner.y, 0})}, TileMapRenderer{.map = &m_map, .set = &m_set, .layer = -1.0f});
    Array<render::TileRectangle> areas;
    m_map.solidAreas([](render::Tile t) { return t != render::kNoTile; }, areas);
    for (const render::TileRectangle& area : areas) {
        const Vec2 half = Vec2{static_cast<f32>(area.width), static_cast<f32>(area.height)} * 0.5f;
        const Vec2 middle{kCorner.x + static_cast<f32>(area.x) + half.x, kCorner.y - static_cast<f32>(area.y) - half.y};
        const Entity e = solid(world().create(LocalTransform{Transform::fromTranslation({middle.x, middle.y, 0})}), Shape2D::makeBox(half), false);
        world().add(e, LightBlocker2D{half});
    }
}

void SpriteDemo::joinLater(Entity a, Entity b, Joint2DDesc desc) { m_waiting.push({a, b, desc}); }

void SpriteDemo::buildMachines() {
    // A bridge over the gap
    Entity before;
    for (u32 i = 0; i <= 8; ++i) {
        const f32 x = 6.0f + 0.75f * static_cast<f32>(i);
        Entity plank;
        if (i < 8) {
            plank = solid(sprite(m_pictures[pictureOf(Picture::Plank)], {x + 0.375f, -5.1f}, {0.74f, 0.2f}, 1.0f), Shape2D::makeBox({0.36f, 0.09f}));
            m_things.push(plank);
        }
        joinLater(before, plank, Joint2DDesc::revolute({}, {}, {x, -5.1f}));
        before = plank;
    }
    // A cart with two wheels on springs
    m_cart = solid(sprite(m_pictures[pictureOf(Picture::Plank)], {-6.0f, -3.9f}, {2.8f, 0.5f}, 2.0f), Shape2D::makeBox({1.4f, 0.22f}));
    for (i32 side = -1; side <= 1; side += 2) {
        const Vec2 at{-6.0f + 0.95f * static_cast<f32>(side), -4.35f};
        const Entity wheel = solid(sprite(m_pictures[pictureOf(Picture::Wheel)], at, {0.9f, 0.9f}, 3.0f), Shape2D::makeCircle(0.45f));
        world().getMut<Collider2D>(wheel)->desc.material.friction = 1.2f;
        Joint2DDesc axle = Joint2DDesc::wheel({}, {}, at, {0, 1}, 4.0f, 0.7f);
        axle.motor = true;
        axle.maxMotor = 14.0f;
        joinLater(m_cart, wheel, axle);
    }
    // A cross that a motor turns
    const Entity cross = sprite(m_pictures[pictureOf(Picture::Plank)], {13.5f, -1.0f}, {4.4f, 0.3f}, 1.0f);
    solid(cross, Shape2D::makeBox({2.2f, 0.14f}));
    Joint2DDesc motor = Joint2DDesc::revolute({}, {}, {13.5f, -1.0f});
    motor.motor = true, motor.motorSpeed = 1.1f, motor.maxMotor = 400.0f;
    joinLater({}, cross, motor);
    // A seesaw, and a heavy ball on a rope
    const Entity seesaw = solid(sprite(m_pictures[pictureOf(Picture::Plank)], {0.5f, -4.3f}, {5.0f, 0.24f}, 1.0f), Shape2D::makeBox({2.5f, 0.12f}));
    joinLater({}, seesaw, Joint2DDesc::revolute({}, {}, {0.5f, -4.3f}));
    sprite(m_pictures[pictureOf(Picture::Crate)], {0.5f, -4.7f}, {0.5f, 0.6f}, 0.5f);
    const Entity swing = solid(sprite(m_dot, {-14.0f, 3.0f}, {1.5f, 1.5f}, 1.0f, colorFromHex(0x3A3F47)), Shape2D::makeCircle(0.75f));
    joinLater({}, swing, Joint2DDesc::distance({}, {}, {-11.0f, 5.5f}, {-14.0f, 3.0f}));
    m_things.pushAll(m_cart, cross, seesaw, swing);

    for (u32 y = 0; y < 5; ++y) {
        for (u32 x = 0; x < 5 - y; ++x) add({-13.4f + static_cast<f32>(x) * 0.95f + 0.47f * static_cast<f32>(y), -4.5f + 0.95f * static_cast<f32>(y)}, 0);
    }
    add({18.0f, 1.0f}, 1), add({19.0f, 2.0f}, 2), add({3.5f, -2.0f}, 2), add({-3.0f, -2.0f}, 2);

    // Lamps on ropes, and one that goes with the mouse
    const Vec2 lamps[] = {{-9.0f, 1.0f}, {4.0f, 1.5f}, {18.5f, -0.5f}};
    const LinearColor colors[] = {{1, 0.75f, 0.4f, 1}, {0.5f, 0.75f, 1, 1}, {1, 0.45f, 0.35f, 1}};
    for (u32 i = 0; i < 3; ++i) {
        const Entity lamp = solid(sprite(m_pictures[pictureOf(Picture::Lamp)], lamps[i], {0.5f, 0.6f}, 4.0f), Shape2D::makeBox({0.22f, 0.28f}));
        LightSource2D light;
        light.light.radius = 9.0f, light.light.color = colors[i], light.light.intensity = 1.3f, light.light.size = 0.25f;
        world().add(lamp, move(light));
        joinLater({}, lamp, Joint2DDesc::rope({}, {}, lamps[i] + Vec2{0, 4.5f}, lamps[i] + Vec2{0, 0.25f}, 4.3f));
        m_lamps.push(lamp);
        m_things.push(lamp);
    }
}

ecs::Entity SpriteDemo::add(Vec2 at, u32 kind) {
    const Picture pictures[] = {Picture::Crate, Picture::Wheel, Picture::Slime};
    const f32 size = 0.9f;
    const Entity e = sprite(m_pictures[pictureOf(pictures[kind])], at, kind == 2 ? Vec2{1.05f, 0.75f} : Vec2{size, size}, 2.0f);
    if (kind == 0) solid(e, Shape2D::makeBox(Vec2{size * 0.5f}));
    else if (kind == 1) solid(e, Shape2D::makeCircle(size * 0.5f), true, 0.55f);
    else solid(e, Shape2D::makeCapsule({-0.2f, 0}, {0.2f, 0}, 0.34f), true, 0.3f), world().getMut<RigidBody2D>(e)->desc.fixedRotation = true;
    world().add(e, LightBlocker2D{kind == 0 ? Vec2{size * 0.5f} : Vec2{0.3f, 0.3f}, kind == 1 ? size * 0.5f : 0.0f});
    m_things.push(e);
    if (kind == 2) m_slimes.push(e);
    if (m_things.size() > 260) {
        for (u32 i = 0; i < m_things.size(); ++i) { // the oldest that was added by hand
            if (i < 60) continue;
            world().destroy(m_things[i]);
            const Entity gone = m_things[i];
            m_slimes.removeIf([&](Entity slime) { return slime == gone; });
            m_things.removeAt(i);
            break;
        }
    }
    ++m_made;
    return e;
}

void SpriteDemo::frame(f32 dt) {
    physics::World2D& physics = engine().physics2D();
    // Joints, as soon as there are bodies to join
    m_waiting.removeIf([&](Waiting& w) {
        w.desc.a = w.a.isNull() ? physics::BodyId{} : engine().body2DOf(w.a);
        w.desc.b = w.b.isNull() ? physics::BodyId{} : engine().body2DOf(w.b);
        if ((!w.a.isNull() && !w.desc.a.valid()) || (!w.b.isNull() && !w.desc.b.valid())) return false;
        if (w.b.isNull()) swap(w.desc.a, w.desc.b);
        const physics::JointId joint = physics.createJoint(w.desc);
        if (w.a == m_cart && !w.a.isNull()) (m_wheels[0].valid() && physics.alive(m_wheels[0]) ? m_wheels[1] : m_wheels[0]) = joint;
        return true;
    });

    // The mouse
    const Vec2 at = mouse2D();
    if (m_take->pressed()) {
        const physics::BodyId body = physics.bodyAt(at);
        if (body.valid() && physics.body(body).inverseMass > 0.0f) m_drag = physics.createJoint(Joint2DDesc::target(body, at, 400.0f / physics.body(body).inverseMass * 0.4f));
    }
    if (m_drag.valid() && physics.alive(m_drag)) {
        physics.setTarget(m_drag, at);
        if (!m_take->down()) physics.destroyJoint(m_drag), m_drag = {};
    }
    if (m_add->pressed() || (unattended() && frames() % 20 == 0)) add(unattended() ? Vec2{sin(static_cast<f32>(frames())) * 9.0f, 5.0f} : at, unattended() ? m_made % 3 : m_kind);
    const f32 drive = unattended() ? 0.6f : m_drive->value();
    for (const physics::JointId wheel : m_wheels) {
        if (!wheel.valid() || !physics.alive(wheel)) continue;
        physics.joint(wheel).desc.motorSpeed = -drive * 14.0f;
        physics.joint(wheel).desc.maxMotor = drive != 0.0f ? 14.0f : 2.0f;
        if (drive != 0.0f) physics.wake(engine().body2DOf(m_cart));
    }

    // Slimes hop, and are flat where they land
    for (u32 i = 0; i < m_slimes.size(); ++i) {
        const physics::BodyId body = engine().body2DOf(m_slimes[i]);
        if (!body.valid()) continue;
        const Vec2 v = physics.velocity(body);
        if (abs(v.y) < 0.05f && modulo(seconds() + static_cast<f32>(i) * 0.7f, 2.2f) < dt) physics.applyImpulse(body, Vec2{i % 2 ? 1.5f : -1.5f, 6.0f} / physics.body(body).inverseMass);
        const f32 squash = 1.0f + clamp(v.y * 0.05f, -0.25f, 0.25f) + 0.04f * sin(seconds() * 5.0f + static_cast<f32>(i));
        world().getMut<SpriteRenderer>(m_slimes[i])->sprite.size = {1.05f / squash, 0.75f * squash};
    }

    m_light += ((m_night ? 0.1f : 1.0f) - m_light) * (1.0f - exp(-3.0f * dt));
    Camera2DView& view = *world().getMut<Camera2DView>(eye());
    view.ambient = {m_light, m_light, lerp(m_light, 1.0f, 0.06f), 1};
    engine().clearColor = lerp(colorFromHex(0x0B1020), colorFromHex(0x8EC5E8), saturate((m_light - 0.1f) / 0.9f));
    for (const Entity lamp : m_lamps) world().getMut<LightSource2D>(lamp)->enabled = m_light < 0.98f;
    if (unattended() && frames() == 240) m_night = true;
    engine().drawPhysics = m_drawing;
    const f32 pan = clamp(world().get<LocalTransform>(m_cart)->value.translation.x, -16.0f, 16.0f);
    center.x += (pan - center.x) * (1.0f - exp(-2.0f * dt));
}

void SpriteDemo::widgets(ui::Context& ui) {
    const physics::World2D& physics = engine().physics2D();
    ui.labelFormat("%u bodies in 2D", physics.bodyCount());
    ui.checkbox("Night: lamps with shadows", m_night);
    ui.checkbox("Colliders", m_drawing);
    ui.combo("Add", m_kind, kKinds);
    ui.paragraph("Left mouse button: take something. Right: add one. A and D: drive the cart.");
}

} // namespace sandbox
