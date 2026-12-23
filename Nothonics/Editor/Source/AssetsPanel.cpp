#include <Nothonics/Editor/Panels.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

namespace nt::editor {

void AssetsPanel::draw(ui::Context& ui, Workspace& work) {
    if (!ui.beginWindow("Assets", {.size = {520, 260}})) return ui.endWindow();
    // Where we are; every part of it leads there
    const f32 widths[] = {0.6f, 0.4f};
    ui.row(widths);
    String above = m_folder.empty() ? String("Assets") : String("Assets/") + m_folder.view();
    if (ui.button(m_folder.empty() ? "Assets" : String::format("< %s##up", above.cStr()).view())) m_folder = platform::pathParent(m_folder);
    ui.textField("##find", m_filter, "Find in all folders");

    ui.beginScroll("files");
    struct Item {
        StringView path, name;
        bool folder;
    };
    Array<Item> items;
    for (const AssetFiles::File& f : work.files.all()) {
        if (!m_filter.empty()) continue;
        if (platform::pathParent(f.path) == m_folder.view() && f.folder) items.push({f.path, platform::pathFileName(f.path), true});
    }
    Array<StringView> found;
    work.files.find({}, m_filter, found);
    for (const StringView path : found) {
        if (!m_filter.empty() || platform::pathParent(path) == m_folder.view()) items.push({path, m_filter.empty() ? platform::pathFileName(path) : path, false});
    }
    if (items.empty()) ui.label(m_filter.empty() ? "This folder is empty" : "Nothing is called like that", ui.style().textDim);
    String enter;
    const ui::RowRange rows = ui.beginRows(items.size());
    for (u32 i = rows.begin; i < rows.end; ++i) {
        const Item& item = items[i];
        ui.pushId(item.path);
        if (ui.selectable(item.folder ? String::format("[ %s ]", String(item.name).cStr()).view() : item.name, m_selected == item.path)) m_selected = item.path;
        const bool twice = ui.lastItem().doubleClicked;
        if (!item.folder) {
            ui.dragSource(kDragFile, item.path, item.name);
            if (ui.beginContextMenu("file")) {
                const String path(item.path);
                if (ui.menuItem("Open") && onOpen) onOpen(path);
                if (ui.menuItem("Place in the scene") && work.place(path, {}) == kNoNode) work.say("This kind of file is nothing that can be placed");
                ui.beginDisabled(work.primary() == kNoNode);
                if (ui.menuItem("Use for the selected object") && !work.attach(path, work.primary())) work.say("This kind of file is not for that");
                ui.endDisabled();
                if (ui.menuItem("Load again")) work.engine().assets().reload(path), work.fileChanged(path);
                if (ui.menuItem("Show the folder")) platform::openExternally(platform::pathParent(platform::pathJoin(work.folder(), path)));
                ui.endPopup();
            }
        }
        ui.popId();
        if (!twice) continue;
        if (item.folder) enter = item.path;
        else if (onOpen) onOpen(item.path);
    }
    ui.endRows();
    if (!enter.empty()) m_folder = move(enter);
    ui.endScroll();
    ui.endWindow();
}

} // namespace nt::editor
