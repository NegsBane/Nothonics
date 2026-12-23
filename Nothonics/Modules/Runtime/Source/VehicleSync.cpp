#include "VehicleSync.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

VehicleSync::VehicleSync(ecs::World& world, physics::World& physics, const PhysicsSync& bodies) : m_world(world), m_physics(physics), m_bodies(bodies) {
    m_all = world.query(ecs::QueryDesc().read<WheeledVehicle>().read<LocalTransform>());
}

physics::Vehicle* VehicleSync::find(Entity entity) {
    Record* const record = m_records.find(entity);
    return record ? record->vehicle.get() : nullptr;
}

void VehicleSync::step(f32 dt) {
    m_all.each<const WheeledVehicle, const LocalTransform>([&](Entity entity, const WheeledVehicle& car, const LocalTransform&) {
        Record& record = m_records.at(entity);
        const physics::BodyId body = m_bodies.bodyOf(entity);
        if (!body.valid() || car.wheels.empty()) {
            record.vehicle.reset();
            return;
        }
        if (!record.vehicle || !(record.body == body) || record.version != car.version) {
            physics::VehicleDesc desc = car.desc;
            desc.chassis = body;
            record.vehicle = makeUnique<physics::Vehicle>(m_physics, desc, car.wheels.span());
            record.body = body;
            record.version = car.version;
        }
        record.vehicle->update(car.input, dt);
    });
    m_records.sweep<WheeledVehicle, LocalTransform>(m_world, m_all, [](Record&) {});
}

void VehicleSync::show() {
    for (Record& record : m_records.records()) {
        const WheeledVehicle* const car = m_world.alive(record.entity) ? m_world.get<WheeledVehicle>(record.entity) : nullptr;
        if (!car || !record.vehicle || !m_physics.alive(record.body)) continue;
        const physics::Pose pose = m_physics.pose(record.body);
        const Quat back = conjugate(pose.rotation);
        for (u32 i = 0; i < min(car->shown.size(), static_cast<u32>(record.vehicle->wheels().size())); ++i) {
            LocalTransform* const wheel = m_world.alive(car->shown[i]) ? m_world.getMut<LocalTransform>(car->shown[i]) : nullptr;
            const physics::Pose at = record.vehicle->wheelPose(i);
            if (wheel) wheel->value.translation = back.rotate(at.position - pose.position), wheel->value.rotation = back * at.rotation;
        }
    }
}

void Driver::drive(physics::VehicleInput& input, const Controls& controls, f32 speed, f32 dt) {
    const f32 pedal = clamp(controls.pedal, -1.0f, 1.0f);
    const bool back = pedal < 0.0f ? speed < 0.8f : speed < -0.8f && pedal <= 0.0f;
    input.reverse = back;
    input.throttle = back ? max(-pedal, 0.0f) : max(pedal, 0.0f);
    input.brake = back ? max(pedal, 0.0f) : max(-pedal, 0.0f);
    input.handbrake = controls.handbrake;
    const f32 most = 1.0f / (1.0f + abs(speed) * steadiness);
    m_steer += clamp(controls.steer * most - m_steer, -dt * steerSpeed, dt * steerSpeed);
    input.steer = m_steer;
}

} // namespace nt::runtime
