#include <Game/DuelDemo.h>
#include <Game/Sounds.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using input::Control;
using physics::Shape;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
constexpr f32 kArena = 8.0f; // radius
constexpr StringView kSkills[] = {"Squire", "Knight", "Champion"};
constexpr const char* kFighters[] = {"You", "Rival"};
CVar<bool> gWatch("sandbox.watch", true, "Unattended duels are seen from the side; false: over the shoulder");
CVar<bool> gHitBoxes("sandbox.hitBoxes", false, "Draw the hit boxes of the Duel demo");
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
Vec3 level(Vec3 v) { return {v.x, 0, v.z}; }
Vec3 unit(Vec3 v, Vec3 otherwise = {0, 0, -1}) {
    const f32 size = length(v);
    return size > 1e-4f ? v * (1.0f / size) : otherwise;
}
} // namespace

// --- The place ----------------------------------------------------------------------------------------------------------------------

bool DuelDemo::build() {
    free = false;
    panel = {16, 150};
    m_hitBoxes = gHitBoxes.get();
    setSun(0.5f, 2.4f, 80000.0f, 0xFFE3C0);
    ground(44.0f, 0x9C9284, 0x7E7568);
    buildArena();
    describeEffects();

    const u32 blue[] = {0, 0x2A1B12, 0, 0x3C4654, 0x34373E, 0, 0xB9BEC6, 0x2456A6}, red[] = {0xA8714E, 0x151210, 0, 0x4A3A34, 0x2E2A2A, 0, 0x8E8A86, 0xA32A22};
    m_kits[0].make(engine(), {.armor = true, .fists = true}, blue);
    m_kits[1].make(engine(), {.armor = true, .fists = true, .build = 1.06f}, red);
    m_gear = Fighter::makeGear(engine());
    m_colors[0] = paint(0x2456A6, 0.55f);
    m_colors[1] = paint(0xA32A22, 0.55f);
    makeHumanBones(m_kits[0].skeleton, m_bones, m_rest, m_joints);
    m_binding.setup(m_kits[0].skeleton, m_joints.span(), m_rest.span());

    for (u32 i = 0; i < 3; ++i) m_clang[i] = makeClang(0.85f + 0.16f * static_cast<f32>(i), 31 + i);
    m_parry = makeClang(1.6f, 77);
    m_knock = makeKnock(0.8f, 4);
    m_whoosh[0] = makeWhoosh(0.24f, 8);
    m_whoosh[1] = makeWhoosh(0.34f, 9);
    m_thud = makeThud(6);
    m_steps[0] = makeStep(1);
    m_steps[1] = makeStep(2);

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_run = button("run", Key::LeftShift, GamepadButton::LeftShoulder);
    m_attack = button("attack", Key::J, GamepadButton::X);
    m_attack->bind(Control::mouse(input::MouseControl::Left));
    m_thrust = button("thrust", Key::F, GamepadButton::Y);
    m_block = button("block", Key::K, GamepadButton::RightShoulder);
    m_block->bind(Control::mouse(input::MouseControl::Right));
    m_dodge = button("dodge", Key::Space, GamepadButton::B);
    m_boxes = button("hit boxes", Key::H);
    m_again = button("again", Key::R);
    m_keep = button("keep in view", Key::Q, GamepadButton::RightStick);
    m_follow.distance = 3.3f;
    m_follow.pivot = {0, 1.45f, 0};
    m_follow.shoulder = {0.75f, 0.22f, 0};
    m_follow.lag = 0.09f;
    m_wins[0] = m_wins[1] = m_round = 0;
    newRound();
    m_skill = unattended() ? 1 : 0;
    captureMouse(true);
    return true;
}

