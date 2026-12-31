#pragma once

// A running game: the world and everything that acts on it, started, stepped and stopped in the right order.
//
//   Engine engine;
//   engine.initialize(device);              // null: headless
//   engine.fixedSystems.add({"steer", &steer});
//   each frame: engine.handleEvent(...); engine.update(dt); engine.render(commands, target, state);
//
// A frame:
//   1. input, then assets that have arrived
//      then realTimers and states
//   2. fixed steps, as many as time has passed for: timers, scripts, fixedSystems, navigation, physics, physicsSystems
//   3. scripts, frameSystems
//   4. cutscenes, animation
//   5. world transforms, with bodies between their last two steps
//   6. lateSystems, for what follows others: cameras. It reads WorldTransforms; what it moves is updated again.
//   7. sound
//   8. render: the scene, then sprites, then the user interface
// The user interface (ui()) takes widgets from frameSystems on until render() or the next event.
//
// See Game.h for a whole application, and Components.h for what to put into the world.

#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Gameplay/FixedTimestep.h>
#include <Nothonics/Gameplay/GameStates.h>
#include <Nothonics/Gameplay/Localization.h>
#include <Nothonics/Gameplay/Timers.h>
#include <Nothonics/Input/InputSystem.h>
#include <Nothonics/Navigation/NavDebug.h>
#include <Nothonics/Render/ColorFilter.h>
#include <Nothonics/Render/DebugDraw.h>
#include <Nothonics/Render/Skinning.h>
#include <Nothonics/Render/WorldPanels.h>
#include <Nothonics/Runtime/Breakable.h>
#include <Nothonics/Runtime/Components.h>
#include <Nothonics/Runtime/Cutscene.h>
#include <Nothonics/Runtime/Driving.h>
#include <Nothonics/Runtime/Levels.h>
#include <Nothonics/Runtime/Overlay.h>
#include <Nothonics/Runtime/Sailing.h>
#include <Nothonics/Runtime/SceneFile.h>
#include <Nothonics/Runtime/Scripts.h>
#include <Nothonics/Runtime/Shots.h>
#include <Nothonics/Runtime/Smashing.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/Subtitles.h>
#include <Nothonics/UI/UiRenderer.h>

namespace nt::runtime {

class Engine;

struct EngineDesc {
    f64 fixedStep = 1.0 / 60.0;
    u32 maxStepsPerFrame = 8; // after a stall the game slows down rather than catching up
    // The same when the steps themselves take long: no more in a frame than fit into this time, so that a slow computer
    // shows a slow game and not two pictures a second. 0: no limit. Headless engines have none.
    f64 maxStepTimePerFrame = 0.04;
    f32 maxOriginDistance = 0.0f; // m: when the camera is farther from the origin, the world shifts (see shiftOrigin). 0: never
    physics::WorldDesc physics;
    physics::World2DDesc physics2D;
    navigation::NavWorldDesc navigation;
    navigation::CrowdDesc crowd;
    render::RendererDesc renderer;
    render::Scene::Desc scene;
    render::SkinningSystem::Desc skinning;
    u32 maxParticles = 1u << 18;
    u32 maxSprites = 1u << 16;
    asset::AssetManagerDesc assets;
    audio::AudioSystemDesc audio; // headless ones never open a device
    bool ui = true; // false: the program draws its own, or none
    // For editors: the world only shows itself. No time passes, no scripts run, no entity makes a sound, UiScreens are not
    // there, only cameras with EditorCamera draw, and Cutscene components rest. A CutscenePlayer shows the moment that it is at.
    bool editing = false;
};

// A place in a world of any size, in meters: 0.1 mm exact at the distance of the moon.
struct WorldPosition {
    f64 x = 0.0, y = 0.0, z = 0.0;
};

// Resources of the world, for systems.
struct GameTime {
    f64 delta = 0.0;         // of this frame, scaled; 0 while paused
    f64 realDelta = 0.0;     // of this frame, for menus
    f64 fixedStep = 0.0;
    f64 elapsed = 0.0;       // scaled
    f64 simulated = 0.0;     // fixedStep times fixedSteps
    u64 frame = 0;
    u64 fixedSteps = 0;
};
struct EngineResource {
    Engine* engine = nullptr;
};

class Engine {
public:
    Engine();
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // The device must outlive the engine. Null: headless, everything but rendering.
    Result<void> initialize(rhi::Device* device, const EngineDesc& desc = {});
    // Destroys the entities and stops everything, last started first.
    void shutdown();
    bool headless() const { return m_device == nullptr; }
    bool editing() const { return m_editing; }
    void setEditing(bool editing) { m_editing = editing; } // instead of EngineDesc::editing

