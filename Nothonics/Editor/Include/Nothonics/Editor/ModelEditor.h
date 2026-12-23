#pragma once

// The model builder: a ModelWork on a stage, with the mouse and the windows for it.

#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/ModelWork.h>

namespace nt::editor {

String newModel(); // a cube, as a file

class ModelEditor final : public AssetEditor {
public:
    using AssetEditor::AssetEditor;
    ~ModelEditor() override;
    void dispose() override;

    bool modified() const override { return work.history().modified(); }
    void undo() override { work.undo(); }
    void redo() override { work.redo(); }
    StringView undoLabel() const override { return work.history().undoLabel(); }
    StringView redoLabel() const override { return work.history().redoLabel(); }
    void show() override;
    void hide() override;
    void update(f64 deltaSeconds) override;
    void panel(ui::Context& ui) override;
    void overlay(ui::Context& ui, ui::DrawList& list) override;
    void windows(ui::Context& ui) override;
    bool key(platform::Key key, u8 modifiers) override;
    bool press(Vec2 mouse, u8 modifiers) override;
    void drag(Vec2 mouse, u8 modifiers) override;
    void release(Vec2 mouse, u8 modifiers) override;
    void cancel() override;
    void hover(Vec2 mouse) override { m_mouse = mouse; }
    Aabb bounds() const override;
    void seal() override { work.history().seal(); }

    ModelWork work;
    bool showUvs = false;

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    void saved() override { work.history().markSaved(); }

private:
    void rebuild();
    void releaseMeshes();
    void drawLines();
    void run(const ToolSettings& settings);
    void run(ModelTool tool) { run(ToolSettings::of(tool)); }
    bool settingsOf(ui::Context& ui, ToolSettings& settings); // true: changed
    void toolButtons(ui::Context& ui);
    void materials(ui::Context& ui);
    void exportGlb();
    // The nearest vertex or edge to the mouse that can be seen
    u32 vertexAt(Vec2 mouse);
    bool edgeAt(Vec2 mouse, ModelEdge& edge);
    void click(Vec2 mouse, u8 modifiers);
    void selectBox(Vec2 from, Vec2 to, bool add);

    // Texture coordinates
    void uvWindow(ui::Context& ui);
    void uvImage(ui::Context& ui);
    void uvCornersAt(Vec2 uv, f32 reach, Array<u32>& out) const;
    void dropUvImage();

    // On the stage
    ecs::Entity m_entity;
    render::MeshId m_mesh = render::kInvalidMesh;
    Array<render::MaterialId> m_own; // for materials without a file
    Array<asset::AssetHandle<runtime::RenderMaterial>> m_files;
    u32 m_seenVersion = 0;
    Vec3 m_eye{}, m_ahead{0, 0, -1};
    bool m_flat = false;

    bool m_wire = true, m_xray = false;
    Vec2 m_mouse, m_pressed;
    bool m_box = false, m_moved = false, m_pulls = false;
    u8 m_modifiers = 0;
    Gizmo m_gizmo;
    ToolSettings m_shape = ToolSettings::of(ModelTool::Shape);
    u32 m_slot = 0; // the material that is shown
    f64 m_lastClick = -1.0, m_time = 0.0;
    Vec2 m_lastClickAt;

    // The window for texture coordinates
    Array<u32> m_uvCorners;
    u32 m_uvVersion = 0;
    Vec2 m_uvMiddle{0.5f, 0.5f};
    f32 m_uvScale = 1.1f; // what the window shows across
    enum class UvHold : u8 { Nothing, Move, Turn, Scale, Box };
    UvHold m_uvHold = UvHold::Nothing;
    Vec2 m_uvStart, m_uvLast, m_uvPan;
    Vec2 m_uvAround; // what turns and grows stays around this
    bool m_uvPans = false;
    u64 m_uvMerge = 1;
    ui::ImageId m_uvImage = 0;
    rhi::TextureView* m_uvView = nullptr;
    rhi::Texture* m_uvTexture = nullptr;
    u32 m_uvLayer = 0;
};

} // namespace nt::editor
