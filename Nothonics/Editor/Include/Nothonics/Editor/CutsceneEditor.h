#pragma once

// The timeline editor for .cutscene files: a scene of the game with its actors, and beneath it what happens when. Actors are
// moved with the handles, which makes keys at the moment that is shown.

#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Editor/Timeline.h>
#include <Nothonics/Runtime/CutsceneFile.h>

namespace nt::editor {

String newCutscene();

class CutsceneEditor final : public AssetEditor {
public:
    using File = runtime::CutsceneFile;
    // What a row of the strip of time is about
    enum class Track : u8 { Camera, Subtitles, Sounds, Events, Actor, Position, Rotation, Scale, Clips, Property, None };
    struct Pick {
        Track track = Track::None;
        u32 actor = 0, property = 0;
        u32 item = Timeline::kNone; // a key, a shot
        bool sameRow(const Pick& p) const { return track == p.track && (track < Track::Actor || actor == p.actor) && (track != Track::Property || property == p.property); }
        bool ofActor() const { return track >= Track::Actor && track <= Track::Property; }
    };

    using AssetEditor::AssetEditor;
    ~CutsceneEditor() override;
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
    render::Camera eye() const override;
    bool wantsGrid() const override { return m_level.isNull(); }
    bool hasTimeline() const override { return true; }
    void seal() override { m_history.seal(); }

    const File& cutscene() const { return m_history.now(); }
    void change(const File& next, StringView label, u64 merge = 0);
    f32 duration() const { return m_data.scene ? m_data.scene->duration() : 0.0f; }
    void showAt(f32 seconds); // and stands still
    String shownScene() const; // empty: none

    const Pick& picked() const { return m_pick; }
    void pick(const Pick& what) { m_pick = what; }
    // The entity that plays an actor; null: the scene has none with this name
    ecs::Entity entityOf(u32 actor) const;
    const Array<String>& names() const { return m_names; } // of the entities in the scene
    u32 addActor(StringView name);                         // its number; the one that is there already
    void removeActor(u32 actor);                           // also from the shots and sounds
    void renameActor(u32 actor, StringView name);
    // Something new on a row, at a time
    void add(const Pick& row, f32 at);
    void removePicked();
    // Keys for how the picked actor is now
    void keyPlace(bool position, bool rotation, bool scale);
    void keyFromView(); // of a camera: as one looks at the scene now
    bool addProperty(u32 actor, StringView component, StringView member); // "Light", "intensity"

    // A member with numbers that a cutscene can change
    struct Member {
        String component, member;
        u32 parts = 1;
        bool color = false, angles = false, flag = false;
        Vec4 value{}; // now
    };
    void membersOf(ecs::Entity entity, Array<Member>& members) const;

    Timeline timeline;
    bool playing = false, again = false, sounds = true;
    bool through = false; // the camera of the cutscene
    f32 speed = 1.0f;

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    void saved() override { m_history.markSaved(); }

private:
    struct State : File {
        State() = default;
        explicit State(const File& file) : File(file) {}
        u64 bytes() const;
    };
    struct Row {
        Pick pick;
        String label;
        Array<TimelineItem> items;
        bool dim = false;
    };
    // An entity that is moved, and how the scene has it
    struct Cast {
        ecs::Entity entity;
        Transform own;
    };
    File::Keys* keysOf(File& file, const Pick& pick) const;
    const File::Keys* keysOf(const Pick& pick) const { return keysOf(const_cast<File&>(cutscene()), pick); }
    void changed();     // also by undo
    void loadScene();   // makes the entities anew
    void findCast();    // when they are there
    void loadAssets();
    f32 lengthOf(u32 actor, u32 clip) const;
    f32 lengthOfSound(u32 sound) const;
    void buildRows(Array<Row>& rows) const;
    void moveItem(const TimelineAction& action);
    void playSounds(f32 from, f32 to);
    void stopSounds();
    Transform placeOf(ecs::Entity entity) const; // in the world, as it is seen
    Transform pivot() const;
    bool hasHandle() const; // the gizmo is there
    Vec3 nearAngles(Vec3 degrees, const File::Actor& actor) const;
    void setKeys(const Transform& place, bool position, bool rotation, bool scale, StringView label, u64 merge);

    bool actorField(ui::Context& ui, StringView label, u32& actor, StringView nobody, bool cameras) const;
    void actorList(ui::Context& ui);
    void actorPanel(ui::Context& ui);
    void keyPanel(ui::Context& ui);
    void itemPanel(ui::Context& ui);

    History<State> m_history;
    Pick m_pick;
    u32 m_version = 1, m_seenVersion = 0;

    // On the stage
    asset::AssetHandle<runtime::SceneData> m_scene;
    ecs::Entity m_level, m_root; // the entity with the scene, and what it has made
    ecs::Entity m_origin;        // that keys are relative to: the one with this cutscene
    ecs::Entity m_player, m_camera;
    Transform m_cameraPlace;
    f32 m_cameraFov = 1.0471976f;
    bool m_fresh = true;
    Array<Cast> m_cast;
    Array<ecs::Entity> m_entities; // per actor
    Array<String> m_names;
    Array<String> m_cameras; // those of them that are cameras
    runtime::CutsceneData m_data;
    u64 m_seenAssets = 0;
    f32 m_time = 0.0f;
    Array<audio::VoiceId> m_voices;

    Gizmo m_gizmo;
    Transform m_start;
    File m_before; // when the handle was taken
    Vec2 m_mouse, m_pressed;
};

} // namespace nt::editor
