#include <Game/CapesDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Medieval/Arms.h>
#include <Nothonics/Platform/FileSystem.h>

namespace sandbox {

using namespace nt;
using namespace nt::packs::medieval;
using namespace nt::runtime;
using input::Control;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {
CVar<i32> gStyle("sandbox.capeStyle", -1, "Unattended runs of the Capes demo: the cut, instead of one after the other");
CVar<i32> gDesign("sandbox.capeDesign", -1, "Unattended runs of the Capes demo: the design");
CVar<i32> gWho("sandbox.capeWho", 0, "Unattended runs of the Capes demo: who wears it");
CVar<f32> gYaw("sandbox.capeYaw", 0.6f, "Unattended runs of the Capes demo: where the camera is around the wearer, radians from behind");
CVar<f32> gSpeed("sandbox.capeSpeed", -1.0f, "Unattended runs of the Capes demo: how fast they go around, m/s");

CVar<f32> gDistance("sandbox.capeDistance", 3.1f, "Unattended runs of the Capes demo: how far the camera is, m");

constexpr Vec3 kStart{0, 0, 3};
constexpr const char* kWho[] = {"Traveler", "Knight", "Swordswoman"};

u32 toHex(const LinearColor& c) {
    const auto part = [](f32 v) { return static_cast<u32>(saturate(linearToSrgb(v)) * 255.0f + 0.5f); };
    return part(c.r) << 16 | part(c.g) << 8 | part(c.b);
}
} // namespace

bool CapesDemo::build() {
    free = false;
    setSun(0.42f, 2.3f, 90000.0f, 0xFFE9CC);
    buildTerrace();
    characters::FolkLook traveler, swordswoman;
    traveler.beard = characters::FolkLook::Beard::Full, traveler.main = 0x6F8FA8, traveler.trim = 0x3E4A58, traveler.legs = 0x4A4238;
    swordswoman.female = true, swordswoman.fists = false, swordswoman.width = 0.9f, swordswoman.skin = 0xE0B08C, swordswoman.hair = characters::FolkLook::Hair::Long, swordswoman.hairColor = 0x5A2C14;
    swordswoman.garment = characters::FolkLook::Garment::Vest, swordswoman.main = 0x2B3440, swordswoman.trim = 0x8A6A3A, swordswoman.legs = 0x23262E, swordswoman.boots = 0x3A2A20, swordswoman.handwear = characters::FolkLook::Handwear::Bracers;
    wardrobe().dress(traveler, 41, m_kits[0]);
    wardrobe().dress(knightLook(Knight::Crimson), 42, m_kits[1]);
    wardrobe().dress(swordswoman, 43, m_kits[2]);
    enter(0);

    input::InputContext& c = controls();
    m_move = &c.addAction("walk", input::ActionType::Vector2);
    m_move->bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
    m_move->bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY)).process(input::Processor::radialDeadZone(0.2f));
    m_run = button("run", Key::LeftShift, GamepadButton::LeftShoulder);
    m_jump = button("jump", Key::Space, GamepadButton::A);
    m_crouch = button("crouch", Key::C, GamepadButton::B);
    m_lastStyle = button("last cut", Key::Q, GamepadButton::DPadLeft);
    m_nextStyle = button("next cut", Key::E, GamepadButton::DPadRight);
    m_lastDesign = button("last design", Key::Z, GamepadButton::DPadDown);
    m_nextDesign = button("next design", Key::X, GamepadButton::DPadUp);
    m_again = button("again", Key::R);
    m_follow.distance = 3.1f;
    m_follow.pivot = {0, 1.15f, 0};
    m_follow.shoulder = {};
    m_follow.angles.yaw = 0.5f, m_follow.angles.pitch = -0.12f;
    m_follow.jump(kStart);
    captureMouse(true);
    return true;
}

