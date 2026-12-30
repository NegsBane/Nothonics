#include <Game/DuelDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Medieval/Arms.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::packs::basics;
using namespace nt::packs::medieval;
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
    m_sparks = makeClash(), m_blow = makeHit(), m_dust = makeFootDust(), m_flame = makeBrazierFire();
    buildArena();

    const Knight knights[] = {Knight::Blue, Knight::Red};
    for (u32 i = 0; i < 2; ++i) wardrobe().dress(knightLook(knights[i]), 11 + i, m_kits[i]), m_colors[i] = paint(knightColor(knights[i]), 0.55f);
    m_gear = makeSwordAndShield(engine());

    for (u32 i = 0; i < 3; ++i) m_clang[i] = makeClang(0.85f + 0.16f * static_cast<f32>(i), 31 + i);
    m_parry = makeClang(1.6f, 77);
    m_knock = makeKnock(0.8f, 4);
    m_whoosh[0] = makeWhoosh(0.24f, 8);
    m_whoosh[1] = makeWhoosh(0.34f, 9);
    m_thud = makeThud(6);
    m_steps[0] = makeStep(1);
    m_steps[1] = makeStep(2);
    for (FighterSounds& noises : m_noises) noises.swing = &m_whoosh[0], noises.greatSwing = &m_whoosh[1], noises.steps[0] = &m_steps[0], noises.steps[1] = &m_steps[1];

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
    for (const Vec3 fire : m_fires) {
        LightSource light;
        light.light.color = {1, 0.5f, 0.2f, 1}, light.light.intensity = 5000.0f, light.light.range = 7.0f;
        world().create(LocalTransform{Transform::fromTranslation(fire)}, EffectPlayer{&m_flame}, light, LightFlicker{.intensity = 5000.0f, .phase = fire.x});
    }
    // Barrels, benches and stands with armor, out of the way: models of the Models pack
    for (u32 i = 0; i < 5; ++i) models().place("Breakables/Barrel", 3 + i, Transform{{5.7f + 0.85f * static_cast<f32>(i % 2), 0, -4.9f + 0.85f * static_cast<f32>(i / 2) + 0.3f * static_cast<f32>(i % 2)}, about({0, 1, 0}, 0.7f * static_cast<f32>(i)), Vec3{1.0f}});
    for (u32 i = 0; i < 2; ++i) {
        const f32 side = i ? 1.0f : -1.0f;
        models().place("Furniture/ArmorStand", 1 + i, Transform{{-6.4f, 0, side * 3.4f}, about({0, 1, 0}, -kHalfPi - side * 0.45f), Vec3{1.0f}});
        models().place("Furniture/Bench", 4 + i, Transform{{side * 2.6f, 0, 7.6f}, about({0, 1, 0}, kPi - side * 0.33f), Vec3{1.0f}});
    }
}

void DuelDemo::clear() {
    m_fallen.clear(); // before the world that the bones are in
    for (Fighter& fighter : m_fighters) fighter.destroy();
}

void DuelDemo::newRound() {
    m_fallen.clear();
    for (u32 i = 0; i < 2; ++i) {
        const f32 side = i ? -1.0f : 1.0f;
        m_fighters[i].destroy();
        m_fighters[i].create(engine(), m_kits[i], m_gear, m_colors[i], {0, 0.02f, side * 2.2f}, i ? kPi : 0.0f);
        world().add(m_fighters[i].person.entity, HealthBar{.offset = {0, 1.15f, 0}, .name = String(i ? kFighters[1] : kFighters[0])});
        m_minds[i] = FighterMind(m_round * 101 + i * 13 + 7);
        m_minds[i].rest = 0.4f + 0.7f * static_cast<f32>((m_round + i) % 2);
        m_minds[i].radius = kArena - 1.4f;
    }
    ++m_round;
    engine().overlay().clear();
    m_state = State::Ready;
    m_wait = 1.1f;
    m_follow.angles.yaw = 0.0f;
    m_follow.angles.pitch = -0.2f;
    m_follow.jump(m_fighters[0].person.feet());
}

// --- What they want -----------------------------------------------------------------------------------------------------------------

Command DuelDemo::player() {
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
        if (self) command = player();
        else if (m_state == State::Fight) {
            m_minds[i].skill = i == 0 ? 0.6f : 0.35f + 0.27f * static_cast<f32>(m_skill);
            command = m_minds[i].think(fighter, m_fighters[1 - i], scaled);
        }
        if (m_state == State::Ready) command.attack = command.thrust = command.dodge = false, command.move = {};
        fighter.update(scaled, command, stands(1 - i) ? m_fighters[1 - i].person.feet() : fighter.person.feet() + fighter.facing() * 3.0f, other);
        fighter.meet(other ? &m_fighters[1 - i] : nullptr);
        if (m_noises[i].play(engine(), fighter).step && fighter.act() == Fighter::Act::Dodge) engine().effects().play(m_dust, fighter.person.feet());
        world().getMut<HealthBar>(fighter.person.entity)->second = fighter.stamina * 0.01f;
    }
    engine().overlay().bars = m_overHeads;
    for (u32 i = 0; i < 4; ++i) m_banners[i].settings.wind = Vec3{2.2f * sin(seconds() * 0.7f + static_cast<f32>(i)), 0, 1.8f * sin(seconds() * 0.9f)};
}

