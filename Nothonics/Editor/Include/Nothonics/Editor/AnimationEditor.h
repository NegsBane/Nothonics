#pragma once

// A look at the animations of a model, and the editor for .clip files: a model that moves, its skeleton, and the events of
// the clip on a strip of time.

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Animation/Blend.h>
#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Editor/Timeline.h>

namespace nt::editor {

String newClip(); // for a model that is yet to be chosen

class AnimationEditor final : public AssetEditor {
public:
    using AssetEditor::AssetEditor;
    ~AnimationEditor() override;
    void dispose() override;

    bool modified() const override { return m_history.modified(); }
    void undo() override { m_history.undo(); }
    void redo() override { m_history.redo(); }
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
    Aabb bounds() const override;
    bool hasTimeline() const override { return true; }
    void seal() override { m_history.seal(); }

    // The file, or for a model what a clip of it would be: that is not saved
    const animation::ClipText& clip() const { return m_history.now(); }
    void change(const animation::ClipText& next, StringView label, u64 merge = 0);
    bool ofModel() const { return m_ofModel; } // a model rather than a .clip
    // Writes the animation that is shown as a .clip beside the model. Empty: it could not be written
    String makeClip();
    f32 duration() const { return m_duration; } // 0: nothing is there yet

    Timeline timeline;
    bool playing = true;
    f32 speed = 1.0f;
    String other;       // an animation that is mixed in
    f32 share = 0.5f;   // how much of it
    bool inPlace = false, showSkeleton = false;
    u32 joint = animation::kNoJoint; // selected

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    void saved() override { m_history.markSaved(); }

private:
    struct State : animation::ClipText {
        State() = default;
        explicit State(const animation::ClipText& text) : animation::ClipText(text) {}
        u64 bytes() const { return sizeof(State) + events.size() * sizeof(animation::ClipEvent); }
    };
    // What the model plays, with another animation mixed in
    struct Mixed final : animation::Clip {
        const animation::Clip* first = nullptr;
        const animation::Clip* second = nullptr;
        f32 share = 0.0f;
        bool inPlace = false;
        void sample(f32 time, const animation::Skeleton& skeleton, animation::Pose& out) const override;
        Transform sampleJoint(u32 joint, f32 time, const animation::Skeleton& skeleton) const override;
    };
    struct Player {
        ecs::Entity entity;
        UniquePtr<Mixed> clip;
    };
    const runtime::Model* model() const { return m_model.get(); }
    void findPlayers(ecs::Entity entity);
    void drawSkeleton();
    void eventPanel(ui::Context& ui);
    void addEvent(f32 at);

    History<State> m_history;
    bool m_ofModel = false;
    Array<u8> m_file; // of a model: never changed
    ecs::Entity m_entity;
    asset::AssetHandle<runtime::Model> m_model;
    u32 m_modelVersion = 0;
    Array<Player> m_players;
    f32 m_duration = 0.0f, m_before = 0.0f;
    String m_shown; // the animation that is played
    bool m_fresh = true;
    struct Joint {
        Vec3 at;
        Name name;
    };
    Array<Joint> m_joints;
    f64 m_flash = 0.0; // seconds that a passed event is still shown
    String m_passed;
    Vec2 m_mouse, m_pressed;
};

} // namespace nt::editor