void CapesDemo::buildTerrace() {
    const render::MaterialId stone = paint(0xB9AF9E, 0.9f), dark = paint(0x8B8274, 0.9f), wood = paint(0x7A5533, 0.8f);
    ground(80.0f, 0xA9A08F, 0x9C9382);
    // A terrace with stairs, to jump down from
    for (u32 i = 0; i < 8; ++i) {
        const f32 top = 0.17f * static_cast<f32>(i + 1);
        block({0, top * 0.5f, -4.0f - 0.34f * static_cast<f32>(i)}, {5.0f, top, 0.34f}, i % 2 ? dark : stone);
    }
    block({0, 0.68f, -10.4f}, {14.0f, 1.36f, 7.6f}, stone);
    for (u32 k = 0; k < 2; ++k) {
        const f32 side = k ? 1.0f : -1.0f;
        for (u32 i = 0; i < 4; ++i) {
            const Vec3 foot{side * 6.3f, 1.36f, -7.4f - 2.0f * static_cast<f32>(i)};
            block(foot + Vec3{0, 0.1f, 0}, {0.7f, 0.2f, 0.7f}, dark);
            block(foot + Vec3{0, 1.6f, 0}, {0.44f, 2.8f, 0.44f}, stone);
            block(foot + Vec3{0, 3.1f, 0}, {0.7f, 0.2f, 0.7f}, dark);
        }
        block({side * 6.3f, 4.75f, -10.4f}, {0.8f, 0.3f, 7.4f}, stone);
    }
    // A block to climb, and beams to go around
    for (u32 i = 0; i < 4; ++i) block({7.0f + 1.5f * static_cast<f32>(i), 0.25f + 0.25f * static_cast<f32>(i), 1.0f}, {1.5f, 0.5f + 0.5f * static_cast<f32>(i), 2.4f}, i % 2 ? dark : stone);
    for (u32 i = 0; i < 5; ++i) block({-6.0f - 1.6f * static_cast<f32>(i), 1.1f, i % 2 ? 2.0f : 0.8f}, {0.22f, 2.2f, 0.22f}, wood);
}

void CapesDemo::clear() {
    m_cape.takeOff();
    m_person.destroy();
}

void CapesDemo::enter(u32 who) {
    const bool was = m_person.exists();
    const Vec3 at = was ? m_person.feet() : kStart;
    const f32 yaw = m_person.yaw;
    clear();
    m_who = who;
    m_person.create(engine(), m_kits[who], at, yaw);
    if (m_chosen < capeDesigns().size() && !was) m_design = capeDesigns()[m_chosen];
    wear();
}

void CapesDemo::wear() {
    m_cape.putOn(engine(), m_person, capeStyles()[m_style], m_design, &m_picture);
    m_repaint = 0.0f;
}

void CapesDemo::repaint() { m_cape.paint(m_design, &m_picture); }

void CapesDemo::choose(u32 style, u32 design) {
    const bool cut = style != m_style;
    m_style = style;
    if (design != m_chosen) {
        m_chosen = design;
        if (design < capeDesigns().size()) m_design = capeDesigns()[design];
        else m_design.motif = Motif::Picture;
        if (!cut) repaint();
    }
    if (cut) wear();
}

void CapesDemo::onEvent(DemoContext& context, const platform::Event& event) {
    if (event.type == platform::EventType::FilesDropped && event.drop.count > 0) {
        Array<u8> bytes;
        String error;
        asset::Image image;
        if (platform::readFile(event.drop.files[0].cStr(), bytes) != platform::FileError::None) m_message = "That file cannot be read.";
        else if (!asset::decodeImage(bytes.span(), image, &error)) m_message = "That is no picture that can be worn: PNG, JPEG, TGA or BMP.";
        else {
            asset::convertImage(image, 4);
            m_picture = move(image);
            m_message = {};
            m_chosen = capeDesigns().size();
            m_design.motif = Motif::Picture;
            repaint();
        }
        return;
    }
    WorldDemo::onEvent(context, event);
}

void CapesDemo::frame(f32 dt) {
    const u32 styles = capeStyles().size(), designs = capeDesigns().size() + (m_picture.pixels.empty() ? 0 : 1);
    u32 style = m_style, design = m_chosen;
    if (m_nextStyle->pressed()) style = (style + 1) % styles;
    if (m_lastStyle->pressed()) style = (style + styles - 1) % styles;
    if (m_nextDesign->pressed()) design = (design + 1) % designs;
    if (m_lastDesign->pressed()) design = (design + designs - 1) % designs;
    if (unattended()) {
        const u32 turn = static_cast<u32>(seconds() / 3.0f);
        style = gStyle.get() >= 0 ? static_cast<u32>(gStyle.get()) % styles : turn % styles;
        design = gDesign.get() >= 0 ? static_cast<u32>(gDesign.get()) % designs : turn % designs;
        if (static_cast<u32>(gWho.get()) != m_who) enter(static_cast<u32>(gWho.get()) % 3);
    }
    if (style != m_style || design != m_chosen) choose(style, design);
    // Colors that are being chosen: painted when they rest
    if (m_repaint > 0.0f && (m_repaint -= dt) <= 0.0f) repaint();

    m_wantsJump = m_wantsJump || m_jump->pressed();
    if (m_again->pressed() || m_person.feet().y < -10.0f) m_person.teleport(kStart, 0.0f), m_follow.jump(kStart);
    m_person.crouch(m_crouch->down());
    m_follow.rotate(lookInput(dt));
    m_cape.cape.wind = Vec3{0.45f, 0, 0.89f} * m_wind;
    engine().drawPhysics = m_bodies;
}

