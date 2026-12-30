#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/Person.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/ECS/World.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Packs/Seafaring/Captain.h>
#include <Nothonics/Packs/Seafaring/Sailors.h>
#include <Nothonics/Packs/Seafaring/Ship.h>

#include <Nothonics/Terrain/Heightfield.h>
#include <Nothonics/Terrain/Materials.h>

namespace sandbox {

// Two ships and an island. The player walks around on one of them, takes the wheel, sets the sails and mans the cannons; the
// other one defends itself. How ships float, sail, break, flood and sink is the engine's (Physics/Vessel.h, Runtime/Shots.h),
// the ships and their people are from the Seafaring pack; here is the place, and what the keys do.
class BroadsideDemo final : public WorldDemo {
public:
    BroadsideDemo() : WorldDemo("Broadside") {}

private:
    using Ship = nt::packs::seafaring::Ship;
    using Station = Ship::Station;

    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;
    bool loading() const override { return !m_ready || WorldDemo::loading(); }

    void buildSea();
    void buildIsland();
    void newGame();
    void take(const Station& station);
    void work(nt::f32 dt); // at the station
    void broadside();
    void hole();
    void hands(nt::f32 dt); // the crews
    bool target(nt::Vec3& at) const; // what the camera looks at
    Ship* shipUnder(nt::Vec3 feet);
    bool climb(nt::Vec3 feet, nt::Vec3& to); // up the side of a ship, for swimmers
    void mending(nt::f32 dt); // with the hammer
    static void hold(nt::characters::Person& person, nt::animation::Pose& pose, nt::Span<nt::Transform> model, nt::f32 dt, void* user);

    struct Hand { // somebody of a crew
        nt::characters::Person person;
        nt::u32 ship = 0;
        nt::Vec3 post{};
        nt::f32 yaw = 0.0f;
    };

    nt::packs::seafaring::ShipKit m_kit;
    Ship m_ships[2]; // the player's, and the other one
    nt::packs::seafaring::ShipLook m_looks[2] = {nt::packs::seafaring::pirateLook(), nt::packs::seafaring::navyLook()};
    nt::packs::seafaring::Captain m_captain, m_own;
    nt::characters::PersonKit m_pirate, m_officer, m_deckhand;
    nt::characters::Person m_player;
    Hand m_hands[5];
    Station m_station;
    nt::f32 m_holds = 0.0f; // 0 to 1: hands at the wheel
    Ship* m_mends = nullptr; // the ship that the player is patching
    nt::Vec3 m_mendsAt{};    // and where, in the world
    nt::f32 m_outside = 0.0f; // 0 to 1: the camera shows the side of the ship that is being patched
    nt::Vec3 m_board{};       // where, in that ship
    nt::u32 m_boards = 0;     // the ship
    nt::f32 m_hammers = 0.0f; // 0 to 1: how far the arm is raised for it
    Entity m_hammer;
    nt::u32 m_dresses = 0; // the ship whose look the window changes
    nt::ecs::EventCursor<nt::runtime::ShotEvent> m_shots;
    nt::Pcg32 m_random{9};

    nt::terrain::Heightfield m_field;
    nt::terrain::SplatMap m_splat;
    nt::Array<nt::terrain::MaterialLayer> m_layers;
    Entity m_water;
    nt::u32 m_wind = 0;
    nt::f32 m_windSpeed = 10.0f, m_windYaw = 0.0f, m_waves = 0.55f, m_variation = 0.8f;
    bool m_shifts = true;    // the wind turns, slowly
    bool m_defends = true, m_hostile = false;

    nt::gameplay::FollowCamera m_follow;
    nt::gameplay::CameraShake m_shake;
    nt::f32 m_distance = 4.2f, m_above = 0.0f, m_lastYaw = 0.0f;
    nt::u32 m_far = 0; // how far the camera is, by the player's choice
    nt::Vec3 m_gunEye{};
    nt::u32 m_hits = 0, m_fired = 0;
    nt::f32 m_told = 0.0f; // seconds since the end of a ship was told

    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_jump = nullptr, *m_use = nullptr, *m_fire = nullptr, *m_volley = nullptr, *m_braceLeft = nullptr, *m_braceRight = nullptr, *m_trim = nullptr, *m_mend = nullptr, *m_again = nullptr, *m_view = nullptr;
    bool m_wantsJump = false;
    bool m_ready = false; // the models of the ship have arrived, and the ships are there
    nt::u32 m_salvo = 0;       // guns that are still to fire, a bit for each
    nt::f32 m_salvoWait = 0.0f;
};

} // namespace sandbox