    // --- Frames -------------------------------------------------------------------------------------------------
    // True if it was for the user interface: the game's input does not get it.
    bool handleEvent(const platform::Event& event);
    void update(f64 deltaSeconds);
    // Once per frame after update(), outside a pass. The target is in `state` before and after.
    void render(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state = rhi::ResourceState::ColorAttachment);

    // --- Systems of the game (see above for when they run) ---------------------------------------------------------
    // CollisionEvents are for physicsSystems, which see those of the step at once, or for frameSystems.
    ecs::Schedule fixedSystems, physicsSystems, frameSystems, lateSystems;

    // --- Time ------------------------------------------------------------------------------------------------------
    // While paused, frameSystems and lateSystems still run, with a delta of 0.
    void setPaused(bool paused) { m_paused = paused; }
    bool paused() const { return m_paused; }
    // While paused: the next frame advances by one fixed step.
    void stepOnce() { m_stepOnce = true; }
    void setTimeScale(f64 scale) { m_timeScale = scale > 0.0 ? scale : 0.0; } // 0.5: slow motion
    f64 timeScale() const { return m_timeScale; }
    void setFixedStep(f64 seconds); // instead of EngineDesc::fixedStep
    const GameTime& time() const { return m_time; }
    gameplay::Timers timers;     // in the time of the game, at fixed steps
    gameplay::Timers realTimers; // go on while it is paused
    gameplay::GameStates states; // title, playing, pause; updated each frame, in real time

    // --- Scripts ----------------------------------------------------------------------------------------------------
    // Of the entities with a Script. Functions of the game that they can use: add them before the first one is there.
    Scripts& scripts() { return *m_scripts; }

    // --- Levels and saved games -------------------------------------------------------------------------------------
    Levels& levels() { return *m_levels; }
    // The levels that are there and what has become of the entities with Saved, as a text: for gameplay::SaveGames. Between
    // two updates.
    String saveState(Array<String>* warnings = nullptr);
    // Changes to those levels and entities. Entities with Saved that the game has made since are gone then. False: it is no
    // such text, and nothing happens.
    bool loadState(StringView text, const LevelTransition& transition = {}, String* error = nullptr);

    // --- Languages --------------------------------------------------------------------------------------------------
    // Also what layouts show for "#menu.start", and subtitles.
    const gameplay::Localization& texts() const { return m_texts; }
    // A StringTable: one or more files for each language.
    void addTexts(StringView path);
    void textLanguages(Array<String>& out) const { m_texts.languages(out); } // of the files that are there
    // Empty: the one that the player's system prefers.
    void setLanguage(StringView language);

    // --- Large worlds -----------------------------------------------------------------------------------------------
    // Positions are 32-bit numbers, exact to 1 mm only up to 16 km from the origin, and movement stutters well before.
    // So the origin follows the player: at the start of the next update(), everything moves by -offset, rounded to
    // multiples of 64 m. Nothing is seen, heard or felt of it. OriginShifted tells the game, whose own positions must
    // follow (navigation meshes, camera controllers, saved places).
    void shiftOrigin(Vec3 offset);
    void setMaxOriginDistance(f32 distance) { m_maxOriginDistance = distance; } // instead of EngineDesc::maxOriginDistance
    WorldPosition toWorld(Vec3 position) const;
    Vec3 fromWorld(const WorldPosition& position) const;

