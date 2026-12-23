#pragma once

// The editor for particle effects: the effect plays on the stage, its emitters are on a strip of time, and their values and
// curves beside it. After each change the effect is computed anew up to the moment that is shown, so that one sees what it
// does to that.

#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Editor/Timeline.h>

namespace nt::editor {

String newEffect(); // a small fire

enum class StageLight : u8 { Day, Evening, Night };

// Effects to begin with
struct EffectTemplate {
    const char* name;
    void (*make)(render::EffectFile& effect);
};
Span<const EffectTemplate> effectTemplates();

class EffectEditor final : public AssetEditor {
public:
    using AssetEditor::AssetEditor;
    ~EffectEditor() override;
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
    void windows(ui::Context& ui) override;
    bool key(platform::Key key, u8 modifiers) override;
    bool press(Vec2 mouse, u8 modifiers) override;
    void drag(Vec2 mouse, u8 modifiers) override;
    void release(Vec2 mouse, u8 modifiers) override;
    void cancel() override;
    void hover(Vec2 mouse) override { m_mouse = mouse; }
    Aabb bounds() const override;
    bool hasTimeline() const override { return true; }
    void seal() override { m_history.seal(); }

    const render::EffectFile& effect() const { return m_history.now(); }
    void change(const render::EffectFile& next, StringView label, u64 merge = 0);
    u32 selected() const { return m_selected; } // an emitter
    void select(u32 emitter);
    void addEmitter(bool copy = false); // after the selected one
    void removeEmitter();
    // Seconds from the start until the last emitter ends, and until its last particles are gone
    f32 total() const;
    f32 length() const;
    void showAt(f32 seconds); // and stands still
    u32 particleCount() const;

    Timeline timeline;
    bool playing = true, again = true; // when it is over
    f32 speed = 1.0f;
    bool alone = false;  // only the selected emitter is seen
    bool moves = false;  // the effect goes in a circle, for trails and smoke
    bool shape = true; // where the particles of the selected emitter begin
    StageLight light = StageLight::Evening;

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    void saved() override { m_history.markSaved(); }

private:
    struct State : render::EffectFile {
        State() = default;
        explicit State(const render::EffectFile& file) : render::EffectFile(file) {}
        u64 bytes() const { return sizeof(State) + emitters.size() * sizeof(Emitter); }
    };
    void loadAssets();
    void replay(f32 seconds);
    Mat4 placeAt(f32 seconds) const;
    void drawShape();
    void placeSun();
    void addBurst(u32 emitter, f32 at);

    void emitterList(ui::Context& ui);
    void whenPanel(ui::Context& ui, render::EffectEmitter& e, bool& changed);
    void startPanel(ui::Context& ui, render::EffectEmitter& e, bool& changed);
    void lifePanel(ui::Context& ui, render::EffectEmitter& e, bool& changed);
    void lookPanel(ui::Context& ui, render::EffectFile::Emitter& emitter, bool& changed);
    void hitPanel(ui::Context& ui, render::EffectEmitter& e, bool& changed);
    void subPanel(ui::Context& ui, render::EffectFile& next, bool& changed);

    History<State> m_history;
    u32 m_version = 1, m_seenVersion = 0;
    u32 m_selected = 0;
    u32 m_sizeKey = 0, m_colorKey = 0, m_dragKey = 0;

    // On the stage
    ecs::Entity m_floor;
    render::MaterialId m_floorMaterial = render::kInvalidId;
    runtime::EffectData m_data;
    u64 m_seenAssets = 0;
    render::EffectId m_id = render::kInvalidEffect;
    f32 m_time = 0.0f; // since the start, also over several rounds
    f32 m_over = 0.0f; // seconds since it was over
    u32 m_seenLooks = 0;
    Gizmo m_gizmo;
    Vec2 m_mouse;
    Vec3 m_offset{};
};

} // namespace nt::editor
