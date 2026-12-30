#include <Nothonics/Packs/Places/Place.h>

#include <Nothonics/Math/Scalar.h>

// What somebody looks at in a place, and where one stands to do something there.
namespace nt::packs::places {

using namespace runtime;

namespace {
Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }
i32 cellOf(f32 at) { return static_cast<i32>(floor(at / kCell)); }
} // namespace

// Bodies are asked as well (see lookedAt): this is for what has none yet, because its model is still on its way, and for what
// is thinner than it looks, as a tree by its trunk
f32 Place::standsHigh(i32 x, i32 y, Vec3 p) const {
    const u32 cell = m_plan.at(x, y);
    const Vec3 middle = at(x, y), off = flat(p - middle);
    if (hidden(cell)) return tall();
    if (homeAt(x, y)) return 0.0f; // whole houses have bodies
    const StringView name = placeCellName(cell);
    switch (whatIs(cell)) {
    case What::Wall:
        if (m_plan.inside || name == "rock" || name == "masonry" || name == "warped") return tall();
        return abs(off.x) < 0.3f || abs(off.z) < 0.3f ? tall() : 0.0f; // thin, in the middle of its cell
    case What::Door: {
        const Door* const door = const_cast<Place*>(this)->doorAt(x, y);
        const bool across = door ? door->across : false;
        if (abs(across ? off.x : off.z) > 0.3f) return 0.0f;
        return door && door->open > 0.5f && abs(across ? off.z : off.x) < 0.9f ? 0.0f : tall(); // one looks through it when it is open
    }
    case What::Thing: {
        if (name == "tree" || name == "ornamental_tree" || name == "pine" || name == "palm" || name == "fruit_tree") return length(off) < 0.6f ? 3.0f : 0.0f;
        const u32 kind = m_kit ? m_kit->kindFor(cell, luckOf(x, y)) : models::kNoKind;
        f32 high = 1.0f, wide = 0.8f;
        if (kind != models::kNoKind && models::versionsOf(kind) > 0) {
            const Aabb box = models::boundsOf(kind, 1);
            high = clamp(box.max.y, 0.4f, 3.0f), wide = clamp(0.5f * max(box.max.x - box.min.x, box.max.z - box.min.z), 0.5f, 1.4f);
        }
        Vec3 stands = middle;
        if (f32 yaw = 0.0f; leansOn(cell) && backed(x, y, yaw)) stands += Vec3{-sin(yaw), 0, -cos(yaw)} * 0.7f; // with its back to a wall
        return length(flat(p - stands)) < wide ? high : 0.0f;
    }
    default: return 0.0f;
    }
}

Place::Sight Place::lookedAt(Vec3 eye, Vec3 along, Vec3 around, f32 reach) const {
    Sight sight;
    if (!m_engine) return sight;
    along = normalize(along);
    // From beside the one it is about: what is between them and the eye does not count
    const f32 first = max(dot(around + Vec3{0, 1.2f, 0} - eye, along) - 0.3f, 0.0f);
    const Vec3 from = eye + along * first;
    constexpr f32 kStep = 0.1f;
    const u32 most = static_cast<u32>((reach + 8.0f) / kStep);
    Vec3 p = from;
    f32 far = 0.0f;
    bool ends = false;
    for (u32 i = 0; i < most && !ends; ++i) {
        const Vec3 next = from + along * (kStep * static_cast<f32>(i));
        if (length(flat(next - around)) > reach) break;
        p = next, far = kStep * static_cast<f32>(i);
        const i32 x = cellOf(p.x), y = cellOf(p.z);
        const f32 ground = floorAt(p, 0.0f), high = standsHigh(x, y, p);
        if (high > 0.0f && p.y < ground + high) sight.thing = ends = true;
        else if (p.y <= ground + 0.01f) ends = true;
    }
    // Whatever has a body on that way is what they look at
    if (far > 0.05f) {
        physics::QueryFilter filter;
        filter.kinematics = filter.dynamics = false, filter.layers = ~m_engine->unseenLayers;
        physics::RayHit hit;
        if (m_engine->physics().raycast(from, along, far, hit, filter) && hit.normal.y < 0.7f) {
            const Vec3 in = hit.position + along * 0.08f;
            if (length(in - from) < far - 0.05f) p = in, ends = sight.thing = true;
        }
    }
    if (!ends && along.y > 0.35f) return sight; // the sky
    // The farthest cell that way whose middle is still within reach
    const Vec3 back = flat(along) * (-0.25f / max(length(flat(along)), 1e-3f));
    for (u32 i = 0; i < 80; ++i) {
        const i32 x = cellOf(p.x), y = cellOf(p.z);
        if (m_plan.has(x, y) && length(flat(at(x, y) - around)) <= reach) return sight.x = x, sight.y = y, sight.at = p, sight;
        if (dot(p - around, back) > 0.0f) break; // behind them
        p += back, sight.thing = false;
    }
    sight.thing = false;
    return sight;
}

