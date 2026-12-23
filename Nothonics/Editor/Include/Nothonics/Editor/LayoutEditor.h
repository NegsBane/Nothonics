#pragma once

// The editor for .ui files: the layout as it is on a screen of any size, a tree of its elements, and their properties, styles
// and templates. It can be tried out with the mouse and the keyboard.

#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Editor/LayoutFile.h>
#include <Nothonics/UI/View.h>

namespace nt::editor {

String newLayout(); // a small menu

struct LayoutScreen {
    const char* name;
    f32 width, height; // pixels
    f32 scale;         // of the user interface there
};
Span<const LayoutScreen> layoutScreens();

class LayoutEditor final : public AssetEditor {
public:
    using Path = Array<u32>; // the number of the child on each level; empty: the outermost element

    using AssetEditor::AssetEditor;
    ~LayoutEditor() override;
    void dispose() override;

    bool modified() const override { return m_history.modified(); }
    void undo() override;
    void redo() override;
    StringView undoLabel() const override { return m_history.undoLabel(); }
    StringView redoLabel() const override { return m_history.redoLabel(); }
    void show() override;
    void hide() override;
    void update(f64 deltaSeconds) override;
    void panel(ui::Context& ui) override;
    void overlay(ui::Context& ui, ui::DrawList& list) override;
    bool key(platform::Key key, u8 modifiers) override;
    bool press(Vec2 mouse, u8 modifiers) override;
    void drag(Vec2 mouse, u8 modifiers) override;
    void release(Vec2 mouse, u8 modifiers) override;
    void cancel() override;
    void hover(Vec2 mouse) override;
    ui::Rect pictureIn(const ui::Rect& area) const override;
    bool wantsGrid() const override { return false; }
    void seal() override { m_history.seal(); }

    const LayoutFile& layout() const { return m_history.now(); }
    void change(const LayoutFile& next, StringView label, u64 merge = 0);
    const String& problem() const { return m_problem; } // why it cannot be shown as it is now; empty: nothing

    // What is shown and edited: the layout, or one of its templates
    i32 shownTemplate() const { return m_template; } // -1: the layout
    void showTemplate(i32 index);
    const Path& selected() const { return m_selected; }
    void select(const Path& path);
    bool isSelected(const Path& path) const;
    const LayoutElement* element(const Path& path) const; // null: there is none
    const LayoutElement& selection() const { return *element(m_selected); }
    void setProperty(StringView group, StringView key, StringView json, StringView label, u64 merge = 0); // of the selected one
    void insert(const LayoutElement& element, StringView label); // in the selected one, or after it
    void addPreset(u32 index);
    static Span<const char* const> presets();
    void removeSelected();
    void duplicate();
    void moveTo(const Path& from, const Path& parent, u32 index); // within the tree
    String makeStyle(StringView name); // of what the selected element has itself. Empty: it has nothing
    bool makeTemplate(StringView name);
    void removeTemplate(); // that is shown

    // On the screen, in pixels of the window; empty: not seen
    ui::Rect rectOf(const Path& path) const;
    ui::View& shown() { return m_view; }

    u32 screen = 0; // one of layoutScreens()
    bool trying = false; // the mouse and keys are the layout's
    bool mirrored = false;
    u32 behind = 0;  // Dark, Light, Sky

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    void saved() override { m_history.markSaved(); }

private:
    struct State : LayoutFile {
        State() = default;
        explicit State(const LayoutFile& file) : LayoutFile(file) {}
        u64 bytes() const;
    };
    struct Picture {
        String name, file;
        bool pixels = false;
        asset::AssetHandle<runtime::UiImage> image;
        asset::AssetHandle<runtime::UiPixelImage> pixelImage;
        const runtime::UiImage* get() const { return pixels ? static_cast<const runtime::UiImage*>(pixelImage.get()) : image.get(); }
    };
    struct Drawn { // of the tree in the panel
        Path path;
        u32 depth = 0;
    };
    enum class Hold : u8 { Nothing, Move, Right, Bottom, Corner };
    LayoutElement& tree(LayoutFile& file) const { return m_template < 0 ? file.root : file.templates[static_cast<u32>(m_template)].element; }
    LayoutElement* element(LayoutFile& file, const Path& path) const;
    void changed();
    void loadImages();
    void build();
    ui::ElementId idOf(const Path& path) const; // in the view
    f32 pixelsPerUnit() const;
    bool findAt(Vec2 mouse, Path& path) const; // the innermost one
    ui::Flow flowOf(const Path& path) const;
    Hold handleAt(Vec2 mouse) const;
    void moveInStack(Vec2 mouse, bool snaps);
    void moveInFlow(Vec2 mouse);
    void nudge(Vec2 step);
    platform::Event mouseEvent(platform::EventType type, Vec2 mouse) const;

    struct Known;
    static const Known kKnown[];
    bool knownFields(ui::Context& ui, const LayoutElement& e, StringView group, u32 part, u64 merge, LayoutFile& next, LayoutElement& to);
    bool field(ui::Context& ui, const Known& known, const String& now, String& json);
    void screenPanel(ui::Context& ui);
    void treePanel(ui::Context& ui);
    void elementPanel(ui::Context& ui);
    void stylePanel(ui::Context& ui);
    void imagePanel(ui::Context& ui);
    void properties(ui::Context& ui, const LayoutElement& e, bool ofStyle);

    History<State> m_history;
    u32 m_version = 1, m_seenVersion = 0;
    i32 m_template = -1;
    Path m_selected;
    String m_problem;
    i32 m_style = -1; // that is edited below
    u32 m_state = 0;
    String m_name;    // of a style or template to be made

    // On the stage
    ecs::Entity m_entity;
    ui::View m_view;
    Array<Picture> m_images;
    u64 m_seenImages = 0;

    Hold m_hold = Hold::Nothing;
    Vec2 m_mouse, m_pressed;
    ui::Rect m_start; // of the selected one
    bool m_moved = false;
    LayoutFile m_before;
};

} // namespace nt::editor
