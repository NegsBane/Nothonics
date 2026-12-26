#include <Nothonics/Physics/ForceFields.h>

#include "Collision.h"

#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::physics {

namespace {

// A drag that would stop `rate` of the relative speed per second, over a step: never turns it around.
f32 dragFactor(f32 rate, f32 dt) { return rate / (1.0f + rate * dt); }

const Noise& gustNoise() {
    static const Noise noise(7351);
    return noise;
}

Vec3 perpendicular(Vec3 n) { return normalize(cross(n, abs(n.x) < 0.7f ? Vec3{1, 0, 0} : Vec3{0, 0, 1})); }

bool insideShape(const Shape& shape, const Pose& pose, Vec3 point) {
    collision::RayResult hit;
    return collision::raycastShape(shape, pose, point, Vec3{0, 1, 0}, 1e-4f, hit) && hit.t == 0.0f;
}

// The volume of a disk's part x <= t (as a fraction of radius^2 units: the area) and its middle's x.
f32 circleSegment(f32 radius, f32 t, f32& middle) {
    middle = 0.0f;
    if (t >= radius) return kPi * radius * radius;
    if (t <= -radius) return 0.0f;
    const f32 h = sqrt(radius * radius - t * t);
    const f32 area = radius * radius * acos(clamp(-t / radius, -1.0f, 1.0f)) + t * h;
    if (area > 1e-12f) middle = -2.0f / 3.0f * h * h * h / area;
    return area;
}

// Spheres and capsules: slices across the axis.
f32 submergedCapsule(Vec3 center, Vec3 axis, f32 halfHeight, f32 radius, Vec3 normal, f32 offset, Vec3& middle) {
    const f32 along = dot(axis, normal);
    Vec3 side = normal - axis * along;
    const f32 k = length(side);
    side = k > 1e-4f ? side / k : Vec3{};
    constexpr u32 kSlices = 24;
    f32 volume = 0.0f, whole = 0.0f;
    Vec3 moment{};
    auto slices = [&](f32 from, f32 to) {
        const f32 step = (to - from) / kSlices;
        for (u32 i = 0; i < kSlices; ++i) {
            const f32 s = from + (static_cast<f32>(i) + 0.5f) * step;
            const f32 beyond = max(abs(s) - halfHeight, 0.0f);
            const f32 r = sqrt(max(radius * radius - beyond * beyond, 0.0f));
            const Vec3 at = center + axis * s;
            const f32 depth = offset - dot(normal, at); // of the slice's center below the plane
            f32 x = 0.0f, area = 0.0f;
            // A slice that lies flat goes under over its thickness, not all at once.
            const f32 slope = k + abs(along) * 0.5f * step / max(r, 1e-6f);
            area = circleSegment(r, depth / slope, x);
            volume += area * step;
            whole += kPi * r * r * step;
            moment += (at + side * x) * (area * step);
        }
    };
    if (halfHeight > 0.0f) slices(-halfHeight, halfHeight);
    slices(-halfHeight - radius, -halfHeight);
    slices(halfHeight, halfHeight + radius);
    if (volume <= 0.0f) return 0.0f;
    middle = moment / volume;
    const f32 exact = kPi * radius * radius * (2.0f * halfHeight + 4.0f / 3.0f * radius);
    return volume * exact / whole;
}

f32 submergedPolytope(const collision::Convex& c, Vec3 normal, f32 offset, Vec3& middle) {
    // Pyramids from a point in the plane over what is left of each face: the cut itself adds nothing.
    const Vec3 apex = c.center + normal * (offset - dot(normal, c.center));
    f32 volume = 0.0f;
    Vec3 moment{};
    for (u32 f = 0; f < c.faceCount; ++f) {
        const HullFace& face = c.faces[f];
        Vec3 polygon[ConvexHullData::kMaxVertices + 4];
        u32 count = 0;
        for (u32 i = 0; i < face.count; ++i) {
            const Vec3 a = c.points[c.indices[face.firstIndex + i]], b = c.points[c.indices[face.firstIndex + (i + 1) % face.count]];
            const f32 da = dot(normal, a) - offset, db = dot(normal, b) - offset;
            if (da <= 0.0f) polygon[count++] = a;
            if ((da < 0.0f && db > 0.0f) || (da > 0.0f && db < 0.0f)) polygon[count++] = a + (b - a) * (da / (da - db));
        }
        for (u32 i = 2; i < count; ++i) {
            const Vec3 p = polygon[0] - apex, q = polygon[i - 1] - apex, r = polygon[i] - apex;
            const f32 v = dot(p, cross(q, r)) / 6.0f;
            volume += v;
            moment += (p + q + r) * (0.25f * v);
        }
    }
    if (volume <= 1e-12f) return 0.0f;
    middle = apex + moment / volume;
    return volume;
}

} // namespace

