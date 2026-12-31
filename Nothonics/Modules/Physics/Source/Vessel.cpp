#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Vessel.h>

namespace nt::physics {

namespace {

constexpr f32 kWater = 1000.0f, kAir = 1.2f;
constexpr f32 kPush = 1.3f; // of a flat sail in the wind

// The part of an upright column under a level, from its lower end.
f32 wetPart(f32 low, f32 high, f32 level) { return saturate((level - low) / max(high - low, 0.02f)); }

Vec3 sailNormal(f32 angle) { return {-sin(angle), 0, -cos(angle)}; }

} // namespace

void makeFloatCells(const geometry::Mesh& hull, u32 across, u32 along, Array<FloatCell>& cells) {
    cells.clear();
    const Aabb box = hull.bounds();
    const Vec3 size = box.max - box.min;
    // Each cell is measured at a few places, so that narrow bows count for what they are.
    constexpr u32 kFine = 3;
    const Vec2 fine{size.x / static_cast<f32>(across * kFine), size.z / static_cast<f32>(along * kFine)};
    for (u32 z = 0; z < along; ++z) {
        for (u32 x = 0; x < across; ++x) {
            f32 volume = 0.0f, hit = 0.0f, low = 0.0f, high = 0.0f;
            Vec2 middle{};
            for (u32 k = 0; k < kFine * kFine; ++k) {
                const Vec2 at{box.min.x + (static_cast<f32>(x * kFine + k % kFine) + 0.503f) * fine.x, box.min.z + (static_cast<f32>(z * kFine + k / kFine) + 0.507f) * fine.y};
                f32 bottom = 1e9f, top = -1e9f;
                for (u32 t = 0; t + 2 < hull.indices.size(); t += 3) {
                    const Vec3 a = hull.positions[hull.indices[t]], b = hull.positions[hull.indices[t + 1]], c = hull.positions[hull.indices[t + 2]];
                    const f32 area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
                    if (abs(area) < 1e-9f) continue;
                    const f32 u = ((at.x - a.x) * (c.z - a.z) - (c.x - a.x) * (at.y - a.z)) / area, v = ((b.x - a.x) * (at.y - a.z) - (at.x - a.x) * (b.z - a.z)) / area;
                    if (u < 0.0f || v < 0.0f || u + v > 1.0f) continue;
                    const f32 y = a.y + (b.y - a.y) * u + (c.y - a.y) * v;
                    bottom = min(bottom, y), top = max(top, y);
                }
                if (top <= bottom) continue;
                volume += top - bottom, hit += 1.0f, low += bottom, high += top;
                middle += at;
            }
            if (hit == 0.0f || volume <= 0.0f) continue;
            FloatCell cell;
            cell.bottom = {middle.x / hit, low / hit, middle.y / hit};
            cell.height = (high - low) / hit;
            cell.area = fine.x * fine.y * hit;
            cells.push(cell);
        }
    }
}

void divideHolds(Array<FloatCell>& cells, u32 count) {
    f32 first = 1e9f, last = -1e9f;
    for (const FloatCell& cell : cells) first = min(first, cell.bottom.z), last = max(last, cell.bottom.z);
    for (FloatCell& cell : cells) cell.hold = min(static_cast<u32>((cell.bottom.z - first) / max(last - first, 1e-3f) * static_cast<f32>(count)), max(count, 1u) - 1);
}

Vessel::Vessel(World& world, BodyId id, const VesselDesc& desc) : m_world(world), m_body(id), m_desc(desc) {
    Body& body = world.body(id);
    body.floats = false;
    f32 displaced = 0.0f;
    u32 holds = 1;
    for (const FloatCell& cell : desc.cells) holds = max(holds, cell.hold + 1);
    m_holds.resize(holds);
    for (const FloatCell& cell : desc.cells) {
        const f32 volume = cell.area * cell.height;
        m_volume += volume;
        m_holds[cell.hold].room += volume * desc.permeability;
        displaced += volume * wetPart(cell.bottom.y, cell.bottom.y + cell.height, desc.waterline);
    }
    m_heft = body.mass() / max(displaced * kWater, 1e-3f);
    m_columns.resize(desc.cells.size());
    m_surface.resize(desc.cells.size());
    for (f32& s : m_surface) s = -1e9f;
    sails.resize(desc.sails.size());
}

void Vessel::addHole(Vec3 at, f32 area) {
    if (area <= 0.0f) return;
    for (VesselHole& hole : m_holes) {
        if (distance(hole.at, at) > 0.5f) continue;
        hole.at = lerp(hole.at, at, area / (hole.area + area));
        hole.area += area;
        return;
    }
    m_holes.push({at, area});
}

f32 Vessel::closeHole(Vec3 at, f32 area, f32 reach) {
    f32 closed = 0.0f;
    while (area - closed > 1e-5f) {
        u32 best = kMaxU32;
        f32 away = reach;
        for (u32 i = 0; i < m_holes.size(); ++i) {
            if (const f32 d = distance(m_holes[i].at, at); d < away) away = d, best = i;
        }
        if (best == kMaxU32) break;
        const f32 part = min(m_holes[best].area, area - closed);
        closed += part;
        m_holes[best].area -= part;
        if (m_holes[best].area < 1e-4f) m_holes.removeAt(best);
    }
    return closed;
}

void Vessel::addWater(u32 hold, f32 volume) { m_holds[hold].water = clamp(m_holds[hold].water + volume, 0.0f, m_holds[hold].room); }

void Vessel::repair(bool alsoDry) {
    m_holes.clear();
    if (!alsoDry) return;
    for (Hold& hold : m_holds) hold.water = 0.0f;
    m_sunk = false;
}

f32 Vessel::flooded() const {
    f32 water = 0.0f, room = 0.0f;
    for (const Hold& hold : m_holds) water += hold.water, room += hold.room;
    return room > 0.0f ? water / room : 0.0f;
}

// How high so much water stands in a hold, as the ship lies now.
f32 Vessel::level() const {
    f32 highest = -1e9f;
    for (const Hold& hold : m_holds) {
        if (hold.water > 0.0f) highest = max(highest, hold.level);
    }
    return highest;
}

f32 Vessel::levelFor(u32 hold, f32 water) const {
    f32 low = 1e9f, high = -1e9f;
    for (u32 i = 0; i < m_columns.size(); ++i) {
        if (m_desc.cells[i].hold == hold) low = min(low, m_columns[i].low.y), high = max(high, m_columns[i].high.y);
    }
    if (water <= 0.0f) return -1e9f;
    for (u32 k = 0; k < 18; ++k) {
        const f32 middle = (low + high) * 0.5f;
        f32 volume = 0.0f;
        for (u32 i = 0; i < m_columns.size(); ++i) {
            const FloatCell& cell = m_desc.cells[i];
            if (cell.hold == hold) volume += cell.area * cell.height * m_desc.permeability * wetPart(m_columns[i].low.y, m_columns[i].high.y, middle);
        }
        (volume < water ? low : high) = middle;
    }
    return (low + high) * 0.5f;
}

void Vessel::step(const ForceFields& fields, f32 dt) {
    if (!m_world.alive(m_body) || dt <= 0.0f) return;
    Body& body = m_world.body(m_body);
    const Pose pose = body.pose();
    const f32 gravity = length(m_world.gravity()) * body.gravityScale;
    const f32 heavy = body.mass(), density = kWater * m_heft;
    const Vec3 ahead = pose.rotation.rotate({0, 0, -1}), aside = pose.rotation.rotate({1, 0, 0}), up = pose.rotation.rotate({0, 1, 0});
    m_speed = dot(body.velocity, ahead);

    // --- What the water does: lift, and drag where it is wet
    for (u32 i = 0; i < m_columns.size(); ++i) {
        const FloatCell& cell = m_desc.cells[i];
        const Vec3 a = pose.toWorld(cell.bottom), b = pose.toWorld(cell.bottom + Vec3{0, cell.height, 0});
        m_columns[i] = a.y <= b.y ? Column{a, b} : Column{b, a};
    }
    for (u32 h = 0; h < m_holds.size(); ++h) m_holds[h].level = levelFor(h, m_holds[h].water);
    const f32 cellMass = heavy / max(m_volume, 1e-3f); // of the ship, for each m^3 of the hull
    f32 wet = 0.0f, mean = 0.0f, below = 0.0f;
    if (m_desc.steady > 0.0f) {
        for (u32 i = 0; i < m_columns.size(); ++i) {
            const Vec3 middle = (m_columns[i].low + m_columns[i].high) * 0.5f;
            if (f32 height = 0.0f; fields.fluidAt({middle.x, m_columns[i].low.y, middle.z}, height)) mean += height * m_desc.cells[i].area, below += m_desc.cells[i].area;
        }
        mean = below > 0.0f ? mean / below : 0.0f;
    }
    for (u32 i = 0; i < m_columns.size(); ++i) {
        const FloatCell& cell = m_desc.cells[i];
        const Column& column = m_columns[i];
        const f32 volume = cell.area * cell.height;
        const Vec3 middle = (column.low + column.high) * 0.5f;
        f32 surface = -1e9f;
        Vec3 flow{};
        const bool any = fields.fluidAt({middle.x, column.low.y, middle.z}, surface, &flow);
        if (any && m_desc.steady > 0.0f) surface = lerp(surface, mean, min(m_desc.steady, 1.0f));
        const f32 before = m_surface[i];
        m_surface[i] = any ? surface : -1e9f;
        // The water that is in it
        if (const f32 full = wetPart(column.low.y, column.high.y, m_holds[cell.hold].level); full > 0.0f) {
            const Vec3 at = lerp(column.low, column.high, full * 0.5f);
            m_world.applyForceAt(m_body, {0, -density * gravity * volume * m_desc.permeability * full, 0}, at);
        }
        if (!any) continue;
        const f32 part = wetPart(column.low.y, column.high.y, surface);
        if (part <= 0.0f) continue;
        wet += part * volume;
        const Vec3 at = lerp(column.low, column.high, part * 0.5f);
        // The surface takes the hull along as it rises and falls.
        const f32 rises = before > -1e8f && part < 1.0f ? clamp((surface - before) / dt, -4.0f, 4.0f) : 0.0f;
        const Vec3 slip = body.velocityAt(at) - flow - Vec3{0, rises, 0};
        const f32 mass = cellMass * volume * part;
        const auto brake = [&](Vec3 way, f32 fast, f32 slow) {
            const f32 speed = dot(slip, way);
            // Never more than would stop it within the step
            return way * (-speed * mass * min(fast * abs(speed) + slow, 0.25f / dt));
        };
        const Vec3 force = brake(ahead, m_desc.dragAhead, m_desc.dragAheadSlow) + brake(aside, m_desc.dragAside, m_desc.dragAsideSlow) + brake(up, m_desc.dragUp, m_desc.dragUpSlow);
        m_world.applyForceAt(m_body, Vec3{0, density * gravity * volume * part, 0} + force, at);
    }
    m_submerged = m_volume > 0.0f ? wet / m_volume : 0.0f;
    const f32 swims = saturate(m_submerged * 6.0f);

    // Its weight acts low, where the ballast is
    const Vec3 heart = body.centerOfMass(), ballast = pose.toWorld(m_desc.ballast);
    m_world.applyTorque(m_body, cross(ballast - heart, Vec3{0, -heavy * gravity, 0}));

    if (m_desc.calms > 0.0f) {
        const Vec3 tips = body.angularVelocity - up * dot(body.angularVelocity, up);
        body.angularVelocity -= tips * (1.0f - exp(-m_desc.calms * swims * dt));
    }

    // --- What the crew does
    if (swims > 0.0f) {
        const f32 turn = clamp(rudder, -1.0f, 1.0f), bite = m_desc.rudderPower * m_speed * abs(m_speed) + m_desc.rudderSlow * clamp(m_speed, -1.0f, 1.0f);
        // Pushed to the right at the stern, the bow goes to the left.
        m_world.applyForceAt(m_body, aside * (turn * bite * heavy * swims), pose.toWorld(m_desc.rudderAt));
        if (push != 0.0f) m_world.applyForceAt(m_body, ahead * (push * heavy * swims), Vec3{ballast.x, ballast.y, ballast.z});
    }

    // --- What the wind does
    m_wind = {};
    for (u32 i = 0; i < sails.size() && i < m_desc.sails.size(); ++i) {
        const SailDesc& desc = m_desc.sails[i];
        Sail& sail = sails[i];
        sail.angle = clamp(sail.angle, -desc.mostAngle, desc.mostAngle);
        const Vec3 center = pose.toWorld(desc.center);
        const Vec3 felt = fields.windAt(center) - body.velocityAt(center);
        m_wind += felt / static_cast<f32>(sails.size());
        const f32 area = desc.area * saturate(sail.set) * saturate(sail.whole);
        const Vec3 normal = pose.rotation.rotate(sailNormal(sail.angle));
        const f32 through = dot(felt, normal);
        sail.force = {};
        if (area <= 0.0f || (m_sunk && m_submerged > 0.95f)) continue;
        // From behind it fills; from ahead the mast is in the way of it
        sail.force = normal * (0.5f * kAir * kPush * area * length(felt) * through * (through > 0.0f ? 1.0f : 0.6f));
        const Vec3 pushes = sail.force * (m_desc.windPower * m_heft);
        const Vec3 where = ballast + (center - ballast) - up * (dot(center - ballast, up) * (1.0f - m_desc.heeling));
        m_world.applyForceAt(m_body, pushes, where);
    }

    // --- Water that comes in, and goes out again
    m_inflow = 0.0f;
    f32 outside = 0.0f;
    const auto leak = [&](const VesselHole& hole) {
        const Vec3 at = pose.toWorld(hole.at);
        u32 which = 0;
        f32 nearest = 1e9f;
        for (u32 i = 0; i < m_columns.size(); ++i) {
            const Vec3 p = m_desc.cells[i].bottom;
            const f32 away = square(p.x - hole.at.x) + square(p.z - hole.at.z) * 4.0f;
            if (away < nearest) nearest = away, which = m_desc.cells[i].hold;
        }
        Hold& hold = m_holds[which];
        f32 surface = -1e9f;
        if (!fields.fluidAt(at, surface)) surface = -1e9f;
        const f32 half = clamp(sqrt(hole.area) * 0.5f, 0.05f, 0.6f);
        const auto passes = [&](f32 from, f32 to) { // m^3 per second from a level to a lower one
            const f32 open = saturate((from - (at.y - half)) / (2.0f * half)), head = from - max(to, at.y - half);
            return head > 0.0f ? 0.6f * hole.area * open * sqrt(2.0f * gravity * head) * m_desc.leaking : 0.0f;
        };
        const f32 in = surface > hold.level ? passes(surface, hold.level) : -passes(hold.level, surface);
        const f32 most = hold.room - hold.water, moved = clamp(in * dt, -hold.water, most);
        hold.water += moved;
        outside += moved;
    };
    for (const VesselHole& hole : m_holes) leak(hole);
    for (const VesselHole& hatch : m_desc.hatches) leak(hatch);
    m_inflow = outside / dt;
    for (u32 h = 0; h + 1 < m_holds.size(); ++h) {
        Hold &a = m_holds[h], &b = m_holds[h + 1];
        const f32 difference = max(a.level, -1e3f) - max(b.level, -1e3f);
        if (difference == 0.0f || (a.water <= 0.0f && b.water <= 0.0f)) continue;
        // (An empty hold has no level: it fills from the bottom.)
        const f32 flows = m_desc.bulkheadGaps * sqrt(2.0f * gravity * min(abs(difference), 2.0f)) * m_desc.leaking * dt;
        if (difference > 0.0f) {
            const f32 moved = min(min(flows, a.water * 0.05f), b.room - b.water);
            a.water -= moved, b.water += moved;
        } else {
            const f32 moved = min(min(flows, b.water * 0.05f), a.room - a.water);
            b.water -= moved, a.water += moved;
        }
    }
    if (pump > 0.0f) {
        for (Hold& hold : m_holds) hold.water = max(hold.water - pump * dt / static_cast<f32>(m_holds.size()), 0.0f);
    }
    for (Hold& hold : m_holds) hold.water = hold.water < 1e-4f ? 0.0f : hold.water;
    m_sunk = m_sunk || (m_submerged > 0.97f && flooded() > 0.6f);
}

f32 Vessel::bestAngle(u32 sail) const {
    if (sail >= m_desc.sails.size() || !m_world.alive(m_body)) return 0.0f;
    const Vec3 felt = conjugate(m_world.rotation(m_body)).rotate(m_wind);
    if (length(Vec2{felt.x, felt.z}) < 0.1f) return 0.0f;
    // Halfway between where the ship goes and where the wind goes: there the wind meets the most of the sail that points ahead.
    const f32 goes = atan2(-felt.x, -felt.z);
    return clamp(goes * 0.5f, -m_desc.sails[sail].mostAngle, m_desc.sails[sail].mostAngle);
}

f32 Vessel::trim() const {
    if (!m_world.alive(m_body)) return 0.0f;
    const Vec3 felt = conjugate(m_world.rotation(m_body)).rotate(m_wind);
    f32 has = 0.0f, could = 0.0f;
    for (u32 i = 0; i < sails.size() && i < m_desc.sails.size(); ++i) {
        const auto ahead = [&](f32 angle) {
            const Vec3 n = sailNormal(angle);
            return dot(felt, n) * -n.z * m_desc.sails[i].area * sails[i].whole;
        };
        has += ahead(sails[i].angle) * sails[i].set;
        could += max(ahead(bestAngle(i)), 0.0f);
    }
    return could > 1e-3f ? clamp(has / could, -1.0f, 1.0f) : 0.0f;
}

} // namespace nt::physics
