#include <Game/InterfaceDemo.h>

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;

namespace {
constexpr StringView kKinds[] = {"Texture", "Mesh", "Sound", "Scene"};
u32 kindOf(u32 item) { return static_cast<u32>(hash64(&item, sizeof(item), 1) % 4); }

// What a game would load from a file
constexpr StringView kView = R"({
  "styles": {
    "button": { "button": true, "padding": [20, 9], "fill": "#2B3446", "border": "#53617F", "borderWidth": 1, "radius": 6, "textSize": 18,
                "textAlign": "center", "hovered": { "fill": "#4F8CFF", "scale": 1.04 }, "pressed": { "fill": "#3A6FD0", "scale": 0.98 } }
  },
  "root": { "flow": "stack", "children": [
    { "id": "panel", "anchor": [0, 1], "margin": 24, "width": 300, "padding": [18, 12, 18, 16], "gap": 6, "image": "frame", "slice": 5,
      "scale": 1, "children": [
      { "id": "name", "textSize": 15 },
      { "id": "health", "height": 14, "fill": "#10141C", "radius": 3, "bar": "#6FE07A", "barBottom": "#2E9A48" } ] },
    { "id": "pause", "modal": true, "visible": false, "flow": "stack", "width": "grow", "height": "grow", "fill": "#05070CB0", "appear": { "seconds": 0.2 },
      "children": [ { "anchor": [0.5, 0.5], "width": 300, "padding": 24, "gap": 12, "fill": "#1B2230F4", "border": "#53617F", "borderWidth": 1, "radius": 12,
        "shadow": 24, "appear": { "seconds": 0.35, "offset": [0, 40], "ease": "BackOut" }, "children": [
          { "text": "Pause", "textSize": 30, "bold": true, "textAlign": "center", "margin": [0, 0, 0, 8] },
          { "style": "button", "id": "resume", "text": "Go on" },
          { "flow": "row", "gap": 12, "across": "center", "children": [
            { "text": "Volume" },
            { "id": "volume", "slider": true, "steps": 20, "width": "grow", "height": 22, "padding": 4, "fill": "#10141C", "radius": 6, "bar": "#4F8CFF" } ] },
          { "style": "button", "id": "leave", "text": "Back to the list", "hovered": { "fill": "#B04848", "scale": 1.04 } } ] } ] } ] }
})";
u32 sizeOf(u32 item) { return static_cast<u32>(hash64(&item, sizeof(item), 2) % 9000) + 4; }
} // namespace

InterfaceDemo::InterfaceDemo() : m_name("Player one"), m_notes("Several lines,\nwith undo by Escape.") {
    m_order.resize(kItems);
    for (u32 i = 0; i < kItems; ++i) m_order[i] = i;
}

bool InterfaceDemo::onStart(DemoContext& context) {
    // A frame of 4 pixels around a dark middle, stretched as nine slices
    u32 pixels[16 * 16];
    for (u32 i = 0; i < 256; ++i) {
        const u32 x = i % 16, y = i / 16, edge = min(min(x, 15 - x), min(y, 15 - y));
        const bool corner = min(x, 15 - x) < 5 && min(y, 15 - y) < 5;
        pixels[i] = edge == 0 ? 0xFF1A2230u : edge < 3 ? (corner ? 0xFF6FD0FFu : 0xFF3C8CC8u) : edge == 3 ? 0xFF1A2230u : 0xD0302418u;
    }
    rhi::TextureDesc desc;
    desc.format = rhi::Format::RGBA8Srgb;
    desc.width = desc.height = 16;
    desc.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::CopyDest;
    desc.debugName = "Interface frame";
    m_frameTexture = rhi::createTexture(context.device, desc);
    if (!m_frameTexture) return false;
    rhi::uploadTexture(context.device, m_frameTexture, 0, 0, 1, pixels);
    m_frame = context.uiRenderer->addImage(rhi::textureView(m_frameTexture), true);
    if (m_frame == 0) return false;
    m_view.nameImage("frame", m_frame, {16, 16});
    String error;
    if (m_view.load(kView, &error)) return true;
    NT_LOG_ERROR("InterfaceDemo", "The view: %s", error.cStr());
    return false;
}

