#pragma once

#include <Game/Person.h>
#include <Game/WorldDemo.h>

#include <Nothonics/AI/BehaviorTree.h>
#include <Nothonics/AI/Perception.h>
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>

namespace sandbox {

// People who find their ways through a yard and around each other, and guards who see, hear, chase and search.
class NavigationDemo final : public WorldDemo {
public:
    NavigationDemo() : WorldDemo("Navigation") {}

    struct Guard {
        NavigationDemo* demo = nullptr;
        Person person;
        nt::ai::Blackboard memory;
        nt::UniquePtr<nt::ai::BehaviorRun> run;
        nt::ai::ObserverId observer;
        nt::u32 post = 0, waypoint = 0;
        const char* does = "";
        void go(nt::Vec3 to, nt::f32 speed);
        bool arrived() const;
        void halt();
    };

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;

    void wall(nt::Vec3 at, nt::Vec3 size, nt::render::MaterialId material, nt::Quat turned = {});
    void buildYard();
    void buildGuards();
    void addWalker();
    void hide();    // back to the start, and nobody knows anything
    void restart(); // everything
    nt::Vec3 somewhere();

    static constexpr nt::f32 kSafe = 4.0f; // seconds after a start in which nobody looks
    PersonKit m_playerKit, m_guardKit;
    Person m_player;
    static constexpr nt::u32 kGuards = 3;
    Guard m_guards[kGuards];
    nt::ai::BehaviorLibrary m_library;
    nt::ai::BehaviorTree m_tree;
    nt::Optional<nt::ai::Perception> m_senses;
    nt::ai::TargetId m_target;
    nt::navigation::NavGeometry m_level;
    nt::navigation::NavMesh m_mesh;
    nt::Array<Entity> m_walkers;
    Entity m_gate, m_marker;
    nt::gameplay::OrbitCamera m_orbit;
    nt::input::Action *m_go = nullptr, *m_run = nullptr, *m_door = nullptr, *m_whistle = nullptr, *m_walk = nullptr, *m_again = nullptr;
    nt::u64 m_chance = 1;
    nt::u32 m_caught = 0;
    nt::i32 m_crowd = 40;
    nt::f32 m_open = 0.0f, m_sinceStep = 0.0f, m_safe = kSafe;
    bool m_steers = false; // walks by the keys
    bool m_gateOpen = false, m_drawing = false, m_cones = true;
};

} // namespace sandbox