    // --- Parts ------------------------------------------------------------------------------------------------------
    ecs::World& world() { return *m_world; }
    input::InputSystem& input() { return m_input; }
    // Loads the types in Assets.h and Loaders.h. Mount a directory or package first.
    asset::AssetManager& assets() { return *m_assets; }
    // What scenes can have (Fields.h). Add the components of the game before the first scene is loaded; also before initialize().
    ComponentTypes& components() { return m_components; }
    physics::World& physics() { return *m_physics; }
    physics::ForceFields& forceFields(); // beside those of ForceZones
    physics::World2D& physics2D() { return *m_physics2D; }
    // Ground, obstacles and links of the entities, and what the game adds. Changes count from the next fixed step on.
    navigation::NavWorld& navigation() { return *m_ground; }
    navigation::Crowd& crowd() { return *m_crowd; }
    // Sources of entities pause with the engine; what is played here does not.
    audio::AudioSystem& audio() { return *m_audio; }
    // Only with EngineDesc::ui; works without a GPU too, unseen. Its size: ui().setScale.
    ui::Context& ui() { return *m_ui; }
    bool hasUi() const { return m_ui.get() != nullptr; }
    // Shows what is said in cutscenes by itself, and what the game adds. Its options are for the settings menu.
    ui::Subtitles& subtitles() { return m_subtitles; }
    // Of a UiPanel, for its widgets: from update() until render(), like ui(). Null before the first update with it.
    ui::Context* uiOf(Entity entity);
    Entity pointedPanel() const; // the UiPanel under the mouse
    // The pointer for UiPanels is the middle of the screen: for games that turn the camera with the mouse.
    bool panelPointerInCenter = false;
    // The cursor and text input as ui() and the panels need them. After render(); runGame does it.
    void updateWindow(platform::Window* window);
    // From the camera of the screen through a pixel. False where none draws.
    bool rayThrough(Vec2 pixel, Ray& ray) const;
    // The other way: where a place is on the screen. False if it is behind the camera.
    bool pixelOf(Vec3 at, Vec2& pixel) const;
    Vec3 screenRight() const; // of that camera, in the world
    // Bars over the heads of those with a HealthBar, and words that rise.
    Overlay& overlay() { return m_overlay; }
    // Blows on things with Smashable.
    Smashing& smashing() { return m_smashing; }
    // Cannonballs, bullets, arrows.
    Shots& shots() { return m_shots; }
    // Foam on the WaterSurfaces for a while.
    void foam(const FoamRing& ring);
    // A ring that grows on water that is no sea: a river, a pond (render::waterSheet).
    void ripple(const WaterRipple& ripple);
    // A sound at a place, with everything else as usual.
    audio::VoiceId playAt(Vec3 at, const audio::Sound& sound, f32 volume = 1.0f, f32 pitch = 1.0f, f32 minDistance = 2.5f);
    // Layers of bodies that nobody sees: they keep others out, but cameras, looks and arrows pass (the rim of a pond).
    u32 unseenLayers = 0;
    // Layers of bodies that a camera which follows somebody passes, because they are seen through where they hide them
    // (MeshRenderer::yields): tents, arches, posts. For everything else they are as solid as others.
    u32 yieldingLayers = 0;
    // For a camera that follows somebody, each frame: where they are, and how many meters around the way to them such things
    // are seen through. 0, and at first: they are not, and stop the camera.
    void seeThrough(Vec3 to, f32 around);
    // What is in the way of a camera, for those in Cameras.h: bodies, Characters and terrain. `ignore`: whom it follows.
    // Cameras that fly are kept out of everything, those that follow somebody only by what stays: loose things
    // may pass, but the walls of a ship around whoever is inside of it (SailingVessel::dry) do not let it out.
    gameplay::CameraHit cameraTouches(Vec3 from, Vec3 to, f32 radius, Entity ignore = {}) const;
    // `ignoreAlso`: others that may stand in between, such as companions.
    f32 cameraBlocked(Vec3 from, Vec3 to, f32 radius, Entity ignore = {}, Span<const Entity> ignoreAlso = {}) const;
    // The nearest place where it touches nothing, after something has moved onto it.
    Vec3 cameraOutside(Vec3 at, f32 radius, Entity ignore = {}) const;
    // Not when headless
    rhi::Device* device() { return m_device; }
    render::Renderer& renderer() { return m_graphics->renderer; }
    render::Scene& scene() { return m_graphics->scene; }
    render::ParticleSystem& particles() { return m_graphics->particles; }
    render::ParticleEffects& effects() { return m_graphics->effects; } // particles bounce off the bodies in physics()
    render::SpriteBatch& sprites() { return m_graphics->sprites; }
    render::DebugDraw& debugDraw() { return m_graphics->debug; }
    ui::UiRenderer& uiRenderer() { return m_graphics->ui; } // for images
    render::ColorFilter& colorFilter() { return m_graphics->filter; } // color-blind modes, over all that render() draws