void InterfaceDemo::onStop(DemoContext& context) {
    context.uiRenderer->removeImage(m_frame);
    if (m_frameTexture) rhi::destroyTexture(context.device, m_frameTexture);
    m_frameTexture = nullptr;
}

void InterfaceDemo::onUi(DemoContext& context, ui::Context& ui) {
    if (m_autorun > 0.0) m_theme = static_cast<u32>(min(m_time / m_autorun, 0.999) * 3.0 + 1.0) % 3; // ends with the dark one
    ui.setStyle(m_theme == 0 ? ui::Style::dark() : m_theme == 1 ? ui::Style::light() : ui::Style::highContrast());
    if (m_autorun > 0.0 && !m_arranged && m_time > m_autorun * 0.5) arrange(ui, m_arranged = true);
    if (m_autorun > 0.0) m_paused = m_time > m_autorun * 0.2 && m_time < m_autorun * 0.45;
    if (m_showDisplay) display(context, ui);
    if (m_paused) return; // only the menu
    ui.dockSpace("interface");
    menuBar(context, ui);
    if (m_showWidgets) widgets(ui);
    if (m_showLists) lists(ui);
    if (m_showText) text(ui);
    if (m_showLook) look(context, ui);
}

void InterfaceDemo::menuBar(DemoContext& context, ui::Context& ui) {
    if (ui.beginWindow("Interface", {.position = {20, 20}, .size = {380, 0}, .movable = true})) {
        ui.beginMenuBar();
        if (ui.beginMenu("Demo")) {
            if (ui.menuItem("Ask something...")) ui.openPopup("Question");
            if (ui.menuItem("Pause the game")) m_paused = m_showDisplay = true;
            if (ui.menuItem("Back to the list", "Esc")) context.requestExit();
            ui.endMenu();
        }
        if (ui.beginMenu("Windows")) {
            if (ui.menuItem("Widgets", {}, m_showWidgets)) m_showWidgets = !m_showWidgets;
            if (ui.menuItem("Lists", {}, m_showLists)) m_showLists = !m_showLists;
            if (ui.menuItem("Text", {}, m_showText)) m_showText = !m_showText;
            if (ui.menuItem("Look", {}, m_showLook)) m_showLook = !m_showLook;
            if (ui.menuItem("Game display", {}, m_showDisplay)) m_showDisplay = !m_showDisplay;
            if (ui.menuItem("Side by side")) arrange(ui, true);
            if (ui.menuItem("Loose")) arrange(ui, false);
            ui.endMenu();
        }
        ui.endMenuBar();
        ui.paragraph("Move windows by their titles, and drop them on the marks that appear to dock them. Resize them at the lower right corner. The key below Escape opens the console, F1 the statistics.");
        if (ui.button("Ask")) ui.openPopup("Question");
        ui.tooltip("Opens a window that has to be answered first");
        if (ui.beginModal("Question")) {
            ui.paragraph("Is this a good question?");
            if (ui.primaryButton("Yes")) ui.closePopup();
            ui.sameLine();
            if (ui.button("No")) ui.closePopup();
            ui.endPopup();
        }
    }
    ui.endWindow();
}

void InterfaceDemo::arrange(ui::Context& ui, bool docked) {
    constexpr StringView kWindows[] = {"Widgets", "Lists", "Text", "Look"};
    for (const StringView window : kWindows) ui.undock(window);
    if (!docked) return;
    ui.dock("Widgets", "interface", ui::DockSide::Left, 0.3f);
    ui.dock("Lists", "interface", ui::DockSide::Right, 0.32f);
    ui.dockBeside("Text", "Lists", ui::DockSide::Bottom, 0.45f);
    ui.dockBeside("Look", "Text", ui::DockSide::Middle);
}