f32 submergedVolume(const Shape& shape, const Pose& pose, Vec3 normal, f32 offset, Vec3& center) {
    center = pose.position;
    switch (shape.type) {
    case Shape::Type::Sphere: return submergedCapsule(pose.position, perpendicular(normal), 0.0f, shape.sphere.radius, normal, offset, center);
    case Shape::Type::Capsule:
        return submergedCapsule(pose.position, pose.rotation.rotate(Vec3{0, 1, 0}), shape.capsule.halfHeight, shape.capsule.radius, normal, offset, center);
    case Shape::Type::Box:
    case Shape::Type::ConvexHull: return submergedPolytope(collision::Convex(shape, pose), normal, offset, center);
    case Shape::Type::Compound: {
        f32 volume = 0.0f;
        Vec3 moment{};
        for (const CompoundData::Child& child : shape.compound->children()) {
            Vec3 middle;
            const f32 part = submergedVolume(child.shape, pose * child.pose, normal, offset, middle);
            volume += part;
            moment += middle * part;
        }
        if (volume > 0.0f) center = moment / volume;
        return volume;
    }
    case Shape::Type::TriangleMesh:
    case Shape::Type::Heightfield: break;
    }
    return 0.0f;
}

f32 silhouetteArea(const Shape& shape, const Pose& pose, Vec3 direction) {
    auto box = [&](Vec3 half, const Quat& rotation) {
        const Vec3 d = conjugate(rotation).rotate(direction);
        return 4.0f * (abs(d.x) * half.y * half.z + abs(d.y) * half.x * half.z + abs(d.z) * half.x * half.y);
    };
    switch (shape.type) {
    case Shape::Type::Sphere: return kPi * shape.sphere.radius * shape.sphere.radius;
    case Shape::Type::Capsule: {
        const f32 along = dot(pose.rotation.rotate(Vec3{0, 1, 0}), direction);
        const f32 r = shape.capsule.radius;
        return kPi * r * r + 4.0f * r * shape.capsule.halfHeight * sqrt(max(1.0f - along * along, 0.0f));
    }
    case Shape::Type::Box: return box(shape.box.halfExtents, pose.rotation);
    default: {
        const Aabb bounds = shape.bounds();
        return 0.8f * box((bounds.max - bounds.min) * 0.5f, pose.rotation);
    }
    }
}

// --- Kinds of fields --------------------------------------------------------------------------------------

ForceField ForceField::water(f32 level, Vec3 flow) {
    ForceField f;
    f.type = Type::Fluid;
    f.pose.position.y = level;
    f.velocity = flow;
    return f;
}
ForceField ForceField::waterIn(const Shape& volume, const Pose& pose, Vec3 flow) {
    ForceField f = water(0.0f, flow);
    f.everywhere = false;
    f.volume = volume;
    f.pose = pose;
    return f;
}
ForceField ForceField::wind(Vec3 velocity, f32 gusts) {
    ForceField f;
    f.type = Type::Wind;
    f.velocity = velocity;
    f.density = 1.2f;
    f.gusts = gusts;
    return f;
}
ForceField ForceField::zone(const Shape& volume, const Pose& pose, Vec3 acceleration) {
    ForceField f;
    f.everywhere = false;
    f.volume = volume;
    f.pose = pose;
    f.velocity = acceleration;
    return f;
}
ForceField ForceField::point(Vec3 center, f32 strength, f32 range, Falloff falloff) {
    ForceField f;
    f.type = Type::Point;
    f.pose.position = center;
    f.strength = strength;
    f.range = range;
    f.falloff = falloff;
    return f;
}
ForceField ForceField::planet(Vec3 center, f32 radius, f32 surfaceGravity) {
    ForceField f = point(center, surfaceGravity, kMaxF32, Falloff::InverseSquare);
    f.radius = radius;
    return f;
}
ForceField ForceField::whirl(const Pose& pose, f32 strength, f32 range, f32 inward, f32 lift) {
    ForceField f = point(pose.position, strength, range);
    f.type = Type::Whirl;
    f.pose = pose;
    f.inward = inward;
    f.lift = lift;
    return f;
}