void DuelDemo::buildArena() {
    const render::MaterialId stone = paint(0x8F877B, 0.9f), dark = paint(0x6B645B, 0.9f), wood = paint(0x5F432B, 0.85f), iron = paint(0x3A3D42, 0.45f, 1.0f);
    constexpr u32 kSides = 24;
    for (u32 i = 0; i < kSides; ++i) {
        const f32 a = kTwoPi * (static_cast<f32>(i) + 0.5f) / static_cast<f32>(kSides), r = kArena + 0.9f;
        const Quat turned = about({0, 1, 0}, -a);
        const Vec3 out{cos(a), 0, sin(a)};
        block(out * r + Vec3{0, 0.55f, 0}, {0.6f, 1.1f, 2.42f}, i % 2 ? stone : dark, 0.0f, turned);
        decor(out * r + Vec3{0, 1.15f, 0}, cube({0.75f, 0.12f, 2.5f}), stone, turned);
    }
    m_fires.clear();
    m_lights.clear();
    for (u32 i = 0; i < 8; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 8.0f;
        const Vec3 at = Vec3{cos(a), 0, sin(a)} * (kArena + 0.95f);
        const f32 high = i % 2 ? 4.6f : 2.3f;
        thing(at + Vec3{0, high * 0.5f, 0}, Shape::makeBox({0.36f, high * 0.5f, 0.36f}), cylinder(0.4f, high), stone, 0.0f);
        decor(at + Vec3{0, 0.12f, 0}, cylinder(0.56f, 0.24f), dark);
        decor(at + Vec3{0, high + 0.06f, 0}, cylinder(0.52f, 0.16f), dark);
        if (i % 2) {
            // A banner that hangs inwards
            const Vec3 in = -unit(at), across{-in.z, 0, in.x}, top = at + in * 0.62f + Vec3{0, 4.2f, 0};
            decor(top, cylinder(0.035f, 1.5f), wood, Quat::fromTo({0, 1, 0}, across));
            decor(at + in * 0.45f + Vec3{0, 4.2f, 0}, cube({0.05f, 0.05f, 0.4f}), iron, Quat::lookRotation(in));
            physics::Deformable& banner = m_banners[i / 2];
            constexpr u32 kColumns = 15, kRows = 28;
            physics::makeClothGrid(banner, kColumns, kRows, 0.085f, 0.2f, physics::Pose{top - across * (0.085f * 7.0f) - Vec3{0, 0.04f, 0}, Quat::fromMat3(Mat3::fromColumns(across, {0, 1, 0}, cross(across, Vec3{0, 1, 0})))});
            banner.settings.thickness = 0.03f;
            for (u32 k = 0; k < kColumns; k += 2) banner.pin(k);
            render::MaterialDesc cloth;
            cloth.baseColor = colorFromHex(i % 4 == 1 ? 0x2456A6 : 0xA32A22);
            cloth.roughness = 0.9f;
            cloth.doubleSided = true;
            SoftBody soft;
            soft.body = &banner;
            soft.materials.push(engine().scene().addMaterial(cloth));
            world().create(move(soft));
        } else {
            decor(at + Vec3{0, high + 0.26f, 0}, cylinder(0.34f, 0.26f), iron);
            m_fires.push(at + Vec3{0, high + 0.42f, 0});
        }
    }
    // Racks and barrels, out of the way
    for (u32 i = 0; i < 5; ++i) thing({5.9f + 0.65f * static_cast<f32>(i % 2), 0.45f, -4.6f + 0.72f * static_cast<f32>(i / 2) + 0.2f * static_cast<f32>(i % 2)}, Shape::makeCapsule(0.17f, 0.28f), cylinder(0.3f, 0.9f), wood, 40.0f);
}

void DuelDemo::describeEffects() {
    using namespace render;
    using Colors = LifeCurve<LinearColor>::Key;
    using Sizes = LifeCurve<f32>::Key;
    m_sparks = m_blow = m_dust = m_flame = {};
    EffectEmitter& sparks = m_sparks.emitters.emplace();
    sparks.bursts.push({0.0f, 34}), sparks.shape = EffectShape::Sphere, sparks.extent = {0.02f, 0, 0}, sparks.speed = {2.0f, 7.0f}, sparks.lifetime = {0.15f, 0.5f}, sparks.size = {0.014f, 0.004f}, sparks.drag = 1.5f;
    sparks.draw = EffectDraw::Streaks, sparks.stretch = 0.035f, sparks.color = {LinearColor{1, 0.75f, 0.35f, 1}, LinearColor{1, 0.25f, 0.05f, 0}}, sparks.intensity = 300000.0f;
    EffectEmitter& glint = m_sparks.emitters.emplace();
    glint.bursts.push({0.0f, 1}), glint.capacity = 2, glint.speed = 0.0f, glint.gravity = {}, glint.lifetime = 0.09f, glint.size = {0.14f, 0.36f}, glint.color = {LinearColor{1, 0.85f, 0.6f, 0.9f}, LinearColor{1, 0.6f, 0.3f, 0}}, glint.intensity = 90000.0f;
    EffectEmitter& blow = m_blow.emitters.emplace();
    blow.bursts.push({0.0f, 18}), blow.shape = EffectShape::Sphere, blow.extent = {0.03f, 0, 0}, blow.speed = {0.8f, 3.2f}, blow.lifetime = {0.18f, 0.45f}, blow.size = {0.03f, 0.008f}, blow.drag = 2.0f;
    blow.draw = EffectDraw::Streaks, blow.stretch = 0.03f, blow.color = {LinearColor{1, 0.9f, 0.7f, 1}, LinearColor{0.9f, 0.4f, 0.15f, 0}}, blow.intensity = 60000.0f;
    EffectEmitter& dust = m_dust.emitters.emplace();
    dust.bursts.push({0.0f, 9}), dust.shape = EffectShape::Sphere, dust.extent = {0.14f, 0, 0}, dust.speed = {0.2f, 0.9f}, dust.lifetime = {0.5f, 1.0f}, dust.size = {0.12f, 0.42f}, dust.drag = 2.5f, dust.gravity = {0, 0.15f, 0}, dust.spin = {-1.0f, 1.0f};
    const Colors dusty[] = {{0, {0.5f, 0.45f, 0.38f, 0}}, {0.15f, {0.5f, 0.45f, 0.38f, 0.22f}}, {1, {0.5f, 0.45f, 0.38f, 0}}};
    dust.color.set(dusty), dust.additive = false, dust.lit = true;
    m_flame.loops = true;
    EffectEmitter& flame = m_flame.emitters.emplace();
    flame.rate = 34.0f, flame.duration = 4.0f, flame.capacity = 96, flame.extent = {0.2f, 0, 0}, flame.spread = 0.2f, flame.lifetime = {0.4f, 0.8f}, flame.speed = {0.8f, 1.7f}, flame.spin = {-1.5f, 1.5f}, flame.gravity = {0, 1.2f, 0}, flame.turbulence = 2.0f;
    const Sizes flames[] = {{0, 0.2f}, {0.3f, 0.45f}, {1, 0.1f}};
    flame.size.set(flames);
    const Colors burning[] = {{0, {1, 0.65f, 0.25f, 0}}, {0.15f, {1, 0.5f, 0.12f, 0.8f}}, {0.6f, {1, 0.18f, 0.02f, 0.5f}}, {1, {0.4f, 0.03f, 0, 0}}};
    flame.color.set(burning), flame.intensity = 9000.0f;
    for (const Vec3 fire : m_fires) {
        LightSource light;
        light.light.color = {1, 0.5f, 0.2f, 1}, light.light.intensity = 5000.0f, light.light.range = 7.0f;
        m_lights.push(world().create(LocalTransform{Transform::fromTranslation(fire)}, EffectPlayer{&m_flame}, light));
    }
}

