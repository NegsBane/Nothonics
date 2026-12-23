#pragma once

#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Characters/Person.h>

// People with bow and arrow: they take arrows out of the quiver on their back, draw, aim and shoot while they walk, and the
// arrows fly in an arc and stay in what they hit.
//
//   Archer archer;  Arrows arrows;
//   archer.create(engine, person, gear, {});
//   arrows.create(engine, gear);
//   each frame:  Archer::Shot shot;
//                if (archer.update({.aim = aims, .draw = held, .target = lookedAt}, dt, &shot)) arrows.shoot(shot, person);
//                arrows.update(dt, [&](const ArrowHit& hit) { return ArrowEnd::Sticks; });
namespace nt::characters {

// Joints of a bow's skeleton. Its mesh stands with the limbs along y and the archer at +z; the origin is where it is held.
enum BowJoint : u32 { kBowGrip, kLimbUp1, kLimbUp2, kLimbUp3, kLimbDown1, kLimbDown2, kLimbDown3, kStringUp, kStringMiddle, kStringDown, kBowJointCount };
// limb: four points, where the joints of the upper limb are, and its tip; the lower one mirrors it. The string goes from tip to tip.
animation::Skeleton makeBowSkeleton(Span<const Vec3> limb);
// Bends the limbs so far that the string, which does not stretch, reaches this point behind the grip.
void bendBow(const animation::Skeleton& skeleton, Vec3 nock, Span<Transform> local);

// What archers with the same bow share. Must outlive them.
struct ArcherGear {
    animation::Skeleton skeleton;
    geometry::Mesh bow; // tied to the skeleton
    Array<render::MaterialId> bowMaterials;
    render::MeshId arrow = render::kInvalidMesh; // along -z, with its middle at the origin
    Array<render::MaterialId> arrowMaterials;
    render::MeshId quiverful = render::kInvalidMesh; // those on the back: their nocks around the origin, and the arrows along -z
    f32 brace = 0.17f;       // from the grip to the string at rest, meters
    f32 draw = 0.66f;        // and fully drawn
    f32 arrowLength = 0.76f;
    f32 speed = 48.0f;       // of an arrow, m/s
    f32 drawSeconds = 0.75f;
    struct {
        const audio::Sound *take = nullptr, *creak = nullptr, *loose = nullptr;
        const audio::Sound* hits[3] = {};
        const audio::Sound* breaks = nullptr;
    } sounds;
};

class Archer {
public:
    struct Settings {
        bool bowInRightHand = false;
        // The quiver, in the space of the chest: where the ends of the arrows are, above its mouth, and the way into it.
        Vec3 quiver{0.17f, 0.42f, 0.17f};
        Vec3 into{-0.25f, -0.95f, 0.1f};
        f32 room = 0.0f;     // radians that the arms are held away from the body, for wide clothes
        f32 patience = 6.0f; // seconds after which they put an arrow back that they do not need
    };
    struct Orders {
        bool aim = false;  // raises the bow
        bool draw = false; // draws while it is set, and looses when it is not anymore
        bool rest = false; // lets the string down without shooting
        Vec3 target{};     // in the world
    };
    struct Shot {
        Vec3 at{}, velocity{}; // of the nock
        Quat turned{};
        f32 power = 1.0f;      // 0 to 1
    };

    Archer() = default;
    Archer(const Archer&) = delete;
    Archer& operator=(const Archer&) = delete;

    // Takes Person::adjust. The person must outlive this, or destroy() comes first.
    void create(runtime::Engine& engine, Person& person, const ArcherGear& gear, const Settings& settings);
    void destroy();
    // True when an arrow leaves the string: `shot` says how.
    bool update(const Orders& orders, f32 dt, Shot* shot);

    bool ready() const { return m_phase == Phase::Nocked; }      // an arrow is on the string
    // Archers stand sideways: turn the person towards the target plus this yaw.
    f32 stance() const { return (m_settings.bowInRightHand ? 0.95f : -0.95f) * m_raised; }
    f32 drawn() const { return m_drawn; }                      // 0 to 1
    f32 raised() const { return m_raised; }
    u32 shots() const { return m_shots; }
    const ArcherGear& gear() const { return *m_gear; }

    ecs::Entity bow, arrow; // in the hands
    ecs::Entity quiverful;  // on the back

private:
    enum class Phase : u8 { Idle, Taking, Nocked, Loosed, Returning };
    static void posed(Person& person, animation::Pose& pose, Span<Transform> model, f32 dt, void* user);
    static void bent(ecs::World& world, ecs::Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user);
    void pose(animation::Pose& pose, Span<Transform> model, f32 dt);
    void sound(const audio::Sound* what, f32 volume, f32 pitch = 1.0f) const;

    runtime::Engine* m_engine = nullptr;
    Person* m_person = nullptr;
    const ArcherGear* m_gear = nullptr;
    Settings m_settings;
    Phase m_phase = Phase::Idle;
    Vec3 m_target{};
    f32 m_time = 0.0f;    // in this phase
    f32 m_since = 100.0f; // the last order
    f32 m_raised = 0.0f, m_ready = 0.0f, m_drawn = 0.0f, m_recoil = 0.0f, m_clock = 0.0f;
    f32 m_open = 0.0f;    // how far the arms are apart: as far as it is drawn, and for a while after the shot
    f32 m_let = 0.0f;     // how far the string was drawn when it was let go, meters
    bool m_draws = false, m_creaked = false;
    Transform m_hand;        // of the string, from the chest, in the last frame
    Transform m_from;        // where it was when it began to reach for an arrow
    bool m_fromShot = false; // m_from counts; otherwise it hung down
    Vec3 m_nock{};         // of the string, in the bow's space
    Transform m_arrowPlace; // from the feet
    u32 m_shots = 0;
};

enum class ArrowEnd : u8 { Sticks, Falls, Breaks };
struct ArrowHit {
    ecs::Entity entity, arrow; // entity: null for what is none
    physics::BodyId body;
    Vec3 at{}, normal{}, velocity{};
    Vec3 from{}; // where it was shot
};

// Those in the air and those that stick somewhere.
class Arrows {
public:
    static constexpr u32 kMost = 60; // the oldest go first
    static constexpr f32 kMass = 0.045f;

    void create(runtime::Engine& engine, const ArcherGear& gear) { m_engine = &engine, m_gear = &gear; }
    void clear();
    ecs::Entity shoot(const Archer::Shot& shot, const Person& by);
    // `hit` says what becomes of an arrow that has met something.
    void update(f32 dt, FunctionRef<ArrowEnd(const ArrowHit& hit)> hit);
    u32 flying() const;
    Vec3 wind{};
    u32 ignoreLayers = 0; // of bodies that they fly through

    // Which way to shoot from here so that an arrow comes down there. False: too far; then it is 45 degrees up.
    static bool aimAt(Vec3 from, Vec3 to, f32 speed, Vec3& direction);

private:
    struct Flight {
        ecs::Entity entity;
        Vec3 at{}, velocity{}, from{};
        physics::BodyId by;
        f32 time = 0.0f; // in the air, or since it has met something
        bool flies = true;
        Transform place; // of its middle where it sticks, from its parent
        bool trembles = false;
    };
    runtime::Engine* m_engine = nullptr;
    const ArcherGear* m_gear = nullptr;
    Array<Flight> m_arrows;
};

} // namespace nt::characters