    // --- From entities to what stands for them ------------------------------------------------------------------------
    // Available after the first fixed step (bodies) or update (the others) with the component; invalid or null before.
    physics::BodyId bodyOf(Entity entity) const;   // also of Characters
    physics::BodyId body2DOf(Entity entity) const;
    physics::JointId jointOf(Entity entity) const;
    physics::CharacterController* characterOf(Entity entity) const;
    physics::Destructible* destructibleOf(Entity entity) const; // of a Breakable
    // Puts pieces back where they were: see physics::Destructible::mend. materials: what they look like from now on; empty: as before.
    u32 mend(Entity breakable, Span<const u32> pieces, Span<const render::MaterialId> materials = {});
    Entity pieceOf(Entity breakable, u32 piece) const; // the entity with BreakablePiece; null while it is whole or when it is gone
    physics::Vehicle* vehicleOf(Entity entity) const; // of a WheeledVehicle, from its second step on
    physics::Vessel* vesselOf(Entity entity) const;   // of a SailingVessel, as soon as it has a body
    Entity entityOf(physics::BodyId body) const;   // for ray casts
    Entity entityOf2D(physics::BodyId body) const;
    navigation::AgentId agentOf(Entity entity) const; // of a NavAgent
    Entity entityOf(navigation::AgentId agent) const;
    Handle navLinkOf(Entity entity) const;            // of a NavConnector
    ui::View* layoutOf(Entity entity) const;          // of a UiLayoutAsset, once it is there
    audio::VoiceId voiceOf(Entity entity) const; // of an AudioSource
    animation::StateMachine* machineOf(Entity entity); // at once
    animation::ActionPlayer* actionsOf(Entity entity); // attacks, gestures: over an Animator or AnimationPlayer. At once
    animation::Face* faceOf(Entity entity);            // of a FaceAnimator, at once
    const animation::Pose* poseOf(Entity entity) const;
    // Where it will be drawn in this frame: bodies and Characters are between their last two steps then. For what is found out
    // before that, such as the feet in a PoseModifier.
    Transform shownTransform(Entity entity) const;
    // How far between the last two fixed steps this frame is, 0 to 1: for what the game itself steps.
    f32 stepFraction() const { return static_cast<f32>(m_timestep.alpha()); }
    // A joint relative to the animated entity.
    Transform jointTransform(Entity entity, u32 joint) const;
    render::InstanceId instanceOf(Entity entity) const;
    Entity modelRootOf(Entity entity) const; // what Model::spawn made for a ModelAsset
    Entity sceneRootOf(Entity entity) const; // the same for a SceneAsset
    render::ViewId viewOf(Entity camera) const;