void DuelDemo::clear() {
    m_fallen.reset(); // before the world that the bones are in
    for (Fighter& fighter : m_fighters) fighter.destroy();
    m_notes.clear();
}

void DuelDemo::newRound() {
    if (m_fallen) {
        world().destroy(m_fallen->body);
        world().destroyRecursive(m_fallen->sword);
        world().destroyRecursive(m_fallen->shield);
        m_fallen.reset();
    }
    for (u32 i = 0; i < 2; ++i) {
        const f32 side = i ? -1.0f : 1.0f;
        m_fighters[i].destroy();
        m_fighters[i].create(engine(), m_kits[i], m_gear, m_colors[i], {0, 0.02f, side * 2.2f}, i ? kPi : 0.0f);
        m_brains[i] = {};
        m_brains[i].rest = 0.4f + 0.7f * static_cast<f32>((m_round + i) % 2);
        m_brains[i].random = Pcg32(m_round * 101 + i * 13 + 7);
        m_stepsHeard[i] = m_fighters[i].person.gait.steps();
        m_swings[i] = 0;
    }
    ++m_round;
    m_notes.clear();
    m_state = State::Ready;
    m_wait = 1.1f;
    m_follow.angles.yaw = 0.0f;
    m_follow.angles.pitch = -0.2f;
    m_follow.jump(m_fighters[0].person.feet());
}

// --- What they want -----------------------------------------------------------------------------------------------------------------

Command DuelDemo::player(f32) {
    Command command;
    const Vec2 stick = m_move->vector();
    Vec3 ahead = m_follow.ahead(), right = m_follow.right();
    if (m_keeps && stands(1)) {
        // The camera looks a little past the rival: ahead is toward them all the same, while they are in the middle
        const Vec3 to = m_fighters[1].person.feet() - m_fighters[0].person.feet();
        const f32 off = wrapAngle(atan2(-to.x, -to.z) - m_follow.angles.yaw);
        const Quat turned = about({0, 1, 0}, off * clamp((1.0f - abs(off)) * 2.0f, 0.0f, 1.0f));
        ahead = turned.rotate(ahead), right = turned.rotate(right);
    }
    command.move = ahead * stick.y + right * stick.x;
    if (const f32 size = length(command.move); size > 1.0f) command.move *= 1.0f / size;
    command.run = m_run->down();
    command.block = m_block->down();
    command.attack = m_attack->pressed();
    command.thrust = m_thrust->pressed();
    command.dodge = m_dodge->pressed();
    command.aim = clamp((m_follow.angles.pitch + 0.2f) * 2.4f, -1.0f, 1.0f); // up: the head, down: the legs
    return command;
}