void InterfaceDemo::widgets(ui::Context& ui) {
    constexpr StringView kQualities[] = {"Low", "Medium", "High", "Ultra"};
    if (ui.beginWindow("Widgets", {.position = {20, 210}, .size = {380, 560}, .open = &m_showWidgets})) {
        if (ui.button("Button")) ++m_clicks;
        ui.sameLine();
        ui.primaryButton("Primary");
        ui.sameLine();
        ui.labelFormat("%u clicks", m_clicks);
        ui.checkbox("Checkbox", m_check);
        ui.sameLine(16);
        if (ui.radio("One", m_radio == 0)) m_radio = 0;
        ui.sameLine(16);
        if (ui.radio("Two", m_radio == 1)) m_radio = 1;
        ui.toggle("Toggle", m_toggle);
        ui.beginDisabled(!m_toggle);
        ui.slider("Volume", m_volume, 0.0f, 1.0f);
        ui.endDisabled();
        ui.slider("Count", m_count, 0, 10);
        ui.slider("Health", m_health, 0.0f, 1.0f);
        ui.drag("Position", m_position);
        ui.combo("Quality", m_quality, kQualities);
        ui.colorEdit("Color", m_color, true);
        ui.textField("Name", m_name, "Your name");
        ui.textArea("Notes", m_notes, 60.0f);
        f32 wave[100];
        for (u32 i = 0; i < 100; ++i) wave[i] = sin(static_cast<f32>(m_time) * 2.0f + static_cast<f32>(i) * 0.12f) * m_volume;
        ui.plotLines("Wave", wave, -1.0f, 1.0f);
        ui.plotBars("Bars", {wave, 32}, -1.0f, 1.0f);
        ui.progress(fract(static_cast<f32>(m_time) * 0.2f));
    }
    ui.endWindow();
}

void InterfaceDemo::sortItems() {
    const u32 column = m_sort.column;
    const bool down = m_sort.descending;
    sort(m_order.span(), [column, down](u32 x, u32 y) {
        const u32 a = down ? y : x, b = down ? x : y;
        const u32 ka = column == 1 ? kindOf(a) : column == 2 ? sizeOf(a) : a, kb = column == 1 ? kindOf(b) : column == 2 ? sizeOf(b) : b;
        return ka != kb ? ka < kb : a < b;
    });
    m_sorted = m_sort;
}

void InterfaceDemo::lists(ui::Context& ui) {
    if (ui.beginWindow("Lists", {.position = {420, 20}, .size = {400, 520}, .open = &m_showLists})) {
        if (ui.beginTabs("lists")) {
            if (ui.tab("Table")) {
                ui.label("100 000 rows; click a header to sort.", ui.style().textDim);
                const ui::TableColumn columns[] = {{"Name"}, {"Kind", 90.0f}, {"Size", 80.0f}};
                if (ui.beginTable("items", columns, {.height = ui.remainingHeight() / ui.scale() - 40.0f, .sort = &m_sort})) {
                    if (m_sorted.column != m_sort.column || m_sorted.descending != m_sort.descending) sortItems();
                    const ui::RowRange rows = ui.beginRows(kItems, ui.tableRowHeight());
                    for (u32 i = rows.begin; i < rows.end; ++i) {
                        const u32 item = m_order[i];
                        ui.pushId(item);
                        ui.tableRow(item == m_selected);
                        ui.tableCell();
                        char name[32];
                        formatString(name, sizeof(name), "item_%05u", item);
                        if (ui.selectable(name)) m_selected = item;
                        ui.tableCell();
                        ui.label(kKinds[kindOf(item)], ui.style().textDim);
                        ui.tableCell();
                        ui.labelFormat("%u KB", sizeOf(item));
                        ui.popId();
                    }
                    ui.endRows();
                    ui.endTable();
                }
            }
            if (ui.tab("Tree")) {
                if (ui.beginTree("World", true)) {
                    ui.beginTree("Camera", false, true);
                    if (ui.beginTree("Player", true)) {
                        ui.beginTree("Sword", false, true);
                        ui.beginTree("Shield", false, true);
                        ui.endTree();
                    }
                    if (ui.beginTree("Lights")) {
                        ui.beginTree("Sun", false, true);
                        ui.beginTree("Lamp", false, true);
                        ui.endTree();
                    }
                    ui.endTree();
                }
            }
            if (ui.tab("Choices")) ui.listBox("Kind", m_radio, {kKinds, 2}, 2);
            ui.endTabs();
        }
    }
    ui.endWindow();
}