    LinearColor clearColor{0, 0, 0, 1}; // where no camera draws
    bool drawPhysics = false;           // shows colliders, contacts and joints
    physics::DebugDrawOptions physicsDrawing;
    bool drawNavigation = false;        // shows the ground around the camera, and the ways of the agents
    navigation::NavDrawOptions navigationDrawing;

private:
    struct Graphics {
        render::Renderer renderer;
        render::Scene scene;
        render::SkinningSystem skinning;
        render::ParticleSystem particles;
        render::ParticleEffects effects;
        render::Lighting2D lighting2D;
        render::DebugDraw debug;
        render::SpriteBatch sprites;
        ui::UiRenderer ui;
        render::WorldPanels panels;
        render::ColorFilter filter;
    };
    struct TextFile {
        asset::AssetHandle<gameplay::StringTable> file;
        const gameplay::StringTable* table = nullptr;
        u32 version = 0;
    };
    void updateTexts();
    String translated(StringView text) const; // "#key"
    void fixedStep();
    void applyOriginShift();
    void drawPhysicsLines();
    void drawNavigationLines();
    bool screenCamera(Vec3& position) const; // the first that draws to the screen
    void finishUi();
    void renderUi(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state);

    rhi::Device* m_device = nullptr;
    input::InputSystem m_input;
    UniquePtr<audio::AudioSystem> m_audio;
    UniquePtr<ui::Context> m_ui;
    Vec2 m_screen; // size of the last target
    bool m_uiOpen = false; // between beginFrame and endFrame
    // In the order they are started
    UniquePtr<Graphics> m_graphics;
    UniquePtr<physics::World> m_physics;
    UniquePtr<physics::World2D> m_physics2D;
    UniquePtr<navigation::NavWorld> m_ground;
    UniquePtr<navigation::Crowd> m_crowd;
    UniquePtr<asset::AssetManager> m_assets;
    UniquePtr<ecs::World> m_world;
    UniquePtr<class ModelSync> m_modelSync;
    UniquePtr<class AssetSync> m_assetSync;
    UniquePtr<class SceneSync> m_sceneSync;
    ComponentTypes m_components;
    UniquePtr<class WorldState> m_worldState;
    UniquePtr<Levels> m_levels;
    UniquePtr<Scripts> m_scripts;
    gameplay::Localization m_texts;
    Array<TextFile> m_textFiles;
    bool m_languageChosen = false;
    bool m_seesThrough = false; // seeThrough()
    UniquePtr<class PhysicsSync> m_physicsSync;
    UniquePtr<class NavigationSync> m_navigationSync;
    UniquePtr<class BreakableSync> m_breakableSync;
    UniquePtr<class VehicleSync> m_vehicleSync;
    UniquePtr<class VesselSync> m_vesselSync;
    UniquePtr<class SoftSync> m_softSync;
    UniquePtr<class WaterSync> m_waterSync;
    UniquePtr<class TerrainSync> m_terrainSync;
    UniquePtr<class DetailSync> m_detailSync;
    UniquePtr<class AnimationSync> m_animationSync;
    UniquePtr<class CutsceneSync> m_cutsceneSync;
    UniquePtr<class RenderSync> m_renderSync;
    UniquePtr<class AudioSync> m_audioSync;
    UniquePtr<class PanelSync> m_panelSync;
    UniquePtr<class ScreenSync> m_screenSync;
    ui::Subtitles m_subtitles;
    Overlay m_overlay;
    Smashing m_smashing{*this};
    Shots m_shots{*this};
    ecs::EventCursor<SubtitleEvent> m_spoken;
    ecs::EventCursor<CutsceneEvent> m_cutsceneEvents;

    gameplay::FixedTimestep m_timestep{1.0 / 60.0};
    GameTime m_time;
    WorldPosition m_origin;
    Vec3 m_originShift{}; // to do
    f32 m_maxOriginDistance = 0.0f;
    u32 m_maxSteps = 8;
    f64 m_maxStepTime = 0.0, m_stepTime = 0.0; // seconds of real time: allowed in a frame; what a step took lately
    f64 m_timeScale = 1.0;
    bool m_paused = false;
    bool m_editing = false;
    bool m_stepOnce = false;
};

} // namespace nt::runtime