Command DuelDemo::think(u32 who, f32 dt) {
    Command command;
    Brain& brain = m_brains[who];
    const Fighter &me = m_fighters[who], &other = m_fighters[1 - who];
    if (other.act() == Fighter::Act::Fallen) return command;
    const f32 skill = who == 0 ? 0.6f : 0.35f + 0.27f * static_cast<f32>(m_skill);
    const Vec3 to = level(other.person.feet() - me.person.feet());
    const f32 distance = length(to);
    const Vec3 ahead = unit(to), right{-ahead.z, 0, ahead.x};
    const auto chance = [&](f32 part) { return brain.random.nextFloat() < part; };

    // An attack is coming: does it notice in time, and what then?
    if (other.act() == Fighter::Act::Attack && other.attacks() != brain.seen && distance < 2.4f) {
        brain.seen = other.attacks();
        brain.react = 0.24f - 0.13f * skill + 0.1f * brain.random.nextFloat();
        brain.plan = me.act() == Fighter::Act::Stagger ? Brain::Plan::None : chance(skill * 0.72f) ? Brain::Plan::Block : chance(skill * 0.55f) ? Brain::Plan::Dodge : Brain::Plan::None;
        brain.dodge = chance(0.45f) ? -ahead : right * (chance(0.5f) ? 1.0f : -1.0f) - ahead * 0.3f;
    }
    brain.hold -= dt;
    if (brain.plan != Brain::Plan::None && (brain.react -= dt) <= 0.0f) {
        if (brain.plan == Brain::Plan::Block) brain.hold = 0.42f, brain.rest = min(brain.rest, 0.5f); // and then back at them
        else command.dodge = true, command.move = brain.dodge;
        brain.plan = Brain::Plan::None;
    }
    command.block = brain.hold > 0.0f;

    // Around each other, now to this side and then to that
    if ((brain.turn -= dt) <= 0.0f) {
        brain.turn = 0.8f + 1.8f * brain.random.nextFloat();
        brain.circle = chance(0.3f) ? 0.0f : chance(0.5f) ? 1.0f : -1.0f;
    }
    brain.rest -= dt;
    const bool tired = me.stamina < 34.0f, attacks = brain.rest <= 0.0f && !tired;
    const f32 wanted = other.open() || attacks ? 1.3f : tired ? 2.7f : 2.0f;
    if (!command.dodge) {
        const f32 closer = clamp((distance - wanted) * 2.5f, -1.0f, 1.0f);
        command.move = ahead * closer + right * (brain.circle * (attacks ? 0.15f : 0.65f));
        if (length(me.person.feet()) > kArena - 1.4f) command.move += unit(-level(me.person.feet())) * 0.8f;
        if (const f32 size = length(command.move); size > 1.0f) command.move *= 1.0f / size;
        command.run = distance > 4.0f && !tired;
    }
    // Attacks, alone or several in a row
    if (me.attacks() != brain.done) brain.done = me.attacks(), brain.combo -= brain.combo > 0 ? 1u : 0u;
    command.aim = brain.aim;
    if (command.block || command.dodge) return command;
    const bool coming = other.act() == Fighter::Act::Attack && other.untilStrike() > -0.1f && distance < 2.2f; // not now
    if (me.act() == Fighter::Act::Attack || me.act() == Fighter::Act::Rebound) {
        if (brain.combo > 0 && me.untilStrike() < 0.0f && distance < 2.1f && !tired) command.attack = true;
        if (me.act() == Fighter::Act::Rebound && brain.combo > 0 && !coming && !tired) command.attack = true;
    } else if (!coming && (attacks || (other.open() && me.stamina > 20.0f)) && distance < 1.72f && me.act() == Fighter::Act::Ready) {
        brain.aim = brain.random.nextFloat() * 1.9f - 1.0f;
        command.aim = brain.aim;
        if (chance(0.28f)) command.thrust = true, brain.combo = 0;
        else command.attack = true, brain.combo = 1 + static_cast<u32>(brain.random.nextFloat() * 2.9f);
        brain.rest = (1.5f - 0.8f * skill) * (0.5f + brain.random.nextFloat());
    }
    return command;
}

void DuelDemo::frame(f32 dt) {
    // Time goes slower for a moment after a great blow
    m_slow = max(m_slow - dt, 0.0f);
    m_kick = max(m_kick - dt, 0.0f);
    const f32 pace = (m_slowMotion ? 0.25f : 1.0f) * (m_slow > 0.0f ? 0.3f : 1.0f);
    engine().setTimeScale(static_cast<f64>(pace));
    const f32 scaled = dt * pace;
    if (m_boxes->pressed()) m_hitBoxes = !m_hitBoxes;
    if (m_again->pressed()) m_wins[0] = m_wins[1] = m_round = 0, newRound();
    const Vec2 turn = lookInput(dt);
    m_follow.rotate(turn);
    if (m_keep->pressed()) m_keeps = !m_keeps;
    m_untouched = length(turn) > 1e-4f ? 0.0f : m_untouched + dt;
    if (m_keeps && m_untouched > 0.6f && stands(0) && stands(1)) {
        // Slowly back to the rival, when nobody looks elsewhere on purpose. A little to the left of them, so that the
        // own fighter does not stand in front of them.
        const Vec3 to = m_fighters[1].person.shownFeet() - m_fighters[0].person.shownFeet();
        const f32 off = wrapAngle(atan2(-to.x, -to.z) + 0.24f - m_follow.angles.yaw), much = max(abs(off) - 0.1f, 0.0f);
        m_follow.angles.yaw += (off > 0.0f ? 1.0f : -1.0f) * min(much * 3.0f, 2.2f) * dt;
    }

    m_wait -= scaled;
    if (m_state == State::Ready && m_wait <= 0.0f) m_state = State::Fight;
    if ((m_state == State::Down || m_state == State::Won) && m_wait <= 0.0f) {
        if (m_state == State::Won) m_wins[0] = m_wins[1] = m_round = 0;
        newRound();
    }

    for (u32 i = 0; i < 2; ++i) {
        Fighter& fighter = m_fighters[i];
        const bool other = stands(1 - i);
        if (!stands(i)) continue;
        const bool self = i == 0 && !unattended() && !m_watch;
        Command command;
        if (self) command = player(scaled);
        else if (m_state == State::Fight) command = think(i, scaled);
        if (m_state == State::Ready) command.attack = command.thrust = command.dodge = false, command.move = {};
        fighter.update(scaled, command, stands(1 - i) ? m_fighters[1 - i].person.feet() : fighter.person.feet() + fighter.facing() * 3.0f, other);
        fighter.meet(other ? &m_fighters[1 - i] : nullptr);
        // A blade through the air, and boots
        if (fighter.attacks() != m_swings[i] && fighter.striking()) {
            m_swings[i] = fighter.attacks();
            playAt(fighter.chest(), m_whoosh[fighter.attack() == Attack::Overhead ? 1 : 0], 0.55f, 0.9f + 0.08f * static_cast<f32>(fighter.attacks() % 4));
        }
        if (const u32 steps = fighter.person.gait.steps(); steps != m_stepsHeard[i]) {
            m_stepsHeard[i] = steps;
            const f32 speed = length(fighter.person.velocity());
            if (speed > 0.3f) playAt(fighter.person.feet(), m_steps[steps % 2], min(0.12f + speed * 0.07f, 0.5f), 0.9f + 0.06f * static_cast<f32>(steps % 5));
            if (fighter.act() == Fighter::Act::Dodge) engine().effects().play(m_dust, fighter.person.feet());
        }
    }
    for (u32 i = 0; i < m_lights.size(); ++i) world().getMut<LightSource>(m_lights[i])->light.intensity = 5000.0f * (1.0f + 0.2f * sin(seconds() * 9.0f + static_cast<f32>(i) * 2.0f) * sin(seconds() * 5.7f));
    for (u32 i = 0; i < 4; ++i) m_banners[i].settings.wind = Vec3{2.2f * sin(seconds() * 0.7f + static_cast<f32>(i)), 0, 1.8f * sin(seconds() * 0.9f)};
    m_notes.removeIf([&](Note& n) { return (n.age += scaled) > 1.1f; });
}