u32 ForceFields::add(const ForceField& field) {
    u32 id = 0;
    while (id < m_fields.size() && m_fields[id].used) ++id;
    if (id == m_fields.size()) m_fields.push(Slot{});
    m_fields[id].field = field;
    m_fields[id].used = true;
    ++m_count;
    return id;
}
void ForceFields::remove(u32 id) {
    if (!alive(id)) return;
    m_fields[id].used = false;
    --m_count;
}
void ForceFields::clear() {
    for (const Slot& slot : m_fields) {
        if (slot.applied) m_left.push(regionOf(slot.last));
    }
    m_fields.clear();
    m_count = 0;
}
void ForceFields::shiftOrigin(Vec3 offset) {
    m_origin += offset;
    for (Slot& slot : m_fields) {
        slot.wavesTime = -1.0;
        slot.field.pose.position -= offset;
        slot.last.pose.position -= offset;
    }
    for (DryPlace& place : m_dry) place.position -= offset, place.level -= offset.y;
    for (Region& region : m_left) {
        region.box.min -= offset;
        region.box.max -= offset;
    }
}

// --- Forces -----------------------------------------------------------------------------------------------

namespace {

f32 falloffAt(const ForceField& f, f32 distance) {
    if (distance > f.range) return 0.0f;
    if (f.falloff == Falloff::Linear) return 1.0f - distance / f.range;
    if (f.falloff == Falloff::InverseSquare) return distance >= f.radius ? square(f.radius / distance) : distance / f.radius;
    return 1.0f;
}

// Of Directional, Point and Whirl fields; zero outside.
Vec3 fieldAt(const ForceField& f, Vec3 p) {
    if (!f.everywhere && !insideShape(f.volume, f.pose, p)) return {};
    if (f.type == ForceField::Type::Directional) return f.velocity;
    const Vec3 to = f.pose.position - p;
    if (f.type == ForceField::Type::Point) {
        const f32 distance = length(to);
        return distance > 1e-6f ? to * (f.strength * falloffAt(f, distance) / distance) : Vec3{};
    }
    const Vec3 axis = f.pose.rotation.rotate(Vec3{0, 1, 0});
    const Vec3 inwards = to - axis * dot(to, axis);
    const f32 distance = length(inwards);
    if (distance <= 1e-6f) return axis * f.lift;
    const Vec3 n = inwards / distance;
    return (cross(n, axis) * f.strength + n * f.inward + axis * f.lift) * falloffAt(f, distance);
}

bool changing(const ForceField& f) {
    if (f.type == ForceField::Type::Wind) return true;
    if (f.type != ForceField::Type::Fluid) return false;
    bool waves = false;
    for (const Wave& wave : f.waves) waves = waves || wave.height != 0.0f;
    return waves || f.velocity != Vec3{};
}

} // namespace

WaveField ForceFields::wavesOf(const ForceField& f) const { return WaveField(f.waves, time, static_cast<f64>(m_origin.x), static_cast<f64>(m_origin.z)); }

namespace {
f32 levelAtRest(const ForceField& f) { return f.pose.position.y + (f.everywhere ? 0.0f : f.volume.bounds(Pose{{}, f.pose.rotation}).max.y); }
} // namespace

Vec3 ForceFields::airSpeed(const ForceField& f, Vec3 position) const {
    if (f.gusts <= 0.0f) return f.velocity;
    // A pattern that drifts by with the wind.
    const f32 scale = 1.0f / max(f.gustSize, 0.1f);
    const Vec3 drift = (position + m_origin) * scale - f.velocity * (static_cast<f32>(time) * scale);
    const Noise& noise = gustNoise();
    const f32 stronger = noise.simplex(drift);
    const Vec3 aside{noise.simplex(drift + Vec3{31.7f, 0, 0}), 0.4f * noise.simplex(drift + Vec3{0, 57.3f, 0}), noise.simplex(drift + Vec3{0, 0, 91.1f})};
    return (f.velocity * (1.0f + stronger * f.gusts)) + aside * (0.5f * f.gusts * length(f.velocity));
}