void DuelDemo::step(f32 dt) {
    for (u32 i = 0; i < 2; ++i) {
        if (stands(i)) m_fighters[i].step(dt);
    }
    m_fallen.step();
}

// --- What happens -------------------------------------------------------------------------------------------------------------------

void DuelDemo::note(Vec3 at, StringView text, ui::Color color, f32 size) { engine().overlay().note(at, text, {.color = color, .size = size, .seconds = 1.1f}); }

void DuelDemo::resolve(Fighter& by, Fighter& to, const Contact& contact) {
    const f32 pitch = 0.92f + 0.05f * static_cast<f32>(frames() % 5);
    const u32 rival = &by == &m_fighters[1] ? 1 : 0;
    const bool person = rival && !unattended() && !m_watch; // easier rivals are kinder to who learns to play
    const Exchange blow = settle(by, to, contact, person ? 0.55f + 0.2f * static_cast<f32>(m_skill) : 1.0f);
    m_kick = 0.1f;
    switch (blow.what) {
    case Exchange::What::Parried:
        engine().playAt(contact.at, m_parry, 0.9f, pitch);
        m_slow = 0.16f, ++m_parries, note(contact.at + Vec3{0, 0.3f, 0}, "Parry!", ui::Color::hex(0xFFD23F), 44.0f);
        break;
    case Exchange::What::Blocked:
    case Exchange::What::GuardBroken:
        engine().playAt(contact.at, m_clang[frames() % 3], 0.65f, pitch);
        ++m_blocks, note(contact.at + Vec3{0, 0.25f, 0}, blow.what == Exchange::What::Blocked ? "Block" : "Guard broken", ui::Color::hex(0xC9D3DE), 30.0f);
        break;
    case Exchange::What::Clash:
        engine().playAt(contact.at, m_clang[frames() % 3], 0.8f, 1.15f * pitch);
        ++m_clashes;
        break;
    case Exchange::What::Hit:
        engine().effects().play(m_blow, contact.at);
        engine().playAt(contact.at, m_thud, 0.9f, pitch);
        engine().playAt(contact.at, m_clang[0], 0.22f, 0.7f * pitch);
        note(contact.at + Vec3{0, 0.2f, 0}, String::format("%s  %.0f", partName(blow.part), static_cast<f64>(blow.damage)), rival ? ui::Color::hex(0xFF7A66) : ui::Color::hex(0xFFFFFF), 28.0f + blow.damage * 0.4f);
        m_kick = 0.16f;
        ++m_hits, ++m_partHits[static_cast<u32>(blow.part)];
        break;
    }
    if (blow.what != Exchange::What::Hit) engine().effects().play(m_sparks, contact.at);
    if (contact.kind == Contact::Kind::Shield) engine().playAt(contact.at, m_knock, 0.6f, 0.8f);
    if (blow.what != Exchange::What::Hit || to.health > 0.0f || m_state != State::Fight) return;

    m_slow = 0.55f;
    const u32 loser = rival ? 0 : 1;
    m_fallen.fall(engine(), to, m_kits[loser], blow.push * (2.2f + blow.damage * 0.03f));
    ++m_wins[1 - loser];
    m_state = m_wins[1 - loser] >= 3 ? State::Won : State::Down;
    m_wait = m_state == State::Won ? 5.0f : 3.4f;
    NT_LOG_INFO("Duel", "Round %u won by: %s, with %.0f health; hits %u (head %u, neck %u, trunk %u, arms %u, legs %u), blocks %u, parries %u, clashes %u", m_round, kFighters[1 - loser], static_cast<f64>(by.health), m_hits, m_partHits[0], m_partHits[1],
                m_partHits[2] + m_partHits[3], m_partHits[4] + m_partHits[5] + m_partHits[6] + m_partHits[7], m_partHits[8] + m_partHits[9] + m_partHits[10] + m_partHits[11] + m_partHits[12] + m_partHits[13], m_blocks, m_parries, m_clashes);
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
            if (stands(i)) drawHitBoxes(engine().debugDraw(), m_fighters[i]);
        }
    }

    const Vec3 mine = stands(0) ? m_fighters[0].person.shownFeet() : level(m_fallen.body.place()), theirs = stands(1) ? m_fighters[1].person.shownFeet() : level(m_fallen.body.place());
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
    ui.checkbox("Bars over the heads", m_overHeads);
    ui.checkbox("Keep the rival in view (Q)", m_keeps);
    ui.checkbox("Slow motion", m_slowMotion);
    ui.checkbox("Two computers", m_watch);
    ui.paragraph("Look up or down to aim at the head or the legs. WASD: move. Mouse: look around. R: start again. Tab or left Alt: free the mouse.");
}

} // namespace sandbox
