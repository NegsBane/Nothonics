#pragma once

// The editor for materials: one on a thing on the stage, with its values beside it.

#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Runtime/MaterialFile.h>

namespace nt::editor {

String newMaterial(); // a gray one, as a file

// What a material is shown on
enum class MaterialShape : u8 { Sphere, Box, Cylinder, Torus, Plane, Model };

class MaterialEditor final : public AssetEditor {
public:
    using AssetEditor::AssetEditor;
    ~MaterialEditor() override;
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
    Aabb bounds() const override;
    bool wantsGrid() const override { return false; }
    void seal() override { m_history.seal(); }

    const runtime::MaterialFile& material() const { return m_history.now(); }
    void change(const runtime::MaterialFile& next, StringView label, u64 merge = 0);
    // A .shader for this material, and the .slang beside it, for the author to go on with
    bool makeShader(String* error = nullptr);
    // Pictures beside that of the color whose names say what they are: "Wall_normal.png" beside "Wall.png". False: none
    bool findPictures(runtime::MaterialFile& found) const;
    void showOn(MaterialShape shape, StringView model = {});
    MaterialShape shape() const { return m_shape; }
    render::MaterialId shown() const { return m_id; } // in the scene of the stage

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    void saved() override { m_history.markSaved(); }

private:
    struct State : runtime::MaterialFile {
        State() = default;
        explicit State(const runtime::MaterialFile& file) : runtime::MaterialFile(file) {}
        u64 bytes() const { return sizeof(State) + 256; }
    };
    void loadAssets();
    void giveTo(ecs::Entity entity);
    void makeThing();
    void placeSun();

    void surfacePanel(ui::Context& ui, runtime::MaterialFile& next, bool& changed);
    void lookPanel(ui::Context& ui, runtime::MaterialFile& next, bool& changed);
    void shaderPanel(ui::Context& ui, runtime::MaterialFile& next, bool& changed);
    void stagePanel(ui::Context& ui);

    History<State> m_history;
    u32 m_version = 1, m_seenVersion = 0;

    // On the stage
    ecs::Entity m_entity, m_floor;
    render::MaterialId m_id = render::kInvalidId;
    u64 m_seenAssets = 0;
    asset::AssetHandle<runtime::ColorTexture> m_baseColor, m_emissive, m_colors[2];
    asset::AssetHandle<runtime::DataTexture> m_normal, m_metalRough, m_tufts, m_data[2];
    asset::AssetHandle<runtime::ShaderAsset> m_shader;
    asset::AssetHandle<runtime::Model> m_modelAsset;
    String m_inputsOf, m_code; // the shader that they are from, and its source
    u32 m_inputsVersion = 0;
    runtime::ShaderInputs m_inputs;
    MaterialShape m_shape = MaterialShape::Sphere;
    String m_model;
    bool m_hasFloor = true, m_turnsLight = false;
    f32 m_sunYaw = -20.0f, m_sunHeight = 43.0f; // degrees
    Vec2 m_mouse;
};

} // namespace nt::editor