void ForceFields::applyFluid(World& world, const ForceField& f, const WaveField& waves, BodyId id, f32 dt) const {
    Body& body = world.body(id);
    // The surface around the body as a plane: as steep as the water is between its ends.
    const Vec3 middle = body.bounds.center(), half = (body.bounds.max - body.bounds.min) * 0.5f;
    const f32 rest = levelAtRest(f);
    const auto waterLevel = [&](f32 x, f32 z) { return rest + (waves.count > 0 ? waves.heightAt({x, z}) : 0.0f); };
    if (middle.y - half.y > rest + waves.highest()) return;
    const f32 level = waterLevel(middle.x, middle.z);
    const f32 dx = max(half.x, 0.05f), dz = max(half.z, 0.05f);
    Vec3 normal{0, 1, 0};
    if (waves.count > 0) {
        normal = normalize(Vec3{(waterLevel(middle.x - dx, middle.z) - waterLevel(middle.x + dx, middle.z)) / (2.0f * dx), 1.0f,
                                (waterLevel(middle.x, middle.z - dz) - waterLevel(middle.x, middle.z + dz)) / (2.0f * dz)});
    }
    const f32 offset = dot(normal, Vec3{middle.x, level, middle.z});
    if (dot(normal, middle) - dot(abs(normal), half) > offset) return; // dry
    Vec3 center;
    const f32 volume = submergedVolume(body.shape, body.pose(), normal, offset, center);
    if (volume <= 0.0f) return;
    const f32 mass = body.mass(), gravity = length(world.gravity()) * body.gravityScale;
    const f32 displaced = f.density * volume;

    // Lift. Something light bobs quickly: the step takes into account how the lift changes on the way.
    const f32 lift = displaced * gravity;
    const f32 probe = 0.02f * max(half.y, 0.01f);
    Vec3 unused;
    const f32 stiffness = max(submergedVolume(body.shape, body.pose(), normal, offset + probe, unused) - volume, 0.0f) / probe * f.density * gravity;
    const f32 rising = dot(body.velocityAt(center) - f.velocity, normal);
    const f32 weight = mass * gravity * normal.y;
    const f32 net = mass * (lift - weight - stiffness * dt * rising) / (mass + stiffness * dt * dt);
    Vec3 force = normal * (net + weight);
    if (abs(lift - weight) > 0.01f * weight) body.stillTime = 0.0f; // still bobbing, if slowly

    // The lift also rights the body, or turns it over. Again with a look at how that changes.
    const Vec3 com = body.centerOfMass();
    Vec3 torque = cross(center - com, force);
    if (!body.fixedRotation) {
        const Mat3 toWorld = body.rotation.toMat3();
        auto inverseInertia = [&](Vec3 t) { return toWorld * (body.inverseInertia * (transpose(toWorld) * t)); };
        const Vec3 turning = body.angularVelocity - normal * dot(body.angularVelocity, normal) + inverseInertia(torque) * dt;
        if (const f32 rate = length(turning); rate > 1e-4f) {
            constexpr f32 kAngle = 0.003f; // small: thin plates come out of the water at once
            const Vec3 axis = turning / rate;
            const Quat turned = Quat::fromAxisAngle(axis, kAngle) * body.rotation;
            Vec3 other;
            const f32 volumeThen = submergedVolume(body.shape, Pose{com - turned.rotate(body.localCenter), turned}, normal, offset, other);
            const f32 now = dot(torque, axis);
            const f32 then = dot(cross(other - com, normal * (f.density * gravity * volumeThen)), axis);
            const f32 rightingStiffness = max((dot(cross(center - com, normal * lift), axis) - then) / kAngle, 0.0f);
            const f32 inertia = 1.0f / max(dot(axis, inverseInertia(axis)), 1e-12f);
            const f32 wanted = inertia * (now - rightingStiffness * dt * dot(body.angularVelocity, axis)) / (inertia + rightingStiffness * dt * dt);
            torque += axis * (wanted - now);
        }
    }

    // Drag against the fluid at the middle of the wet part.
    const Vec3 slip = f.velocity - body.velocityAt(center);
    const f32 speed = length(slip);
    if (speed > 1e-6f) {
        const f32 whole = computeMassProperties(body.shape, 1.0f).mass;
        const f32 wet = whole > 0.0f ? min(volume / whole, 1.0f) : 1.0f;
        const f32 area = silhouetteArea(body.shape, body.pose(), slip / speed) * wet;
        const f32 rate = 0.5f * f.density * f.drag * area * speed / mass + f.viscosity * displaced / mass;
        const Vec3 brake = slip * (mass * dragFactor(rate, dt));
        force += brake;
        torque += cross(center - com, brake);
    }
    body.force += force;
    body.torque += torque;
    if (!body.fixedRotation) {
        const Vec3 w = body.angularVelocity;
        const f32 rate = f.turningDrag * displaced / mass * (0.5f + length(w));
        const Vec3 local = body.inertia * conjugate(body.rotation).rotate(w);
        body.torque -= body.rotation.rotate(local) * dragFactor(rate, dt);
    }
}

