#include <Game/CreatorDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>

namespace sandbox {

using namespace nt;
using namespace nt::characters;

namespace {
CVar<String> gFile("sandbox.creatorFile", "", "Creator demo: a file with the person to begin with; empty: a usual one of creatorSpecies");
CVar<String> gSpecies("sandbox.creatorSpecies", "human", "Creator demo: the species at the start");
CVar<String> gSex("sandbox.creatorSex", "female", "Creator demo: the sex at the start");
CVar<i32> gSeed("sandbox.creatorSeed", 0, "Creator demo: not 0: somebody by chance, always the same for the same number");
CVar<f32> gStrength("sandbox.creatorStrength", 0.5f, "Creator demo: how wild chance is, 0 to 1");
CVar<String> gPreset("sandbox.creatorPreset", "", "Creator demo: a preset to begin with, such as look.ember");
CVar<String> gShow("sandbox.creatorShow", "", "Creator demo: what the panel shows at first, such as hair, species/horns or face.noseTip");
CVar<String> gStart("sandbox.creatorWears", "", "Creator demo: what the person wears: tunic, dress, robe, leather, mail or plate; empty: underclothes");
CVar<f32> gYaw("sandbox.creatorYaw", 0.0f, "Creator demo: how far the camera goes around from where it wants to be, degrees");
CVar<f32> gShuffle("sandbox.creatorShuffle", 0.0f, "Creator demo: somebody else every so many seconds, of all species; to see many, and to try the dressing");
CVar<bool> gPanel("sandbox.creatorPanel", true, "Creator demo: 0: the person alone");
CVar<String> gStyle("sandbox.creatorStyle", "", "Creator demo: the art style, Realistic, Anime or PixelArt; empty: as render.style says");

// Where the camera looks, in shares of a person's height; `up` from the feet, `tall` what the picture shows
struct View {
    const char* focus;
    f32 up, tall, yaw, pitch;
    bool head; // around the head, wherever that is
};
constexpr View kViews[] = {{"body", 0.5f, 1.25f, 0.35f, 0.06f, false}, {"upper", 0.72f, 0.62f, 0.3f, 0.04f, false}, {"lower", 0.27f, 0.66f, 0.45f, 0.06f, false},
    {"arms", 0.56f, 0.72f, 0.6f, 0.06f, false}, {"back", 0.55f, 1.2f, 2.75f, 0.1f, false}, {"head", 0.035f, 0.34f, 0.5f, 0.1f, true}, {"side", 0.015f, 0.26f, 1.25f, 0.03f, true},
    {"face", 0.012f, 0.22f, 0.25f, 0.02f, true}, {"eyes", 0.022f, 0.12f, 0.12f, 0.0f, true}, {"mouth", -0.012f, 0.12f, 0.15f, 0.0f, true}};

struct Clothes {
    const char *id, *name, *json;
};
constexpr Clothes kClothes[] = {{"", "Underclothes", R"({"garment": "none", "footwear": "bare", "undressed": true, "fists": false})"},
    {"tunic", "Tunic", R"({"garment": "tunic", "fists": false, "main": "#7a8a6a", "trim": "#d8c8a0"})"},
    {"dress", "Dress", R"({"garment": "dress", "fists": false, "footwear": "slippers", "main": "#5a4a7a", "trim": "#c8a85a"})"},
    {"robe", "Robe", R"({"garment": "robe", "fists": false, "main": "#2f5a78", "trim": "#d8b86a"})"},
    {"leather", "Leather armor", R"({"garment": "armor", "suit": "leather", "fists": false, "handwear": "bracers"})"},
    {"mail", "Mail and helmet", R"({"garment": "armor", "suit": "mail", "fists": false, "headgear": "helmet", "handwear": "gloves", "legPlates": "greaves"})"},
    {"plate", "Plate armor", R"({"garment": "armor", "suit": "plate", "fists": false, "footwear": "sabatons", "handwear": "gauntlets", "legPlates": "cuisses"})"}};

constexpr u32 kWardrobe = sizeof(kClothes) / sizeof(kClothes[0]);
constexpr f32 kFov = 0.35f; // from some way off, so that noses do not grow
} // namespace

String CreatorDemo::savedPath() {
    String folder;
    if (platform::knownFolderPath(platform::KnownFolder::UserData, folder) != platform::FileError::None) return "Character.json";
    return folder.append("/Character.json"), folder;
}

bool CreatorDemo::build() {
    free = false;
    ground(40.0f, 0x6A6A6A, 0x666666);
    setSun(0.75f, 0.6f, 80000.0f, 0xFFF4E8);
    dimSky(Vec3{2600.0f, 2700.0f, 2800.0f}, Vec3{1500.0f, 1550.0f, 1600.0f}); // a plain wall, lighter above
    m_style = engine().renderer().settings.style;
    if (const String wish(gStyle.get()); !wish.empty() && !render::findArtStyle(wish.view(), m_style)) NT_LOG_WARNING("Creator", "There is no art style '%s'", wish.cStr());
    for (u32 i = 0; i < kWardrobe; ++i) {
        if (StringView(gStart.get()) == kClothes[i].id) m_wears = i;
    }
    m_panel.seed = static_cast<u32>(Instant::now().nanoseconds >> 10);
    wardrobe(); // its files are on their way
    return true;
}

void CreatorDemo::clear() {
    m_person.destroy();
    wardrobe().release(m_kit);
    m_editor.reset();
}

custom::Config CreatorDemo::read(StringView text) const {
    const custom::Catalog& catalog = *const_cast<CreatorDemo*>(this)->wardrobe().catalog();
    custom::Config config;
    JsonDocument json;
    if (!custom::fromCode(text, json) || !custom::repair(json.root(), catalog, config)) config = {};
    return config;
}

void CreatorDemo::begin() {
    const custom::Catalog& catalog = *wardrobe().catalog();
    custom::Config config;
    if (const String path(gFile.get()); !path.empty()) {
        String text;
        if (platform::readTextFile(path.cStr(), text) == platform::FileError::None) config = read(text.view());
        if (config.species.isEmpty()) NT_LOG_WARNING("Creator", "This is nobody: %s", path.cStr());
    }
    if (config.species.isEmpty()) {
        const custom::Sheet* sheet = catalog.sheet(Name(gSpecies.get()), Name(gSex.get()));
        if (!sheet && !catalog.species().empty()) sheet = catalog.sheet(catalog.species()[0].id, {});
        if (!sheet) return;
        config.species = sheet->species->id, config.sex = sheet->sex, config.seed = 7;
        if (gSeed.get() != 0) custom::randomPerson(config, catalog, config.species, config.sex, {.seed = static_cast<u32>(gSeed.get()), .strength = static_cast<f64>(gStrength.get())});
    }
    m_editor = makeUnique<custom::Editor>(catalog, move(config));
    for (const custom::Preset& preset : catalog.presets()) {
        if (preset.id.view() == StringView(gPreset.get())) m_editor->preset(preset);
    }
    if (const String what(gShow.get()); !what.empty()) m_panel.show(*m_editor, Name(what.view()));
}

// One dressing at a time: what changes meanwhile is dressed when it is done
void CreatorDemo::dress() {
    if (!m_editor || wardrobe().waiting() > 0) return;
    if (m_kit.revision != m_revision) {
        // (Whoever wears a kit follows it by themselves one day; then only the first time is needed)
        m_person.destroy();
        m_person.create(engine(), m_kit, {0.0f, 0.01f, 0.0f}, kPi, m_kit.size > 0.0f ? m_kit.size : 1.0f);
        m_revision = m_kit.revision, m_looks = m_dressed;
    }
    if (m_dressed == m_editor->looks() && m_expression == m_panel.expression() && m_wore == m_wears) return;
    m_dressed = m_editor->looks(), m_expression = m_panel.expression(), m_wore = m_wears;
    custom::Config config = m_editor->config();
    if (!m_expression.isEmpty() && !config.find(Name("expression.rest"))) config.change(Name("expression.rest")).text = m_expression.view();
    FolkLook look;
    JsonDocument clothes;
    if (clothes.parse(kClothes[m_wears].json)) readFolk(clothes.root(), look);
    wardrobe().dress(look, 7, m_kit, config.toJson(m_editor->catalog()).view());
}

void CreatorDemo::frame(f32 dt) {
    engine().renderer().settings.style = m_style;
    if (!m_editor && wardrobe().catalog()) begin();
    if (m_editor && gShuffle.get() > 0.0f && (m_shuffled += dt) > gShuffle.get()) {
        m_shuffled = 0.0f;
        const Array<custom::Species>& all = m_editor->catalog().species();
        const custom::Species& kin = all[m_panel.seed / 7 % all.size()];
        m_editor->become(kin.id, kin.sexes[m_panel.seed % kin.sexes.size()]);
        m_editor->random({.seed = m_panel.seed, .strength = static_cast<f64>(gStrength.get())});
        m_panel.seed = m_panel.seed * 1664525u + 1013904223u;
        m_wears = m_panel.seed >> 8 & 3 ? 0 : m_panel.seed % kWardrobe;
    }
    dress();
    if (m_turns && m_drag == Drag::None) m_goal.orbit(dt * 0.6f, 0.0f);
    aim(!m_aimed, dt);
}

void CreatorDemo::step(f32 dt) {
    // On the spot
    if (m_person.exists() && m_walks) m_person.walk(m_person.facing() * (1.5f * m_person.size()), dt), m_person.teleport({0.0f, 0.01f, 0.0f}, kPi);
}

void CreatorDemo::aim(bool atOnce, f32 dt) {
    if (!m_person.exists()) return;
    const Name focus = m_panel.focus();
    const f32 size = max(m_person.size(), 0.2f) * 1.8f;
    if (!(focus == m_focus) || atOnce) {
        m_focus = focus;
        const View* view = &kViews[0];
        for (const View& one : kViews) {
            if (focus.view() == one.focus) view = &one;
        }
        const Span<const Transform> joints = m_person.joints();
        const f32 head = joints.size() > kHead ? m_person.shownPlace().transformPoint(joints[kHead].translation).y : size * 0.87f;
        // Heads are not much smaller on small people
        const f32 scale = view->head ? lerp(size, 1.8f, 0.35f) : size;
        m_goal.fovY = kFov, m_goal.nearest = 0.15f, m_goal.farthest = 12.0f;
        m_goal.target = {0.0f, view->head ? head + view->up * scale : view->up * size, 0.0f};
        m_goal.distance = view->tall * scale * 0.5f / tan(kFov * 0.5f);
        m_goal.yaw = view->yaw + gYaw.get() * kDegreesToRadians, m_goal.pitch = view->pitch;
        m_aimed = true, m_size = size;
    } else if (abs(size - m_size) > 0.001f) {
        // Somebody taller: the same part of them, from the same side
        m_goal.target.y *= size / m_size, m_goal.distance *= size / m_size, m_size = size;
    }
    const f32 part = atOnce || unattended() ? 1.0f : 1.0f - exp(-7.0f * dt);
    f32 around = modulo(m_goal.yaw - m_camera.yaw + kPi, kTwoPi) - kPi; // the shorter way
    m_camera.yaw += around * part, m_camera.pitch = lerp(m_camera.pitch, m_goal.pitch, part), m_camera.distance = lerp(m_camera.distance, m_goal.distance, part);
    m_camera.target = lerp(m_camera.target, m_goal.target, part), m_camera.fovY = kFov;
}

void CreatorDemo::follow(f32) {
    lens().fovY = kFov, lens().nearPlane = m_camera.nearPlane();
    look = m_camera.transform();
    // The person stands in the middle of what the panel leaves free
    if (gPanel.get()) {
        const Vec2 screen = screenSize();
        const f32 high = 2.0f * m_camera.distance * tan(kFov * 0.5f), aside = m_room * 0.5f / max(screen.y, 1.0f) * high;
        look.translation = look.translation - look.rotation.rotate({1, 0, 0}) * aside;
    }
}

void CreatorDemo::onEvent(DemoContext& context, const platform::Event& event) {
    WorldDemo::onEvent(context, event);
    using platform::EventType;
    switch (event.type) {
        case EventType::MouseButtonDown: m_drag = event.mouseButton.button == platform::MouseButton::Left ? Drag::Turn : Drag::Move, m_mouse = {static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)}; break;
        case EventType::MouseButtonUp: m_drag = Drag::None; break;
        case EventType::MouseMove: {
            const Vec2 now{static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)}, by = (now - m_mouse) / max(screenSize().y, 1.0f);
            if (m_drag == Drag::Turn) m_goal.orbit(-by.x * 4.0f, by.y * 2.5f), m_goal.pitch = clamp(m_goal.pitch, -0.6f, 1.2f);
            else if (m_drag == Drag::Move) m_goal.pan(by);
            m_mouse = now;
            break;
        }
        case EventType::MouseWheel: m_goal.zoom(event.mouseWheel.delta); break;
        default: break;
    }
}

void CreatorDemo::overlay(ui::Context& ui) {
    if (!m_editor || !gPanel.get()) return;
    const f32 unit = max(ui.scale(), 0.1f), high = screenSize().y / unit, wide = screenSize().x / unit;
    m_room = min(456.0f * unit, screenSize().x * 0.5f);
    const custom::CreatorPanel::Asked asked = m_panel.draw(ui, *m_editor, {.position = {16.0f, 16.0f}, .size = {440.0f, max(high - 32.0f, 300.0f)}});
    if (asked == custom::CreatorPanel::Asked::Save) {
        const String text = m_editor->config().toJson(m_editor->catalog()), path = savedPath();
        const bool done = platform::writeFileAtomic(path.cStr(), text.cStr(), text.size()) == platform::FileError::None;
        if (done) m_editor->markSaved();
        m_said = String::format(done ? "Saved: %s" : "Cannot write %s", path.cStr());
    } else if (asked == custom::CreatorPanel::Asked::Load) {
        String text;
        const String path = savedPath();
        custom::Config config;
        if (platform::readTextFile(path.cStr(), text) == platform::FileError::None) config = read(text.view());
        if (config.species.isEmpty()) m_said = "Nobody has been saved yet.";
        else m_editor->load(move(config)), m_editor->markSaved(), m_said.clear();
    }
    if (ui.beginWindow("View", {.position = {max(wide - 286.0f, 470.0f), 16.0f}, .size = {270.0f, 0.0f}, .resizable = false})) {
        if (ui.beginCombo("Wears", kClothes[m_wears].name)) {
            for (u32 i = 0; i < kWardrobe; ++i) {
                if (ui.selectable(kClothes[i].name, i == m_wears)) m_wears = i;
            }
            ui.endCombo();
        }
        if (ui.beginCombo("Style", render::artStyleName(m_style))) {
            for (u32 i = 0; i < render::kArtStyles; ++i) {
                if (ui.selectable(render::artStyleName(static_cast<render::ArtStyle>(i)), static_cast<render::ArtStyle>(i) == m_style)) m_style = static_cast<render::ArtStyle>(i);
            }
            ui.endCombo();
        }
        ui.toggle("Walks", m_walks);
        ui.toggle("Turns", m_turns);
        if (ui.button("Look again")) m_focus = {};
        if (!m_said.empty()) ui.paragraph(m_said);
    }
    ui.endWindow();
}

} // namespace sandbox
