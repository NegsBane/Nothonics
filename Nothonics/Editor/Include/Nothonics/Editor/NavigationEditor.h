#pragma once

// The editor for .navmesh files: finds where characters can walk in a scene or a model, and shows it. Zones give the ground
// in them another area, links lead over what cannot be walked, and ways can be tried out.

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/History.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Navigation/NavMeshFile.h>
#include <Nothonics/Navigation/PathFinder.h>

namespace nt::editor {

String newNavigation();

class NavigationEditor final : public AssetEditor {
public:
    using Source = navigation::NavMeshSource;
    enum class Tool : u8 { Select, Way, Link };
    enum class Kind : u8 { None, From, To, Zone }; // the ends of links, and boxes
    struct Pick {
        Kind kind = Kind::None;
        u32 index = 0;
    };

    using AssetEditor::AssetEditor;
    ~NavigationEditor() override;
    void dispose() override;

    bool modified() const override { return m_history.modified() || m_groundChanged; }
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
    void hover(Vec2 mouse) override { m_mouse = mouse; }
    Aabb bounds() const override;
    bool wantsGrid() const override { return false; }
    void seal() override { m_history.seal(); }

    const Source& source() const { return m_history.now(); }
    void change(const Source& next, StringView label, u64 merge = 0);
    bool working() const { return static_cast<bool>(m_job) || m_wanted; } // the ground is being found
    const navigation::NavMesh& ground() const { return m_ground; }  // as it was found last
    const navigation::NavPath& way() const { return m_way; }        // that was tried
    u32 parts() const { return m_parts; }                           // of the ground that no way connects

    const Pick& picked() const { return m_pick; }
    void pick(const Pick& what) { m_pick = what; }
    void tryWay(Vec3 from, Vec3 to);
    void addLink(Vec3 from, Vec3 to);
    void addZone(Vec3 center);
    void addArea(StringView name);
    void renameArea(u32 area, StringView name);
    void removeArea(u32 area); // what had it, has the first one
    void removePicked();
    bool groundAt(Vec2 mouse, Vec3& place) const; // where one can walk

    Tool tool = Tool::Select;
    bool showParts = false; // each in a color of its own

protected:
    bool read(Span<const u8> file, String* error) override;
    bool write(Array<u8>& file, String* error) override;
    bool writeOthers(String* error) override;
    void saved() override;

private:
    struct State : Source {
        State() = default;
        explicit State(const Source& from) : Source(from) {}
        u64 bytes() const { return sizeof(State) + (areas.size() + links.size() + zones.size()) * sizeof(Zone); }
    };
    // The ground is found by a job, with a copy of all it needs.
    struct Work {
        Source source;
        navigation::NavGeometry level; // of a scene
        String folder;
        navigation::NavMesh ground;
        String error;
        bool good = false;
        f32 seconds = 0.0f;
        jobs::Counter counter;
        static void run(void* data);
    };
    bool ofScene() const { return !source().scene.empty(); }
    String groundFile() const; // "Levels/_Hall.navmesh"
    void changed();            // also by undo
    void loadLevel();
    u64 lookOfLevel() const; // changes when something solid does
    void begin();
    void finish();
    void applyGround(); // with the areas and links of now
    void findParts();
    void draw();
    bool hasHandle() const;
    Transform pivot() const;
    void moveTo(const Transform& place);
    ui::Color colorOf(u32 polygon) const;

    bool areaField(ui::Context& ui, String& area) const;
    void groundPanel(ui::Context& ui);
    void areaPanel(ui::Context& ui);
    void zonePanel(ui::Context& ui);
    void linkPanel(ui::Context& ui);

    History<State> m_history;
    Pick m_pick;
    u32 m_version = 1, m_seenVersion = 0;
    String m_groundKey; // of what the ground depends on, as it was last looked for

    asset::AssetHandle<runtime::SceneData> m_scene;
    asset::AssetHandle<runtime::Model> m_model;
    ecs::Entity m_level;
    u32 m_modelVersion = 0;
    u64 m_look = 0;
    bool m_wanted = false, m_fresh = true;
    f64 m_calm = 0.0; // since the last change, in seconds

    UniquePtr<Work> m_job;
    navigation::NavMesh m_ground;
    Array<u8> m_encoded, m_savedGround; // for the file beside this one
    bool m_groundChanged = false;
    String m_error;
    f32 m_seconds = 0.0f, m_area = 0.0f;
    u32 m_parts = 0, m_lostLinks = 0;
    Array<u32> m_partOf; // of each polygon
    UniquePtr<navigation::NavWorld> m_world;
    navigation::PathFinder m_finder;
    navigation::NavPath m_way;
    Vec3 m_from{}, m_to{};       // of that way
    Vec3 m_begins{}, m_ends{};   // of what is drawn now
    bool m_tries = false, m_draws = false;

    Gizmo m_gizmo;
    Transform m_start;
    Source m_before; // when the handle was taken
    Vec2 m_mouse;
};

} // namespace nt::editor
