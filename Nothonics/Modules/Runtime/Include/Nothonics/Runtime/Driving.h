#pragma once

// Cars: an entity with a RigidBody and a Collider that has wheels.
//
//   WheeledVehicle car;
//   car.wheels = ...;                                    // four times a physics::WheelDesc
//   car.shown = ...;                                     // the entities that show them
//   world.add(chassis, move(car));
//   each frame:  driver.drive(vehicle.input, {.pedal = 1.0f, .steer = -0.3f}, speed, dt);

#include <Nothonics/Physics/Vehicle.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

struct WheeledVehicle {
    physics::VehicleDesc desc; // the chassis is the body of this entity
    Array<physics::WheelDesc> wheels;
    Array<Entity> shown;       // children of this entity, one for each wheel: placed and turned by the engine. x is the axle
    physics::VehicleInput input;
    u32 version = 0;           // another number after changes of desc or wheels
};

// Turns what a player does with two pedals and a wheel into what the car needs: the pedal that points the other way brakes
// until the car stands and then goes back, and fast cars turn their wheels less, and nobody turns them at once.
class Driver {
public:
    struct Controls {
        f32 pedal = 0.0f; // 1 forward, -1 back
        f32 steer = 0.0f; // 1 right, -1 left
        bool handbrake = false;
    };
    void drive(physics::VehicleInput& input, const Controls& controls, f32 forwardSpeed, f32 dt);
    void reset() { m_steer = 0.0f; }

    f32 steerSpeed = 3.5f;    // from the middle to the end in 1 / steerSpeed seconds
    f32 steadiness = 0.045f;  // how much less the wheels turn for each m/s

private:
    f32 m_steer = 0.0f;
};

} // namespace nt::runtime
