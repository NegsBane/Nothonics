#pragma once

// What entities are made of in a running game. The Engine reads these components each frame and keeps the
// renderer's scene, the physics worlds and the animations in step with them: add a component and the
// object appears, change it and the object changes, remove it or destroy the entity and the object goes.
//
//   Entity crate = world.create(LocalTransform{Transform::fromTranslation({0, 5, 0})}, MeshRenderer{cube, wood},
//                               Collider{Shape::makeBox({0.5f, 0.5f, 0.5f})}, RigidBody{});
//
// LocalTransform is where things are, for bodies too: it holds the result of the last fixed step.
// WorldTransform is what is drawn: bodies are interpolated there between the last two steps.

#include <Nothonics/Animation/Actions.h>
#include <Nothonics/Animation/Face.h>
#include <Nothonics/Animation/StateMachine.h>
#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/ECS/ECS.h>
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Geometry/Model.h>
#include <Nothonics/Navigation/Crowd.h>
#include <Nothonics/Physics/Character.h>
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Physics/ForceFields.h>
#include <Nothonics/Physics/Physics2D.h>
#include <Nothonics/Render/Camera2D.h>
#include <Nothonics/Render/Effects.h>
#include <Nothonics/Render/Lighting2D.h>
#include <Nothonics/Render/Particles.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/SpriteBatch.h>
#include <Nothonics/Render/TerrainRenderer.h>
#include <Nothonics/Render/Water.h>
#include <Nothonics/Runtime/Data.h>
#include <Nothonics/Script/Compiled.h>
#include <Nothonics/Terrain/Materials.h>
#include <Nothonics/UI/View.h>

namespace nt::runtime {

using ecs::Entity;
using ecs::LocalTransform;
using ecs::WorldTransform;

struct EntityName {
    Name name;
};

// What becomes of this entity is kept in saved games (Engine::saveState): its place, name and those of its components that
// Engine::components() knows. What the game has made comes back with the entities below it; those that a level has made must
// have a Saved of their own.
struct Saved {
    // Empty: the engine makes one. Entities of levels get their way in the scene, "Harbor/Crates/Crate[2]", so give them one if
    // the scene may still change when players have saved. Entities that the game makes when it starts need one too.
    Name id;
    Name scene; // set by the engine
};

// --- Scripts ------------------------------------------------------------------------------------------------

// A file with the ending .script
struct ScriptFile {
    script::Compiled code;
};

// What the entity does, in the language of Docs/Scripting.md. See also Engine::scripts().
struct Script {
    asset::AssetHandle<ScriptFile> script;
    Data properties;     // a map: values for those of its `prop`s that are not as in the script
    bool always = false; // it also gets updates while the game is paused: for menus
    bool active = true;  // false: its functions are not called
    Data state;          // from saved games: its other variables
};

// --- Rendering ----------------------------------------------------------------------------------------------

struct MeshRenderer {
    render::MeshId mesh = render::kInvalidMesh;
    Array<render::MaterialId> materials; // by Submesh::material; the last one for parts beyond the list
    u32 layers = 1;                      // see CameraView::layers
    bool castShadows = true;
    bool visible = true;
    bool figure = false; // somebody wears or holds it: Scene::setFigure
    bool yields = false; // seen through where it hides whom the camera follows: Scene::setYields
    f32 clear = 0.0f, spirit = 0.0f; // see-through, and as spirits are: Scene::setGhostly

