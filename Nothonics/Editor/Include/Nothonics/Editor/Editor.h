#pragma once

// The editor for scenes: a program around a Workspace.
//
//   NtEditor <asset folder> [Levels/First.scene]        // knows the engine's components
//   nt_add_game(MyGame ... EDITOR)                      // makes MyGameEditor, which knows those of the game and plays it
//
// It is a runtime::Game itself, on an engine that only shows (EngineDesc::editing). Docs/Editor.md is for those who use it.

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/Gizmo.h>
#include <Nothonics/Editor/Panels.h>
#include <Nothonics/Editor/PlaySession.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/Runtime/Project.h>
#include <Nothonics/UI/Panels.h>

namespace nt::editor {

struct EditorDesc {
    String title = "Nothonics";
    String folder; // of the assets
    String scene;  // to open; empty: the last one, or a new one
    GameMaker game;
    runtime::EngineDesc gameEngine; // for playing
    bool remember = true; // the arrangement of the windows and such, in the user's folder; false: for tests
};

// Cooks the assets on a thread, then starts this program with them as the player's.
class CookAndLaunch {
public:
    ~CookAndLaunch();
    void start(StringView folder);
    bool running() const { return m_running; }
    void update(Workspace& work); // starts the program when it is done, and says how it went
    const String& package() const { return m_package; }
    bool launches = true; // false: only cooks

private:
    platform::Thread m_thread;
    bool m_running = false;
    Atomic<bool> m_done{false};
    String m_folder, m_package, m_result;
    bool m_good = false;
};

class Editor final : public runtime::Game {
public:
    explicit Editor(EditorDesc desc) : m_desc(move(desc)) {}
    ~Editor() override;

    void onTypes(runtime::ComponentTypes& types) override;
    bool onStart(runtime::Engine& engine) override;
    void onEvent(runtime::Engine& engine, const platform::Event& event) override;
    void onUpdate(runtime::Engine& engine, f64 deltaSeconds) override;
    void onUi(runtime::Engine& engine, ui::Context& ui) override;
    void onPrepare(runtime::Engine& engine, rhi::CommandList* commands) override;
    void onStop(runtime::Engine& engine) override;
    bool onClose(runtime::Engine& engine) override;

    Workspace& work() { return *m_work; }
    PlaySession& play() { return m_play; }
    CookAndLaunch& cooking() { return m_cook; }
    const String& folder() const { return m_desc.folder; }
    const Viewport& viewport(u32 index) const { return m_views[index]; }
    void setViewCount(u32 count); // 1, 2 or 4
    void setMode(GizmoMode mode) { m_tools.mode = mode; }
    // Editors for other files than scenes, in tabs beside it
    bool openAsset(StringView path);
    AssetEditor* shownAsset() const { return m_shown < m_assetEditors.size() ? m_assetEditors[m_shown] : nullptr; } // null: the scene
    void showScene() { showAsset(kScene); }
    Stage& stage() { return m_stage; }
    void startPlaying();
    void startCooking();
    void stopPlaying();

private:
    enum class Next : u8 { Nothing, New, Open, Quit, CloseAsset }; // after the question about changes that are not saved
    enum class Hold : u8 { Nothing, Look, Orbit, Pan, Zoom, Gizmo, Box, Asset };

    void menuBar(ui::Context& ui);
    void toolBar(ui::Context& ui);
    void tabBar(ui::Context& ui);
    void statusBar(ui::Context& ui, f32 top);
    void dialogs(ui::Context& ui);
    void projectPanel(ui::Context& ui);
    void historyPanel(ui::Context& ui);
    void createMenu(ui::Context& ui);
    void layOutViews(const ui::Rect& area);
    void drawIcons(ui::DrawList& list, const Viewport& view);
    void drawHelpers(); // lines in the scene: the grid, colliders, lights
    void updateViews(f64 deltaSeconds);

    bool shortcut(platform::Key key, u8 modifiers);
    void sceneEvent(const platform::Event& event);
    void click(Vec2 mouse, bool add);
    void selectBox(Vec2 from, Vec2 to, bool add);
    NodeId iconAt(const Viewport& view, Vec2 mouse) const;
    bool hasIcon(NodeId node, u32& letter) const;
    Vec3 dropPlace(const Viewport& view, Vec2 mouse, NodeId* on = nullptr);
    Vec3 placeAhead(); // where new things appear
    void moveSelection(Vec2 mouse);
    void endHold();
    void focusSelection();
    void copySelection();
    void ask(Next next, StringView path = {});
    void go(Next next, StringView path);
    void openFile(StringView path);
    void save(bool as = false);
    void newWindowPlaces(ui::Context& ui);
    void loadSettings(ui::Context& ui);
    void saveSettings();
    String settingsPath() const;
    Transform gizmoPivot() const;
    Viewport* viewAt(Vec2 mouse);
    Viewport& activeView() { return shownAsset() ? shownAsset()->view : m_views[m_active]; }

    void showAsset(u32 index);
    void closeAsset(StringView path);
    void saveAsset(AssetEditor& asset);
    bool modified(Next next, StringView path) const; // is there something that would be lost?
    void undo();
    void redo();

    EditorDesc m_desc;
    runtime::Engine* m_engine = nullptr;
    platform::Window* m_window = nullptr;
    UniquePtr<Workspace> m_work;
    platform::FileWatcher m_watcher;
    bool m_filesChanged = false;

    // Views
    static constexpr u32 kViews = 4;
    Viewport m_views[kViews];
    Entity m_cameras[kViews];
    u32 m_viewCount = 1, m_active = 0;
    ui::Rect m_area; // the middle, for the views or the game
    bool m_icons = true;

    // The mouse in the scene
    Hold m_hold = Hold::Nothing;
    platform::MouseButton m_holdButton = platform::MouseButton::Left;
    Vec2 m_mouse, m_pressed;
    bool m_moved = false;
    bool m_keys[6] = {}; // W A S D E Q
    bool m_shift = false;
    Gizmo m_gizmo;
    EditTools m_tools;
    Array<Workspace::Moved> m_start;
    u64 m_dragNumber = 1;

    // Panels
    ObjectsPanel m_objects;
    InspectorPanel m_inspector;
    AssetsPanel m_assets;
    ui::Console m_console;
    ui::ProfilerPanel m_profiler;
    bool m_showProject = false, m_showHistory = false;
    runtime::ProjectSettings m_project;
    String m_savedProject;
    bool m_openContext = false;

    // Other editors
    static constexpr u32 kScene = 0xFFFFFFFFu;
    Stage m_stage;
    ui::ImageId m_stageImage = 0;
    Array<AssetEditor*> m_assetEditors;
    u32 m_shown = kScene;
    u32 m_seenSelection = 0; // Workspace::selectionVersion
    const NewFile* m_newFile = nullptr;
    String m_newName;
    bool m_askNew = false;

    // Dialogs
    Next m_next = Next::Nothing;
    String m_nextPath, m_saveAs, m_dialogError;
    bool m_askSave = false, m_askChanges = false, m_askOpen = false;
    String m_openFilter;

    PlaySession m_play;
    ui::ImageId m_playImage = 0;
    bool m_playFocus = false; // the keys are for the game
    CookAndLaunch m_cook;

    String m_layout;
    f64 m_sinceSettings = 0.0;
};

// The whole program. `--play=<package>` starts the game from its cooked assets, as players get it. For tests: --frames=<count>
// and --hidden.
int runEditor(const EditorDesc& desc, const CommandLine& arguments);

} // namespace nt::editor