void CapesDemo::step(f32 dt) {
    const Vec2 stick = m_move->vector();
    Vec3 wanted = (m_follow.ahead() * stick.y + m_follow.right() * stick.x) * (m_person.crouches() ? 1.3f : m_run->down() ? 5.8f : 2.2f);
    if (unattended()) {
        // In a circle: standing, walking, running, and a leap
        m_walked += dt;
        const f32 t = modulo(m_walked, 12.0f), speed = gSpeed.get() >= 0.0f ? gSpeed.get() : t < 3.0f ? 0.0f : t < 6.0f ? 2.0f : 5.6f;
        const Vec3 from = m_person.feet() - Vec3{0, 0, 3.0f} + Vec3{6.0f, 0, 0};
        const Vec3 around = normalize(Vec3{from.x, 0, from.z} + Vec3{1e-3f, 0, 0});
        wanted = (cross(Vec3{0, 1, 0}, around) - around * (length(Vec3{from.x, 0, from.z}) - 6.0f) * 0.4f) * speed;
        if (gSpeed.get() < 0.0f && t > 9.0f && t < 9.0f + 2.0f * dt) m_wantsJump = true;
    }
    if (length(wanted) > 0.1f) m_person.turn(atan2(-wanted.x, -wanted.z), 10.0f, dt);
    if (m_wantsJump) m_person.jump();
    m_wantsJump = false;
    m_person.walk(wanted, dt);
}

void CapesDemo::follow(f32 dt) {
    const Vec3 feet = m_person.shownFeet();
    if (unattended()) m_follow.angles.yaw = m_person.yaw + gYaw.get(), m_follow.angles.pitch = -0.15f, m_follow.distance = gDistance.get(), m_follow.pivot.y = gDistance.get() < 2.0f ? 1.4f : 1.0f;
    m_follow.update(dt, feet, [&](Vec3 from, Vec3 to, f32 radius) { return engine().cameraBlocked(from, to, radius, m_person.entity); });
    look = m_follow.pose().transform();
}

void CapesDemo::widgets(ui::Context& ui) {
    const Span<const CapeStyle> styles = capeStyles();
    const Span<const CapeDesign> designs = capeDesigns();
    Array<StringView> names;
    for (const CapeStyle& s : styles) names.push(s.name);
    u32 style = m_style, design = m_chosen, who = m_who;
    ui.combo("Cut (Q, E)", style, names.span());
    names.clear();
    for (const CapeDesign& d : designs) names.push(d.name);
    if (!m_picture.pixels.empty()) names.push("Your picture");
    ui.combo("Design (Z, X)", design, names.span());
    if (style != m_style || design != m_chosen) choose(style, design);

    const auto color = [&](const char* label, u32& of) {
        LinearColor c = colorFromHex(of);
        if (ui.colorEdit(label, c)) of = toHex(c), m_repaint = 0.12f;
    };
    color("Cloth", m_design.cloth);
    if (m_design.motif != Motif::Plain && m_design.motif != Motif::Picture) color("Painted", m_design.second);
    if (m_design.trim) color("Edge", m_design.trim);
    color("Lining", m_design.lining);
    ui.slider("Wind", m_wind, 0.0f, 14.0f, "%.1f m/s");

    names.clear();
    for (const char* const name : kWho) names.push(name);
    if (ui.combo("Worn by", who, names.span()) && who != m_who) enter(who);
    ui.checkbox("Colliders", m_bodies);
    if (!m_message.empty()) ui.paragraph(m_message.view());
    ui.paragraph("Drop a picture onto the window to wear it. WASD: walk. Shift: run. Space: jump. C: crouch. R: start again. Tab or left Alt: free the mouse.");
}

} // namespace sandbox