void DuelDemo::step(f32 dt) {
    for (u32 i = 0; i < 2; ++i) {
        if (stands(i)) m_fighters[i].step(dt);
    }
    if (m_fallen) {
        m_fallen->ragdoll.bonePoses(m_fallen->before.span());
        m_fallen->ragdoll.goLimp();
    }
}

// --- What happens -------------------------------------------------------------------------------------------------------------------

void DuelDemo::note(Vec3 at, StringView text, ui::Color color, f32 size) {
    Note n;
    n.at = at, n.text = String(text), n.color = color, n.size = size;
    m_notes.push(move(n));
}

void DuelDemo::playAt(Vec3 at, const audio::Sound& sound, f32 volume, f32 pitch) {
    engine().audio().play(sound, {.volume = volume, .pitch = pitch, .spatial = true, .position = at, .minDistance = 3.0f});
}

void DuelDemo::resolve(Fighter& by, Fighter& to, const Contact& contact) {
    const Vec3 way = unit(level(to.person.feet() - by.person.feet()));
    const f32 speed = length(contact.velocity), pitch = 0.92f + 0.05f * static_cast<f32>(frames() % 5);
    const u32 rival = &by == &m_fighters[1] ? 1 : 0;
    if (contact.kind == Contact::Kind::Shield) {
        const bool parried = to.parries(), open = to.open();
        engine().effects().play(m_sparks, contact.at);
        playAt(contact.at, parried ? m_parry : m_clang[frames() % 3], parried ? 0.9f : 0.65f, pitch);
        playAt(contact.at, m_knock, 0.6f, 0.8f);
        to.defends(by.power(), parried);
        by.blocked(parried);
        m_kick = 0.1f;
        if (parried) m_slow = 0.16f, ++m_parries, note(contact.at + Vec3{0, 0.3f, 0}, "Parry!", ui::Color::hex(0xFFD23F), 44.0f);
        else ++m_blocks, note(contact.at + Vec3{0, 0.25f, 0}, to.open() && !open ? "Guard broken" : "Block", ui::Color::hex(0xC9D3DE), 30.0f);
    } else if (contact.kind == Contact::Kind::Blade) {
        engine().effects().play(m_sparks, contact.at);
        playAt(contact.at, m_clang[frames() % 3], 0.8f, 1.15f * pitch);
        by.blocked(false);
        to.blocked(false);
        by.push(-way * 0.9f);
        to.push(way * 0.9f);
        ++m_clashes;
        m_kick = 0.1f;
    } else {
        // The faster the blade is where it hits, the worse
        const f32 strength = clamp(speed / 9.0f, 0.55f, 1.15f), open = to.open() ? 1.5f : 1.0f;
        const bool person = rival && !unattended() && !m_watch; // easier rivals are kinder to who learns to play
        const f32 kind = person ? 0.55f + 0.2f * static_cast<f32>(m_skill) : 1.0f;
        const f32 damage = by.power() * partDamage(contact.part) * strength * open * kind;
        const Vec3 push = unit(level(contact.velocity) * 0.12f + way, way);
        to.hurt(contact.part, damage, contact.at, push);
        by.strikes();
        engine().effects().play(m_blow, contact.at);
        playAt(contact.at, m_thud, 0.9f, pitch);
        playAt(contact.at, m_clang[0], 0.22f, 0.7f * pitch);
        note(contact.at + Vec3{0, 0.2f, 0}, String::format("%s  %.0f", partName(contact.part), static_cast<f64>(damage)), rival ? ui::Color::hex(0xFF7A66) : ui::Color::hex(0xFFFFFF), 28.0f + damage * 0.4f);
        m_kick = 0.16f;
        ++m_hits;
        ++m_partHits[static_cast<u32>(contact.part)];
        if (to.health <= 0.0f && m_state == State::Fight) {
            m_slow = 0.55f;
            const u32 loser = rival ? 0 : 1;
            fall(loser, push * (2.2f + damage * 0.03f));
            ++m_wins[1 - loser];
            m_state = m_wins[1 - loser] >= 3 ? State::Won : State::Down;
            m_wait = m_state == State::Won ? 5.0f : 3.4f;
            NT_LOG_INFO("Duel", "Round %u won by: %s, with %.0f health; hits %u (head %u, neck %u, trunk %u, arms %u, legs %u), blocks %u, parries %u, clashes %u", m_round, kFighters[1 - loser], static_cast<f64>(by.health), m_hits, m_partHits[0], m_partHits[1],
                        m_partHits[2] + m_partHits[3], m_partHits[4] + m_partHits[5] + m_partHits[6] + m_partHits[7], m_partHits[8] + m_partHits[9] + m_partHits[10] + m_partHits[11] + m_partHits[12] + m_partHits[13], m_blocks, m_parries, m_clashes);
        }
    }
}