void ForceFields::applyWind(World& world, const ForceField& f, BodyId id, f32 dt) const {
    Body& body = world.body(id);
    const Vec3 center = body.centerOfMass();
    const Vec3 slip = airSpeed(f, center) - body.velocity;
    const f32 speed = length(slip);
    if (speed < 1e-3f) return;
    if (const f32 strength = length(f.velocity); f.shelter > 0.0f && strength > 0.0f) {
        QueryFilter filter;
        filter.kinematics = filter.dynamics = false;
        RayHit hit;
        if (world.raycast(center, f.velocity / -strength, f.shelter, hit, filter)) return;
    }
    const f32 rate = 0.5f * f.density * f.drag * silhouetteArea(body.shape, body.pose(), slip / speed) * speed * body.inverseMass;
    const Vec3 force = slip * (body.mass() * dragFactor(rate, dt));
    // Only what moves by itself, or would be moved, stays awake.
    if (!body.awake) {
        if (length(force) * body.inverseMass < 0.5f * length(world.gravity())) return;
        world.wake(id);
    }
    body.force += force;
}

namespace {
// Whether what rested in the field may start to move.
bool differs(const ForceField& a, const ForceField& b) {
    return a.type != b.type || a.everywhere != b.everywhere || a.layers != b.layers || a.acceleration != b.acceleration || a.falloff != b.falloff ||
           !(a.pose.position == b.pose.position) || !(a.pose.rotation == b.pose.rotation) || !(a.velocity == b.velocity) || a.density != b.density ||
           a.drag != b.drag || a.strength != b.strength || a.range != b.range || a.radius != b.radius || a.inward != b.inward || a.lift != b.lift;
}
} // namespace

ForceFields::Region ForceFields::regionOf(const ForceField& f) {
    if (f.everywhere) return {{}, true};
    Aabb box = f.volume.bounds(f.pose);
    for (const Wave& wave : f.waves) box.max.y += f.type == ForceField::Type::Fluid ? abs(wave.height) * (1.0f + 1.3f * wave.variation) : 0.0f;
    return {box, false};
}

void ForceFields::apply(World& world, f32 dt) {
    time += dt;
    if (dt <= 0.0f) return;
    for (Slot& slot : m_fields) {
        const bool acts = slot.used && slot.field.enabled;
        if (acts == slot.applied && (!acts || !differs(slot.field, slot.last))) continue;
        if (slot.applied) m_left.push(regionOf(slot.last));
        if (acts) m_left.push(regionOf(slot.field));
        slot.applied = acts;
        slot.last = slot.field;
    }
    for (const Region& region : m_left) {
        Array<BodyId> found;
        if (region.everywhere) {
            world.forEachBody([&](BodyId id, const Body& body) {
                if (!body.awake && body.type == BodyType::Dynamic) found.push(id);
            });
        } else {
            QueryFilter filter;
            filter.statics = filter.kinematics = false;
            world.overlapBounds(region.box, [&](BodyId id) { found.push(id); }, filter);
        }
        for (const BodyId id : found) world.wake(id);
    }
    m_left.clear();
    if (m_count == 0) return;
    for (Slot& slot : m_fields) {
        const ForceField& f = slot.field;
        if (!slot.used || !f.enabled) continue;
        if (f.type == ForceField::Type::Fluid) slot.waves = wavesOf(f), slot.wavesTime = time;
        const WaveField& waves = slot.waves;
        auto act = [&](BodyId id) {
            Body& body = world.body(id);
            if (body.type != BodyType::Dynamic || body.trigger || body.inverseMass <= 0.0f || (body.filter.layers & f.layers) == 0) return;
            if (f.type == ForceField::Type::Wind) {
                if (body.floats && (f.everywhere || insideShape(f.volume, f.pose, body.centerOfMass()))) applyWind(world, f, id, dt);
                return;
            }
            if (!body.awake) {
                if (!changing(f)) return;
                world.wake(id);
            }
            if (f.type == ForceField::Type::Fluid) {
                if (body.floats && !dryAt(body.centerOfMass())) applyFluid(world, f, waves, id, dt);
                return;
            }
            const Vec3 field = fieldAt(f, body.centerOfMass() + body.velocity * (0.5f * dt)); // halfway: keeps orbits closed
            body.force += f.acceleration ? field * body.mass() : field;
        };
        if (f.everywhere) {
            world.forEachBody([&](BodyId id, const Body&) { act(id); });
            continue;
        }
        const Aabb box = regionOf(f).box;
        QueryFilter filter;
        filter.statics = filter.kinematics = false;
        Array<BodyId> found; // (waking changes the tree)
        world.overlapBounds(box, [&](BodyId id) { found.push(id); }, filter);
        for (const BodyId id : found) act(id);
    }
}