void InterfaceDemo::text(ui::Context& ui) {
    if (ui.beginWindow("Text", {.position = {840, 20}, .size = {420, 330}, .open = &m_showText})) {
        ui.heading("Gr\xC3\xBC\xC3\x9F" "e, \xC5\xBElu\xC5\xA5ou\xC4\x8Dk\xC3\xBD k\xC5\xAF\xC5\x88!");
        ui.paragraph("The engine draws its own font, so that every program has one. TrueType fonts load from files, and one can stand in for "
                     "the characters another lacks. Long texts continue on the next line.");
        const StringView link = ui.richText("Parts can be [b]bold[/b], have [color=#FF8A3C]a color[/color], or be [link=first]a link[/link].");
        if (!link.empty()) m_link = "The link was clicked.";
        ui.label(m_link, ui.style().textDim);
        const f32 sizes[] = {11.0f, 15.0f, 22.0f, 34.0f, 80.0f};
        for (const f32 size : sizes) {
            const f32 pixels = size * ui.scale();
            const ui::Rect place = ui.allocate({0.0f, pixels * 1.15f});
            ui.windowList().text(place.min, {ui.fontFamily(), pixels}, "AVA Wave 0123", ui.style().text);
        }
    }
    ui.endWindow();
}

void InterfaceDemo::look(DemoContext& context, ui::Context& ui) {
    constexpr StringView kThemes[] = {"Dark", "Light", "High contrast"};
    if (ui.beginWindow("Look", {.position = {840, 370}, .size = {420, 0}, .open = &m_showLook})) {
        ui.combo("Theme", m_theme, kThemes);
        ui.slider("Size", m_scale, 0.75f, 2.0f);
        // Everything would move away under the mouse if it grew at once
        if (!ui.lastItem().held) context.uiScale = m_scale;
        ui.colorPicker("Accent", m_color);
    }
    ui.endWindow();
}

// What a game shows while it is played: a retained view from a file, and a radar drawn by hand.
void InterfaceDemo::display(DemoContext& context, ui::Context& ui) {
    ui::DrawList& list = ui.background();
    const f32 s = ui.scale();
    const Vec2 screen{static_cast<f32>(context.extent.width), static_cast<f32>(context.extent.height)};
    const Vec2 middle{screen.x - 90.0f * s, screen.y - 90.0f * s};
    list.circle(middle, 60.0f * s, ui::Color::hex(0x10141C, 170));
    const f32 angle = static_cast<f32>(m_time);
    list.line(middle, middle + Vec2{cos(angle), sin(angle)} * 54.0f * s, ui::Color::hex(0x6FE07A), 2.5f * s);
    for (u32 i = 0; i < 5; ++i) {
        const f32 a = static_cast<f32>(i) * 2.4f, r = (18.0f + 8.0f * static_cast<f32>(i)) * s;
        list.circle(middle + Vec2{cos(a), sin(a)} * r, 3.0f * s, ui::Color::hex(0xFFC857));
    }

    const ui::ElementId health = m_view.find("health"), panel = m_view.find("panel"), pause = m_view.find("pause");
    m_view.setText(m_view.find("name"), m_name);
    if (m_view.value(health) != m_health && !m_view.animating(health)) {
        if (m_health < m_view.value(health)) m_view.animate(panel, ui::Property::Offset, {-8, 0, 0, 0}, {}, {.seconds = 0.4f, .ease = Ease::ElasticOut});
        m_view.animate(health, ui::Property::Value, {m_health, 0, 0, 0}, {.seconds = 0.25f});
    }
    if (m_view.clicked(m_view.find("resume")) || m_view.cancelled()) m_paused = false;
    if (m_view.clicked(m_view.find("leave"))) context.requestExit();
    if (m_view.changed(m_view.find("volume"))) m_volume = m_view.value(m_view.find("volume"));
    if (m_paused != m_view.visible(pause)) {
        m_view.setVisible(pause, m_paused);
        m_view.setValue(m_view.find("volume"), m_volume);
        m_view.setFocus(m_paused ? m_view.find("resume") : 0);
    }
    m_view.update(screen, s, m_step);
    m_step = 0.0;
    m_view.draw(m_paused ? ui.foreground() : list);
}

} // namespace sandbox