// From here on the physics has the body. Sword and shield fall by themselves.
void DuelDemo::fall(u32 who, Vec3 push) {
    Fighter& fighter = m_fighters[who];
    m_fallen = makeUnique<Fallen>(*this);
    physics::CollisionFilter filter;
    filter.group = 900;
    m_fallen->ragdoll.create(m_bones.span(), m_rest.span(), {}, filter);
    Array<physics::Pose> poses;
    poses.resize(m_bones.size());
    fighter.bonePoses(m_binding, poses.span());
    m_fallen->ragdoll.setPoses(poses.span());
    for (u32 i = 0; i < poses.size(); ++i) {
        const f32 high = clamp((poses[i].position.y - 0.6f) * 1.4f, 0.2f, 1.2f);
        physics().setVelocity(m_fallen->ragdoll.body(i), fighter.person.velocity() * 0.6f + push * high);
    }
    m_fallen->before = move(poses);

    const Transform sword = world().get<LocalTransform>(fighter.sword)->value, shield = world().get<LocalTransform>(fighter.shield)->value;
    const auto drop = [&](const Transform& at, Shape shape, Entity like, f32 mass, Vec3 velocity) {
        const MeshRenderer& look = *world().get<MeshRenderer>(like);
        const Entity e = thing(at.translation, move(shape), look.mesh, look.materials[0], mass, at.rotation);
        world().getMut<MeshRenderer>(e)->materials = look.materials;
        RigidBody& body = *world().getMut<RigidBody>(e);
        body.velocity = velocity;
        return e;
    };
    static const physics::CompoundData blade = [] {
        physics::CompoundData data;
        data.add(Shape::makeBox({0.012f, 0.022f, 0.4f}), physics::Pose{{0, 0, -0.5f}, {}});
        data.add(Shape::makeBox({0.014f, 0.1f, 0.014f}), physics::Pose{{0, 0, -0.092f}, {}});
        data.add(Shape::makeBox({0.018f, 0.018f, 0.1f}), physics::Pose{{0, 0, 0.02f}, {}});
        data.finish();
        return data;
    }();
    m_fallen->sword = drop(sword, Shape::makeCompound(blade), fighter.sword, 1.4f, push * 0.8f + Vec3{0, 1.0f, 0});
    m_fallen->shield = drop(shield, Shape::makeBox({0.22f, 0.22f, 0.035f}), fighter.shield, 4.0f, push * 0.5f);

    SkinnedMeshRenderer renderer;
    renderer.mesh = &m_kits[who].mesh;
    renderer.materials = m_kits[who].materials;
    AnimationPlayer player;
    player.skeleton = &m_kits[who].skeleton;
    m_fallen->body = world().create(LocalTransform{}, move(renderer), move(player), PoseModifier{&DuelDemo::posed, m_fallen.get()});
    fighter.fallDown();
}

void DuelDemo::posed(ecs::World& world, Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user) {
    Fallen& fallen = *static_cast<Fallen*>(user);
    const f32 part = fallen.demo->engine().stepFraction();
    Array<physics::Pose> bones;
    bones.resize(fallen.ragdoll.boneCount());
    fallen.ragdoll.bonePoses(bones.span());
    for (u32 i = 0; i < bones.size(); ++i) bones[i] = {nt::lerp(fallen.before[i].position, bones[i].position, part), slerp(fallen.before[i].rotation, bones[i].rotation, part)};
    const Transform at = Transform::fromTranslation(bones[0].position - Vec3{0, 0.96f, 0});
    world.getMut<LocalTransform>(entity)->value = at;
    animation::Pose pose = skeleton.restPose();
    Array<Transform> model;
    model.resize(kJointCount);
    fallen.demo->m_binding.toPose(skeleton, bones.span(), at, pose, model.span());
    for (u32 i = 0; i < local.size(); ++i) local[i] = pose.joints[i];
}