Vec3 ForceFields::windAt(Vec3 position) const {
    Vec3 sum{};
    for (const Slot& slot : m_fields) {
        const ForceField& f = slot.field;
        if (!slot.used || !f.enabled || f.type != ForceField::Type::Wind) continue;
        if (f.everywhere || insideShape(f.volume, f.pose, position)) sum += airSpeed(f, position);
    }
    return sum;
}

bool ForceFields::fluidAt(Vec3 position, f32& surfaceHeight, Vec3* flow) const {
    bool found = false;
    for (const Slot& slot : m_fields) {
        const ForceField& f = slot.field;
        if (!slot.used || !f.enabled || f.type != ForceField::Type::Fluid) continue;
        const f32 level = levelAtRest(f) + (slot.wavesTime == time ? slot.waves : wavesOf(f)).heightAt({position.x, position.z});
        if (!f.everywhere) {
            const Aabb box = f.volume.bounds(f.pose);
            // Waves reach above the volume.
            if (!insideShape(f.volume, f.pose, Vec3{position.x, min(position.y, box.max.y - 1e-3f), position.z})) continue;
        }
        if (found && level <= surfaceHeight) continue;
        found = true;
        surfaceHeight = level;
        if (flow) *flow = f.velocity;
    }
    return found;
}

void ForceFields::setDry(Span<const DryPlace> places) {
    m_dry.clear();
    for (const DryPlace& place : places) m_dry.push(place);
}

bool ForceFields::dryAt(Vec3 position) const {
    for (const DryPlace& place : m_dry) {
        if (place.contains(position)) return true;
    }
    return false;
}

Vec3 ForceFields::accelerationAt(Vec3 position) const {
    Vec3 sum{};
    for (const Slot& slot : m_fields) {
        const ForceField& f = slot.field;
        if (slot.used && f.enabled && f.acceleration && f.type >= ForceField::Type::Directional) sum += fieldAt(f, position);
    }
    return sum;
}

// --- Explosions -------------------------------------------------------------------------------------------

u32 explode(World& world, const ExplosionDesc& desc, FunctionRef<void(BodyId, Vec3 impulse)> visit) {
    struct Hit {
        BodyId body;
        Vec3 position;
    };
    Array<Hit> hits;
    QueryFilter filter = desc.filter;
    filter.statics = filter.kinematics = false;
    // The parts of the bodies next to the center.
    world.overlap(Shape::makeSphere(desc.radius), Pose{desc.center, {}}, [&](const OverlapHit& hit) {
        for (const Hit& h : hits) {
            if (h.body == hit.body) return;
        }
        hits.push({hit.body, hit.position});
    }, filter);
    QueryFilter walls;
    walls.dynamics = walls.kinematics = false;
    u32 count = 0;
    for (const Hit& hit : hits) {
        const Body& body = world.body(hit.body);
        const Vec3 middle = body.centerOfMass();
        const Vec3 to = middle - desc.center;
        const f32 distance = length(to);
        Vec3 direction = distance > 1e-4f ? to / distance : Vec3{0, 1, 0};
        // As if the body were a ball of its size.
        const f32 near = max(distance - 0.5f * length(body.bounds.max - body.bounds.min) * 0.6f, 0.0f);
        const f32 fade = 1.0f - near / desc.radius;
        if (fade <= 0.0f) continue;
        RayHit wall;
        if (desc.shadowed && distance > 1e-3f && world.raycast(desc.center, direction, distance, wall, walls)) continue;
        const f32 area = silhouetteArea(body.shape, body.pose(), direction);
        const f32 size = min(desc.strength * fade * fade * area, desc.maxSpeed * body.mass());
        direction = normalize(direction + Vec3{0, desc.lift, 0});
        const Vec3 impulse = direction * size;
        // A little off the middle: things tumble.
        world.applyImpulseAt(hit.body, impulse, lerp(middle, hit.position, 0.3f));
        visit(hit.body, impulse);
        ++count;
    }
    return count;
}

} // namespace nt::physics
