#pragma once

// The terrain maker: a TerrainWork on a stage, with brushes in the hand and the windows for it.

#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/TerrainWork.h>

namespace nt::editor {

String newTerrain(); // flat land, as a file

enum class TerrainMode : u8 { Land, Shape, Ground, Plants, Paths };

class TerrainEditor final : public AssetEditor {
public:
    using AssetEditor::AssetEditor;
    ~TerrainEditor() override;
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
    bool key(platform::Key key, u8 modifiers) override;
    bool press(Vec2 mouse, u8 modifiers) override;
    void drag(Vec2 mouse, u8 modifiers) override;
    void release(Vec2 mouse, u8 modifiers) override;
    void cancel() override;
    void hover(Vec2 mouse) override { m_mouse = mouse, m_seesMouse = true; }
    Aabb bounds() const override;
    bool wantsGrid() const override { return false; }
    void seal() override;

    TerrainWork work;
    TerrainMode mode = TerrainMode::Land;
    TerrainBrush brush; // its tool is that for Shape
    u32 layer = 0, plant = 0;
    static constexpr u32 kNone = 0xFFFFFFFFu;
    u32 selectedPath = kNone, selectedPoint = kNone;

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    bool writeOthers(String* error) override { return work.writeOthers(error); }
    void saved() override { work.history().markSaved(); }

private:
    void clampSelection();
    void loadAssets();
    void showGround();
    void drawBrush();
    void drawPaths();
    bool brushes() const { return mode == TerrainMode::Shape || mode == TerrainMode::Ground || mode == TerrainMode::Plants; }
    Vec3 pointPlace(const terrain::TerrainPath& path, u32 point) const; // in the world, on the ground
    bool pointAt(Vec2 mouse, u32& path, u32& point) const;
    bool lineAt(Vec2 mouse, u32& path, u32& after) const; // `after`: the point before that place
    void setPoint(Vec3 place);
    void removePoint();

    void landPanel(ui::Context& ui);
    void recipePanel(ui::Context& ui);
    void sizePanel(ui::Context& ui);
    void heightmapPanel(ui::Context& ui);
    void brushSettings(ui::Context& ui);
    void shapePanel(ui::Context& ui);
    void groundPanel(ui::Context& ui);
    void plantsPanel(ui::Context& ui);
    void pathsPanel(ui::Context& ui);
    // A file of the project, written as "@Textures/Grass.png"
    bool pickFile(ui::Context& ui, StringView label, String& reference, StringView endings);
    bool pickLayer(ui::Context& ui, StringView label, i32& layer, StringView none);
    void readStamp();

    ecs::Entity m_entity;
    u32 m_seenLook = kNone, m_seenDetails = kNone;
    u64 m_seenTextures = 0;
    f64 m_time = 0.0, m_detailsAt = -1.0;
    Array<String> m_layerFiles, m_plantFiles, m_pathFiles; // what the handles of the ground are for

    Vec2 m_mouse, m_pressed;
    u8 m_modifiers = 0;
    bool m_seesMouse = false, m_onGround = false;
    Vec3 m_hit; // the ground below the mouse
    bool m_dragsPoint = false, m_moved = false;
    u32 m_drags = 0;

    // In the windows
    bool m_keep = true, m_stretch = false, m_withPaths = false;
    u32 m_noise = 0, m_format = 0;
    i32 m_samples = 0;
    f32 m_size = 0.0f;
    String m_picture, m_stampFile;
    f32 m_pictureLowest = 0.0f, m_pictureHighest = 100.0f;
};

} // namespace nt::editor