bool Gaze::update(const Place& place, Vec3 eye, Vec3 along, Vec3 around, f32 reach, f32 dt) {
    const Place::Sight seen = place.lookedAt(eye, along, around, reach);
    const bool first = m_first;
    m_first = false;
    if (seen == m_now) return m_now = seen, m_next = seen, m_since = 0.0f, false;
    if (first) return m_now = m_next = seen, true;
    // On the ground right beyond the border: it is still the one that it was
    if (m_now.x >= 0 && seen.x >= 0 && !m_now.thing && !seen.thing) {
        const Vec3 middle = place.at(m_now.x, m_now.y);
        if (max(abs(seen.at.x - middle.x), abs(seen.at.z - middle.z)) < 0.5f * kCell + kOver && length(flat(middle - around)) <= reach) return m_since = 0.0f, false;
    }
    m_since += dt;
    if (!(seen == m_next)) {
        m_next = seen;
        if (m_since < 2.0f * kRests) return false; // it goes over many cells: now and then one of them is told
    } else if (m_since < kRests) return false;
    m_now = m_next = seen, m_since = 0.0f;
    return true;
}

bool Place::beside(i32 x, i32 y, Vec3 from, Vec3& stands) const {
    if (open(x, y)) return stands = at(x, y), stands.y = floorAt(stands), true;
    const Vec3 middle = at(x, y);
    f32 least = 1e9f;
    for (i32 dy = -1; dy <= 1; ++dy) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            if ((dx == 0 && dy == 0) || !open(x + dx, y + dy) || whatIs(m_plan.at(x + dx, y + dy)) == What::Door) continue;
            // Not across a corner that two walls close
            if (dx != 0 && dy != 0 && !open(x + dx, y) && !open(x, y + dy)) continue;
            const Vec3 there = middle + Vec3{static_cast<f32>(dx), 0, static_cast<f32>(dy)} * (0.5f * kCell + 0.7f);
            const f32 off = length(flat(there - from)) + (dx != 0 && dy != 0 ? 1.5f : 0.0f);
            if (off < least) least = off, stands = there;
        }
    }
    if (least < 1e8f) stands.y = floorAt(stands);
    return least < 1e8f;
}

bool Place::course(Vec3 from, Vec3 to, Array<Vec3>& points, f32 radius) {
    constexpr u32 kAsks = 0xFFFFFFF0u; // a route of its own among those of people
    points.clear();
    if (!m_engine) return false;
    for (u32 i = m_routes.size(); i-- > 0;) { // it may have begun elsewhere
        if (m_routes[i].who == kAsks) m_routes[i] = move(m_routes.back()), m_routes.pop();
    }
    from.y = floorAt(from), to.y = floorAt(to);
    points.push(from);
    if (const i32 x = cellOf(to.x), y = cellOf(to.z); !open(x, y) && m_homes.at(to) == models::Houses::kNone) beside(x, y, from, to); // to what stands there
    Vec3 at = from;
    bool gets = false;
    for (u32 i = 0; i < 160 && !gets; ++i) {
        // From turn to turn. A way that no longer comes nearer has got stuck in a corner
        Vec3 next = way(kAsks, at, to, radius);
        next.y = floorAt(next);
        bool again = false;
        for (const Vec3& p : points) again = again || length(p - next) < 0.02f;
        if (again) break;
        at = next;
        points.push(at);
        gets = length(flat(at - to)) < 0.05f;
    }
    if (gets) return true;
    points.resize(1);
    points.push(to);
    return false;
}

} // namespace nt::packs::places