void DuelDemo::follow(f32 dt) {
    // Both stand as they will be drawn: what has met what?
    for (u32 i = 0; i < 2; ++i) {
        if (stands(i)) m_fighters[i].place(stands(1 - i) ? &m_fighters[1 - i] : nullptr);
    }
    for (u32 i = 0; i < 2; ++i) {
        if (!stands(0) || !stands(1)) break;
        if (const Contact contact = m_fighters[i].take(); contact.kind != Contact::Kind::None) resolve(m_fighters[i], m_fighters[1 - i], contact);
    }
    if (m_hitBoxes) {
        for (u32 i = 0; i < 2; ++i) {
            if (stands(i)) drawHitBoxes(m_fighters[i]);
        }
    }

    const Vec3 mine = stands(0) ? m_fighters[0].person.shownFeet() : level(m_fallen->ragdoll.bonePose(0).position), theirs = stands(1) ? m_fighters[1].person.shownFeet() : level(m_fallen->ragdoll.bonePose(0).position);
    if ((unattended() && gWatch.get()) || m_watch) { // from the side, both in the picture
        const Vec3 middle = (mine + theirs) * 0.5f, between = level(theirs - mine);
        const f32 side = atan2(-between.x, -between.z) + 1.35f, apart = length(between);
        m_follow.angles.yaw += wrapAngle(side - m_follow.angles.yaw) * (1.0f - exp(-1.4f * dt));
        m_follow.angles.pitch = -0.17f;
        const Quat turned = about({0, 1, 0}, m_follow.angles.yaw) * about({1, 0, 0}, m_follow.angles.pitch);
        const Transform goal{middle + Vec3{0, 1.05f, 0} + turned.rotate({0, 0, 1.9f + apart * 0.75f}), turned, Vec3{1.0f}};
        look = {frames() < 3 ? goal.translation : nt::lerp(look.translation, goal.translation, 1.0f - exp(-6.0f * dt)), turned, Vec3{1.0f}};
        return;
    }
    m_follow.update(dt, mine, [&](Vec3 from, Vec3 to, f32 radius) {
        physics::ShapeHit hit;
        physics::QueryFilter filter;
        filter.dynamics = filter.kinematics = false;
        return physics().shapeCast(Shape::makeSphere(radius), physics::Pose{from, {}}, to - from, hit, filter) ? hit.fraction : 1.0f;
    });
    look = m_follow.pose().transform();
    look.translation += look.rotation.rotate(Vec3{sin(m_kick * 90.0f), cos(m_kick * 75.0f), 0}) * (m_kick * 0.09f); // blows are felt
}

