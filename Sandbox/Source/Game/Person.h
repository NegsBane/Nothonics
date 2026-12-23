#pragma once

#include <Game/Humanoid.h>

#include <Nothonics/Runtime/Engine.h>

namespace sandbox {

// What people look like: shared by all that look the same. Must outlive them.
struct PersonKit {
    nt::animation::Skeleton skeleton;
    nt::geometry::Mesh mesh;
    nt::Array<nt::render::MaterialId> materials;
    HumanoidLook look;

    // Colors by part, sRGB; 0: the usual one.
    void make(nt::runtime::Engine& engine, const HumanoidLook& how, nt::Span<const nt::u32> colors = {});
};

// Somebody who walks around: a Character with a body that moves its legs. Not to be moved in memory.
class Person {
public:
    static constexpr nt::f32 kRadius = 0.28f;

    Person() = default;
    Person(const Person&) = delete;
    Person& operator=(const Person&) = delete;

    void create(nt::runtime::Engine& engine, const PersonKit& kit, nt::Vec3 feet, nt::f32 yaw);
    void destroy();
    bool exists() const { return m_engine != nullptr; }

    // Each fixed step: the velocity that is wanted, along the ground. Speeds up and slows down as people can.
    void walk(nt::Vec3 wanted, nt::f32 dt);
    void turn(nt::f32 toYaw, nt::f32 radiansPerSecond, nt::f32 dt);
    void jump(nt::f32 speed = 4.6f);
    bool crouch(bool down); // false: no room to get up
    bool crouches() const { return m_crouches; }
    void teleport(nt::Vec3 feet, nt::f32 yaw);

    nt::Vec3 feet() const;      // after the last step
    nt::Vec3 shownFeet() const; // as drawn
    nt::Transform shownPlace() const; // the feet and which way they face, as drawn
    nt::Vec3 velocity() const { return m_velocity; }
    nt::Vec3 facing() const { return nt::Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -1}); }
    bool grounded() const;
    nt::physics::CharacterController* controller() const { return m_engine->characterOf(entity); }

    nt::ecs::Entity entity; // the Character
    nt::ecs::Entity body;   // the mesh, below it
    Gait gait;
    nt::f32 yaw = 0.0f;
    nt::f32 agility = 22.0f; // m/s^2
    bool led = false;        // something else moves and turns the Character, such as a NavAgent
    // Changes the pose after the walking: local transforms of the joints, which adjust() may read and write.
    void (*adjust)(Person& person, nt::animation::Pose& pose, nt::Span<nt::Transform> model, nt::f32 dt, void* user) = nullptr;
    void* user = nullptr;

private:
    static void posed(nt::ecs::World& world, nt::ecs::Entity entity, const nt::animation::Skeleton& skeleton, nt::Span<nt::Transform> local, void* user);

    nt::runtime::Engine* m_engine = nullptr;
    const PersonKit* m_kit = nullptr;
    nt::animation::Pose m_pose;
    nt::Array<nt::Transform> m_model;
    nt::Vec3 m_velocity{};
    nt::f32 m_halfHeight = 0.0f, m_crouch = 0.0f;
    bool m_crouches = false;
    nt::ecs::Entity m_ground; // that it stood on in the last frame, and where that was
    nt::Transform m_groundPlace;
};

} // namespace sandbox