    MeshRenderer() = default;
    MeshRenderer(render::MeshId meshId, render::MaterialId material) : mesh(meshId) { materials.push(material); }
};

// A mesh deformed on the GPU by the pose of an AnimationPlayer or Animator.
struct SkinnedMeshRenderer {
    const geometry::Mesh* mesh = nullptr; // must outlive the entity
    const geometry::MeshMorphs* morphs = nullptr;
    Array<render::MaterialId> materials;
    Entity animated; // the entity with the animation, which also places the mesh; null: this one
    u32 layers = 1;
    bool castShadows = true;
    bool visible = true;
    bool dualQuaternions = false; // twisting joints keep their volume, but cannot scale
    f32 boundsScale = 2.0f;       // enlarges the culling sphere to cover animated poses
    u32 revision = 0;             // to be counted up when `mesh` has become another one at the same address: it is uploaded again
    f32 clear = 0.0f, spirit = 0.0f; // see-through, and as spirits are: Scene::setGhostly
};

// Shines along the entity's -z axis.
struct LightSource {
    render::LightDesc light; // position and direction are the entity's
};
// The sun, shining along the entity's -z axis. One per world.
struct SunLight {
    render::SunDesc sun; // direction is the entity's
};

struct CameraView {
    render::Camera lens;       // position and rotation are the entity's; looks along -z
    Vec4 viewport{0, 0, 1, 1}; // x, y, width and height, as fractions of the target
    i32 order = 0;             // cameras with lower numbers draw first
    u32 layers = 0xFFFF;       // draws renderers in any of these layers
    render::TextureId texture = render::kNoTexture; // draws to this TexturePool target instead of the screen
    const render::RenderSettings* settings = nullptr; // null: the renderer's
    bool active = true;
};

// In a world that is edited (EngineDesc::editing), only cameras with this draw.
struct EditorCamera {};

// Projects along the entity's -y axis into its unit box.
struct DecalProjector {
    render::DecalDesc decal; // transform is the entity's
};

struct ReflectionProbe {
    Vec3 halfExtents{5, 5, 5}; // of the box around the entity in which it is used
    f32 intensity = 1.0f;
    bool capture = true; // captures the scene, then turns itself off. Set it again after changes.
};

struct ParticleEmitter {
    render::ParticleEmitterDesc emitter; // position and direction are relative to the entity
    u32 burst = 0;                       // spawns this many at once, then becomes 0
};

// Plays a particle effect where the entity is, for as long as the component is there. The description must outlive it.
struct EffectPlayer {
    const render::EffectDesc* effect = nullptr;
    bool playing = true; // false: emits nothing more. True again starts it anew.
    render::EffectId id = render::kInvalidEffect; // set by the engine: for Engine::effects()
};

// Terrain to see and to stand on, at the heightfield's origin. Both must outlive the entity; changes of the
// heightfield (Heightfield::dirty) are picked up and cleared, and those of the weights after SplatMap::changed().
struct TerrainSurface {
    terrain::Heightfield* field = nullptr; // drawn if square with 2^n + 1 samples a side
    const terrain::SplatMap* splat = nullptr; // weights of look.layers
    f32 lowest = 0.0f, highest = 100.0f;   // the heights that sculpting can reach, relative to the origin
    render::TerrainDesc look;              // materials and levels of detail; the shape is the heightfield's
    bool collides = true;
    physics::Material material;
    physics::CollisionFilter filter;
};

// What stands and lies on the ground of a TerrainSurface: plants, roads and rivers. Plants grow around the cameras and go
// when they are far; all that have colliders have them. The ground must outlive the entity; set the component again after
// changes. TerrainAsset does all this.
struct GroundAsset; // Assets.h
struct TerrainDetails {
    const GroundAsset* ground = nullptr;
    bool collides = true;
    physics::Material material; // of the plants
    physics::CollisionFilter filter;
};

// A user interface in the world: displays to touch, signs, name tags. It faces the entity's +z axis. Each frame:
//   if (ui::Context* ui = engine.uiOf(terminal)) { if (ui->beginWindow("Door", {...})) ...; ui->endWindow(); }
// The mouse and fingers reach it through the camera, unless a static body is in the way. For games without a mouse
// pointer: Engine::panelPointerInCenter.
struct UiPanel {
    Vec2 size{1.0f, 0.6f};        // meters, times the entity's scale
    f32 pixelsPerMeter = 800.0f;  // how fine the picture is
    f32 scale = 1.0f;             // of the widgets, see Context::setScale
    ui::View* view = nullptr;     // updated and drawn under the windows; must outlive the entity
    f32 reach = 5.0f;             // meters from which it can be used; 0: only to look at
    f32 brightness = 1.0f;
    u32 layers = 1;               // see CameraView::layers
    bool visible = true;
    bool facesCamera = false;     // turns to the camera of the screen
    bool twoSided = false;
    bool onTop = false;           // nothing hides it
};

// The interface on the screen: menus, displays. Drawn under the windows of Engine::ui(), which also get the input first.
// UiLayoutAsset makes one from a file.
struct UiScreen {
    ui::View* view = nullptr; // updated and drawn by the engine; must outlive the entity
    i32 order = 0;            // higher ones are in front, and get the input first
    f32 scale = 0.0f;         // 0: that of ui()
    bool visible = true;
    bool takesInput = true;   // false: only to look at
};

// --- 2D -------------------------------------------------------------------------------------------------------

// Drawn over the 3D picture by the active Camera2DView. Placed by the entity's x, y and rotation about z.
struct SpriteRenderer {
    render::SpriteTexture texture = render::kInvalidSpriteTexture;
    render::Sprite sprite; // position and rotation are the entity's; its scale multiplies the size
    bool visible = true;
    bool unlit = false; // in front of all others, and not touched by 2D lights: for signs, displays
};

// A layer of tiles, whose top left corner is the entity. Map and set must outlive the entity.
struct TileMapRenderer {
    const render::TileMap* map = nullptr;
    const render::TileSet* set = nullptr;
    Vec2 tileSize{1, 1};
    LinearColor color{1, 1, 1, 1};
    f32 layer = 0.0f; // among the sprites
    bool visible = true;
};

// 2D light. As soon as there is one, or the camera's light is not white, the sprites are lit.
struct LightSource2D {
    render::Light2D light; // position and direction are relative to the entity
    bool enabled = true;
};
struct LightBlocker2D {
    Vec2 halfExtents{0.5f, 0.5f}; // a box that turns with the entity
    f32 radius = 0.0f;            // or a circle
    bool lit = true;              // false: it is in its own shadow
};
struct Camera2DView {
    f32 viewHeight = 10.0f; // world units; centered on the entity
    LinearColor ambient{1, 1, 1, 1}; // light everywhere
    bool active = true;
};

// --- 3D physics -------------------------------------------------------------------------------------------------

// Something to collide with. Without a RigidBody it is static. Shapes are not scaled by the entity.
struct Collider {
    physics::Shape shape;
    physics::Material material;
    physics::CollisionFilter filter;
    bool trigger = false; // reports overlaps but does not collide
};

// Makes a Collider move: by the simulation (dynamic), or by its LocalTransform (kinematic). Setting a dynamic
// body's LocalTransform teleports it.
struct RigidBody {
    physics::BodyType type = physics::BodyType::Dynamic;
    f32 mass = 1.0f;
    Vec3 velocity{}; // at the start; later see Engine::bodyOf
    Vec3 angularVelocity{};
    f32 gravityScale = 1.0f;
    f32 linearDamping = 0.0f;
    f32 angularDamping = 0.05f;
    bool continuous = false;
    bool allowSleeping = true;
    bool fixedRotation = false;
};

// Connects two bodies, or one and the world. Removing the component (or its entity) removes the joint.
struct BodyJoint {
    Entity a; // null: the world
    Entity b;
    physics::JointDesc desc; // its bodies are those of the entities
    bool here = false;       // its frames are where this entity is, x along the axis. Distance: at the bodies
};

// A joint with JointDesc::breakForce or breakTorque gave way: its BodyJoint is gone.
struct JointBreakEvent {
    Entity joint; // that had the component
    Entity a, b;
    f32 force = 0.0f, torque = 0.0f;
};

// Cloth, or something soft: moves with the physics and draws itself. The entity's place does not matter, since the particles
// have theirs. What it points to must outlive the entity.
struct SoftBody {
    physics::Deformable* body = nullptr;
    Array<render::MaterialId> materials; // doubleSided for cloth
    Array<Vec2> uvs;                     // one for each particle, if the materials have pictures
    // Instead of its own surface: a mesh with a vertex for each particle, or bound by physics::makeSoftMesh.
    const geometry::Mesh* mesh = nullptr;
    const Array<physics::SoftBinding>* binding = nullptr;
    bool tears = false; // Shots make holes
    u32 layers = 1;
    bool castShadows = true;
    bool visible = true;
    // For what holds on to something that moves. `before`: each fixed step, when the bodies have moved and before the cloth
    // does. `shown`: the particles as they are about to be drawn, between two steps; the last chance to set them right.
    void (*before)(f32 dt, void* user) = nullptr;
    void (*shown)(Span<Vec3> particles, void* user) = nullptr;
    void* user = nullptr;
};

// Water, wind, gravity of its own, whirls: acts on the bodies around while the component is there. For fields that are
// no entity: Engine::forceFields().
struct ForceZone {
    physics::ForceField field; // its pose is the entity's
};

// A sea or lake: what is seen and what things swim in, with the same waves. The entity is in the middle of it, at its level
// at rest; its turn does not count.
struct WaterSurface {
    SeaState sea;             // makes look.waves
    render::WaterDesc look;   // colors, size, foam; its center and waves are set
    f32 depth = 50.0f;        // below this nothing swims, m
    bool floats = true;       // acts on bodies, as a ForceZone does
    f32 density = 1000.0f, drag = 1.0f, viscosity = 0.5f, turningDrag = 1.0f; // see physics::ForceField
    Vec3 flow{};              // of a river, m/s
};

// A walking capsule centered on the entity.
struct Character {
    physics::CharacterDesc desc; // read when the component is added; position is the entity's
    Vec3 velocity{};             // wanted, horizontal; gravity is added
    f32 jumpSpeed = 0.0f;        // jumps with this speed when on the ground, then becomes 0
    bool turnsWithGround = true; // the entity turns with a platform that it stands on
    // Swims in fluids that are deep enough: so far below the surface is the middle of the capsule then, m. 0: walks on the ground.
    f32 swimsAt = 0.0f;
    f32 climbSpeed = 1.5f; // on a Ladder, m/s; 0: does not climb
    // Results of the last step
    bool grounded = false;
    bool climbing = false;
    Vec3 ladder{}; // while climbing: which way it looks then, horizontal
    ecs::Entity on{};      // while climbing: the Ladder
    bool stepsOver = false; // climbing still, but between the ladder and the floor above, on their feet
    Vec3 achieved{};
    bool swimming = false;
    f32 turned = 0.0f; // with the ground, radians: for games that keep the direction themselves
};

// A way up for Characters, in the entity's space. Whoever walks against it climbs, whoever walks back from it comes down, and
// who wants neither hangs on. From above they step back onto it. A jump lets go. It needs no collider of its own: what is
// around it must leave room for them, such as a hatch. A NavConnector from `foot` to `top` shows it to those who find their own way.
struct Ladder {
    Vec3 foot{};               // where one stands before it: they go straight up from there,
    Vec3 top{0, 3.0f, -0.8f};  // and forward to where one stands above
    f32 reach = 0.4f;          // how near to it they must be, m
    f32 leans = 0.0f;          // m that the way straight up comes forward until it is as high as `top`: beside a ladder that leans
    bool enabled = true;
    // What hands and feet take hold of, for whoever shows people that climb. No rungs: nobody has said where they are
    u32 rungs = 0;
    Vec3 rung{};               // the middle of the lowest one
    Vec3 next{0, 0.3f, 0};     // and from each to the one above
    Vec3 ends{};               // between the upper ends of its two rails, which may stand up beyond the floor
    f32 width = 0.5f;          // between the rails, m
};

// Two bodies started or stopped touching during a fixed step.
struct CollisionEvent {
    Entity a, b;
    bool begin = true;
    bool trigger = false;
    // At the start of a collision (not of triggers)
    Vec3 position{};
    Vec3 normal{}; // from a toward b
    f32 impulse = 0.0f;
};

// Everything has moved by -offset (see Engine::shiftOrigin): positions that the game keeps must follow.
struct OriginShifted {
    Vec3 offset{};
};

// --- Navigation -------------------------------------------------------------------------------------------------

// Ground to walk on, at the entity's position; it cannot turn. Meshes whose borders touch are connected. The mesh is copied:
// set the component again after changes. NavMeshAsset makes one from a file.
struct NavSurface {
    const navigation::NavMesh* mesh = nullptr;
};

// Characters walk around it: crates, parked cars, closed doors. It stands upright.
struct NavBlocker {
    Vec3 center{}; // relative to the entity
    Vec3 halfExtents{0.5f, 0.5f, 0.5f};
    f32 radius = 0.0f;     // more than 0: a cylinder, as high as halfExtents says
    u16 area = navigation::NavObstacle::kBlocked; // or it blocks nothing, but the ground there belongs to this area
    bool enabled = true;
    f32 tolerance = 0.1f;  // meters that it can move before the ground follows
};

// A way from the entity to another place that is not on the ground: a jump, a ladder, a door.
struct NavConnector {
    Entity target; // null: this one
    Vec3 to{};     // relative to the target
    f32 radius = 0.5f;
    u16 area = 0;
    bool twoWay = true;
    bool enabled = true; // false: closed, for now
};

// Finds its way and walks, around others too: guards, animals, crowds. Moves the entity, or its Character or kinematic
// RigidBody; it is not for dynamic bodies.
struct NavAgent {
    navigation::AgentDesc agent; // position is the entity's
    Optional<Vec3> goal;
    Entity follow;               // instead: another entity, wherever that goes
    f32 stopDistance = 0.0f;     // near enough to the goal: for conversations, attacks from a distance
    f32 turnSpeed = 8.0f;        // radians per second, so that -z is ahead; 0: the game turns it
    f32 lift = 0.0f;             // of the entity's position above its feet. For Characters, more than the capsule needs
    // Results of the last step
    navigation::AgentState state = navigation::AgentState::Idle;
    Vec3 velocity{};
};

// An agent has Arrived, found its goal Unreachable, or is OnLink: at a NavConnector, for animations. Agents without
// AgentDesc::takesLinks wait there for Engine::crowd().finishLink.
struct NavEvent {
    Entity entity;
    navigation::AgentState state;
};

// --- 2D physics -------------------------------------------------------------------------------------------------

// In the xy plane; the entity turns about z. Works like the 3D components.
struct Collider2D {
    physics::Shape2D shape;
    physics::Shape2DDesc desc;
};
struct RigidBody2D {
    physics::Body2DDesc desc; // position and angle are the entity's
};
struct CollisionEvent2D {
    Entity a, b;
    bool begin = true;
    bool trigger = false;
};

// --- Animation --------------------------------------------------------------------------------------------------

// Plays one clip. The skeleton and clip must outlive the entity.
struct AnimationPlayer {
    const animation::Skeleton* skeleton = nullptr;
    const animation::Clip* clip = nullptr;
    f32 time = 0.0f;
    f32 speed = 1.0f;
    bool playing = true;
};

// Plays a state machine; set its parameters through Engine::machineOf.
struct Animator {
    const animation::Skeleton* skeleton = nullptr;
    const animation::AnimationGraph* graph = nullptr;
    f32 speed = 1.0f;
    bool rootMotion = false; // moves the entity, or its Character, by the animation
};

// Changes poses before they are used: inverse kinematics, aiming, ragdolls.
struct PoseModifier {
    void (*function)(ecs::World& world, Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user) = nullptr;
    void* user = nullptr;
};

// A face on top of the animation: see Engine::faceOf for what it shows. Speech follows the entity's AudioSource while that plays.
struct FaceAnimator {
    const animation::FaceRig* rig = nullptr; // must outlive the entity
};

// Entities moved by an animation of this entity, one per joint (null: none). For machines and other models
// without a skin.
struct JointEntities {
    Array<Entity> entities;
};

// Follows a joint, as a child of the animated entity: weapons, hats.
struct JointAttachment {
    u32 joint = animation::kNoJoint;
    Transform offset;
};

struct AnimationEvent {
    Entity entity;
    Name name;
    f32 value = 0.0f;
};

// An action started through Engine::actionsOf is over.
struct ActionEnded {
    Entity entity;
    animation::ActionId id;
    bool interrupted = false;
};

// --- Sound ------------------------------------------------------------------------------------------------------

// Plays a sound at the entity. For sounds that nothing has to follow, Engine::audio().play is simpler.
struct AudioSource {
    audio::Sound sound;
    asset::AssetHandle<audio::Sound> asset; // instead of `sound`: plays once it is there
    // Position, velocity and direction (-z) are the entity's. Changes of volume, pitch and send are picked up.
    audio::VoiceDesc voice{.spatial = true};
    Name bus;              // instead of voice.bus, by its name
    bool playing = true;   // set it to start or stop; becomes false at the end of the sound
    bool occluded = false; // static bodies between it and the listener muffle it

    AudioSource() = default;
    explicit AudioSource(audio::Sound plays, bool loops = false) : sound(move(plays)) { voice.loop = loops; }
    explicit AudioSource(asset::AssetHandle<audio::Sound> plays, bool loops = false) : asset(move(plays)) { voice.loop = loops; }
};

// Hears for the player. Without one, the first active camera of the screen does.
struct AudioListener {
    bool active = true;
};

} // namespace nt::runtime