void DuelDemo::drawHitBoxes(const Fighter& fighter) {
    render::DebugDraw& draw = engine().debugDraw();
    const auto capsule = [&](const Capsule& c, LinearColor color) {
        const Vec3 along = unit(c.b - c.a, {0, 1, 0}), u = unit(cross(along, abs(along.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), v = cross(along, u);
        const auto around = [&](Vec3 middle, f32 angle) { return middle + (u * cos(angle) + v * sin(angle)) * c.radius; };
        for (u32 k = 0; k < 16; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / 16.0f, b = a + kTwoPi / 16.0f;
            draw.line(around(c.a, a), around(c.a, b), color, 0.0f, false);
            draw.line(around(c.b, a), around(c.b, b), color, 0.0f, false);
            if (k % 4 == 0) draw.line(around(c.a, a), around(c.b, a), color, 0.0f, false);
            if (k >= 8) continue;
            // The round ends, in two planes
            const f32 p = kPi * static_cast<f32>(k) / 8.0f, q = p + kPi / 8.0f;
            const Vec3 sides[] = {u, v};
            for (const Vec3 side : sides) {
                draw.line(c.a + (side * cos(p) - along * sin(p)) * c.radius, c.a + (side * cos(q) - along * sin(q)) * c.radius, color, 0.0f, false);
                draw.line(c.b + (side * cos(p) + along * sin(p)) * c.radius, c.b + (side * cos(q) + along * sin(q)) * c.radius, color, 0.0f, false);
            }
        }
    };
    for (u32 i = 0; i < kBodyParts; ++i) {
        const HitBox& part = fighter.now.parts[i];
        const LinearColor color = fighter.struck[i] < 0.5f ? LinearColor{1, 0.1f, 0.05f, 1} : LinearColor{0.2f, 0.9f, 0.4f, 1};
        if (part.box) draw.box(Mat4::fromMat3(part.obb.axes, part.obb.center) * Mat4::scale(part.obb.halfExtents * 2.0f), color, 0.0f, false);
        else capsule(part.capsule, color);
    }
    capsule({fighter.now.blade.a, fighter.now.blade.b, kBladeRadius}, fighter.striking() ? LinearColor{1, 0.6f, 0.1f, 1} : LinearColor{0.9f, 0.9f, 0.9f, 1});
    const Shield& shield = fighter.now.shield;
    const Vec3 u = unit(cross(shield.normal, Vec3{0, 1, 0}), {1, 0, 0}), v = cross(shield.normal, u);
    for (u32 i = 0; i < 24; ++i) {
        const auto at = [&](u32 k) { return shield.at + (u * cos(kTwoPi * static_cast<f32>(k) / 24.0f) + v * sin(kTwoPi * static_cast<f32>(k) / 24.0f)) * Shield::kRadius; };
        const Vec3 half = shield.normal * (Shield::kThickness * 0.5f);
        draw.line(at(i) + half, at(i + 1) + half, {0.3f, 0.6f, 1, 1}, 0.0f, false);
        draw.line(at(i) - half, at(i + 1) - half, {0.3f, 0.6f, 1, 1}, 0.0f, false);
    }
}

// --- What is written ----------------------------------------------------------------------------------------------------------------

void DuelDemo::bars(ui::Context& ui, u32 who) {
    const Fighter& fighter = m_fighters[who];
    const Vec2 screen = screenSize();
    const f32 unit = screen.y / 1080.0f, width = 560.0f * unit, middle = screen.x * 0.5f, gap = 70.0f * unit, top = 46.0f * unit, high = 24.0f * unit;
    const f32 dir = who ? 1.0f : -1.0f;
    const auto bar = [&](f32 y, f32 height, f32 from, f32 to, ui::Color color) { // parts of the width, from the middle
        const f32 a = middle + dir * (gap + width * from), b = middle + dir * (gap + width * to);
        if (abs(b - a) > 0.5f) ui.background().fill({{min(a, b), y}, {max(a, b), y + height}}, color, 3.0f * unit);
    };
    const f32 health = fighter.health * 0.01f, stamina = fighter.stamina * 0.01f;
    ui.background().fill({{min(middle + dir * gap, middle + dir * (gap + width)) - 3.0f * unit, top - 3.0f * unit}, {max(middle + dir * gap, middle + dir * (gap + width)) + 3.0f * unit, top + high + 17.0f * unit}}, ui::Color::hex(0x0C0F14).faded(0.75f), 5.0f * unit);
    bar(top, high, 0.0f, fighter.shownHealth * 0.01f, ui::Color::hex(0xF2E3B8));
    bar(top, high, 0.0f, health, who ? ui::Color::hex(0xC23B2E) : ui::Color::hex(0x3E7CD6));
    bar(top + high + 5.0f * unit, 8.0f * unit, 0.0f, stamina, fighter.spent > 0.0f ? ui::Color::hex(0xE05A2B) : ui::Color::hex(0x7CC46A));
    const bool computer = who == 1 || unattended() || m_watch;
    write(ui, {middle + dir * (gap + width), top + high + 40.0f * unit}, 28.0f, who ? kSkills[m_skill] : computer ? StringView("Blue") : StringView("You"), kWhite, who ? ui::TextAlign::Right : ui::TextAlign::Left);
    for (u32 i = 0; i < 3; ++i) ui.background().circle({middle + dir * (gap + (12.0f + 30.0f * static_cast<f32>(i)) * unit), top + high + 38.0f * unit}, 9.0f * unit, i < m_wins[who] ? ui::Color::hex(0xFFD23F) : ui::Color::hex(0x2A2F38));
}

void DuelDemo::overlay(ui::Context& ui) {
    const Vec2 screen = screenSize();
    for (const Note& n : m_notes) writeAt(ui, n.at + Vec3{0, n.age * 0.55f, 0}, n.size, n.text, n.color.faded(saturate(2.2f - n.age * 2.0f)));
    bars(ui, 0);
    bars(ui, 1);
    const Vec2 middle = screen * Vec2{0.5f, 0.3f};
    if (m_state == State::Ready) write(ui, middle, 84.0f, m_wait > 0.45f ? String::format("Round %u", m_round) : String("Fight!"), ui::Color::hex(0xFFD23F));
    const bool lost = !stands(0);
    if (m_state == State::Down) write(ui, middle, 76.0f, lost ? "You are down" : "Round won", lost ? ui::Color::hex(0xFF7A66) : ui::Color::hex(0xFFD23F));
    if (m_state == State::Won) write(ui, middle, 92.0f, lost ? "Defeat" : "Victory", lost ? ui::Color::hex(0xFF7A66) : ui::Color::hex(0xFFD23F));
    if (seconds() < 14.0f && !unattended()) {
        write(ui, {screen.x * 0.5f, screen.y * 0.93f}, 28.0f, "Left mouse: attack, again for more    Right mouse: block, at the last moment to parry    Space: dodge    F: thrust    Shift: run");
    }
}

void DuelDemo::widgets(ui::Context& ui) {
    ui.combo("Rival", m_skill, kSkills);
    ui.checkbox("Hit boxes (H)", m_hitBoxes);
    ui.checkbox("Keep the rival in view (Q)", m_keeps);
    ui.checkbox("Slow motion", m_slowMotion);
    ui.checkbox("Two computers", m_watch);
    ui.paragraph("Look up or down to aim at the head or the legs. WASD: move. Mouse: look around. R: start again. Tab or left Alt: free the mouse.");
}

} // namespace sandbox
