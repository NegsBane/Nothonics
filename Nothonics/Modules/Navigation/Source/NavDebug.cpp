#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavDebug.h>

#include "Plane.h"

namespace nt::navigation {
namespace {

constexpr Vec4 kBorder{1.0f, 0.15f, 0.1f, 1.0f}, kSeam{0.6f, 0.2f, 0.9f, 1.0f}, kLink{0.1f, 0.9f, 0.9f, 1.0f}, kClosed{0.4f, 0.4f, 0.4f, 1.0f}, kObstacle{1.0f, 0.5f, 0.1f, 1.0f};

Vec4 areaColor(u32 area) {
    if (area == 0) return {0.1f, 0.4f, 0.8f, 0.6f};
    // Hues that are far apart.
    const f32 hue = static_cast<f32>(area) * 0.618034f;
    const auto part = [&](f32 shift) { return saturate(abs(fract(hue + shift) * 6.0f - 3.0f) - 1.0f); };
    return {part(0.0f), part(2.0f / 3.0f), part(1.0f / 3.0f), 0.6f};
}

void circle(NavDrawer& drawer, Vec3 center, f32 radius, Vec4 color) {
    constexpr u32 kSides = 16;
    Vec3 last = center + Vec3{radius, 0, 0};
    for (u32 i = 1; i <= kSides; ++i) {
        const f32 angle = kTwoPi * static_cast<f32>(i) / static_cast<f32>(kSides);
        const Vec3 next = center + Vec3{cos(angle) * radius, 0, sin(angle) * radius};
        drawer.line(last, next, color);
        last = next;
    }
}

void arrow(NavDrawer& drawer, Vec3 from, Vec3 to, Vec4 color) {
    drawer.line(from, to, color);
    const Vec3 way = to - from, side = rightOf(way) * 0.15f;
    if (lengthSquared(way) < 1e-6f) return;
    drawer.line(to, to - way * 0.3f + side, color);
    drawer.line(to, to - way * 0.3f - side, color);
}

} // namespace

void draw(NavDrawer& drawer, const NavWorld& world, const NavDrawOptions& options) {
    const Vec3 lift{0, options.lift, 0};
    const auto isNear = [&](Vec3 a, Vec3 b) {
        const Vec3 way = b - a;
        const f32 t = clamp(dot(options.viewer - a, way) / max(lengthSquared(way), 1e-12f), 0.0f, 1.0f);
        return length(a + way * t - options.viewer) <= options.distance;
    };
    for (u32 t = 0; t < world.tileCount(); ++t) {
        const NavMesh* tile = world.tile(t);
        if (!tile) continue;
        const Vec3 nearest = nt::min(nt::max(options.viewer, tile->bounds().min), tile->bounds().max);
        if (length(nearest - options.viewer) > options.distance) continue;
        for (u32 i = 0; i < tile->polygons().size(); ++i) {
            const u32 polygon = NavWorld::polygonAt(t, i), count = world.cornerCount(polygon);
            const Vec4 color = areaColor(world.area(polygon));
            for (u32 e = 0; e < count; ++e) {
                const Vec3 a = world.corner(polygon, e), b = world.corner(polygon, e + 1);
                if (!isNear(a, b)) continue;
                const u32 other = tile->neighbors()[tile->polygons()[i].first + e];
                if (other != NavMesh::kNone) {
                    if (options.polygons && other > i) drawer.line(a + lift, b + lift, color);
                    continue;
                }
                // What is open of the edge. Its connections can be in any order.
                f32 at = 0.0f;
                while (at < 1.0f) {
                    f32 until = 1.0f, end = at;
                    world.forEachConnection(polygon, [&](const NavConnection& way) {
                        if (way.link.valid() || way.edge != e) return;
                        if (way.from <= at + 1e-3f) end = max(end, way.to);
                        else until = min(until, way.from);
                    });
                    if (end > at + 1e-3f) {
                        if (options.tiles) drawer.line(lerp(a, b, at) + lift, lerp(a, b, end) + lift, kSeam);
                        at = end > 1.0f - 1e-3f ? 1.0f : end;
                    } else {
                        if (options.borders) drawer.line(lerp(a, b, at) + lift, lerp(a, b, until) + lift, kBorder);
                        at = until;
                    }
                }
            }
        }
    }
    if (options.links) {
        world.forEachLink([&](Handle handle, const NavLink& link) {
            if (!isNear(link.from, link.to)) return;
            const Vec4 color = world.linkEnabled(handle) && link.fromPolygon != NavMesh::kNone && link.toPolygon != NavMesh::kNone ? kLink : kClosed;
            // An arc, so that jumps in both directions and doors look different from the ground.
            constexpr u32 kPieces = 8;
            const f32 rise = min(length(link.to - link.from) * 0.25f, 1.0f);
            const auto at = [&](u32 i) {
                const f32 s = static_cast<f32>(i) / static_cast<f32>(kPieces);
                return lerp(link.from, link.to, s) + Vec3{0, 4.0f * s * (1.0f - s) * rise + options.lift, 0};
            };
            for (u32 i = 0; i < kPieces; ++i) {
                if (i + 1 == kPieces || (i == 0 && link.twoWay)) arrow(drawer, at(i == 0 ? 1 : i), at(i == 0 ? 0 : i + 1), color);
                else drawer.line(at(i), at(i + 1), color);
            }
            circle(drawer, link.from + lift, link.radius, color);
            circle(drawer, link.to + lift, link.radius, color);
        });
    }
    if (options.obstacles) {
        world.forEachObstacle([&](const NavObstacle& obstacle) {
            const Vec4 color = obstacle.area == NavObstacle::kBlocked ? kObstacle : areaColor(obstacle.area);
            for (u32 i = 0; i < obstacle.count; ++i) {
                const Vec2 a = obstacle.corners[i], b = obstacle.corners[(i + 1) % obstacle.count];
                if (!isNear({a.x, obstacle.bottom, a.y}, {b.x, obstacle.top, b.y})) continue;
                drawer.line({a.x, obstacle.bottom, a.y}, {b.x, obstacle.bottom, b.y}, color);
                drawer.line({a.x, obstacle.top, a.y}, {b.x, obstacle.top, b.y}, color);
                drawer.line({a.x, obstacle.bottom, a.y}, {a.x, obstacle.top, a.y}, color);
            }
        });
    }
}

void draw(NavDrawer& drawer, const NavPath& path, Vec4 color, f32 lift) {
    const Vec3 up{0, lift, 0};
    for (u32 i = 1; i < path.points.size(); ++i) {
        drawer.line(path.points[i - 1].position + up, path.points[i].position + up, path.points[i - 1].link.valid() ? kLink : color);
        circle(drawer, path.points[i].position + up, 0.08f, color);
    }
}

void draw(NavDrawer& drawer, const Crowd& crowd, bool paths, f32 lift) {
    const Vec3 up{0, lift, 0};
    crowd.forEach([&](AgentId, const Agent& agent) {
        constexpr Vec4 kColors[] = {{0.5f, 0.5f, 0.5f, 1}, {0.9f, 0.9f, 0.2f, 1}, {0.2f, 0.6f, 1.0f, 1}, kLink, {0.2f, 0.8f, 0.3f, 1}, {1.0f, 0.2f, 0.1f, 1}}; // by state
        circle(drawer, agent.position + up, agent.desc.radius, kColors[static_cast<u32>(agent.state)]);
        arrow(drawer, agent.position + up, agent.position + up + agent.wanted * 0.5f, {0.6f, 0.6f, 0.6f, 1.0f});
        arrow(drawer, agent.position + up, agent.position + up + agent.velocity * 0.5f, {0.2f, 1.0f, 0.3f, 1.0f});
        if (!paths || (agent.state != AgentState::Walking && agent.state != AgentState::OnLink)) return;
        Vec3 last = agent.position;
        for (u32 i = agent.corner; i < agent.path.points.size(); ++i) {
            drawer.line(last + up, agent.path.points[i].position + up, {1.0f, 0.8f, 0.1f, 0.5f});
            last = agent.path.points[i].position;
        }
    });
}

void draw(NavDrawer& drawer, const GridMap& map, const FlowField& field, Vec3 origin, f32 cellSize) {
    for (u32 y = 0; y < map.height(); ++y) {
        for (u32 x = 0; x < map.width(); ++x) {
            const Vec2 middle{static_cast<f32>(x) + 0.5f, static_cast<f32>(y) + 0.5f}, direction = field.empty() ? Vec2{} : field.direction(middle);
            const Vec3 center = origin + Vec3{middle.x, 0, middle.y} * cellSize, half = Vec3{direction.x, 0, direction.y} * (cellSize * 0.35f);
            if (map.cost({static_cast<i32>(x), static_cast<i32>(y)}) == GridMap::kBlocked) {
                const f32 h = cellSize * 0.5f;
                drawer.line(center + Vec3{-h, 0, -h}, center + Vec3{h, 0, h}, kBorder);
                drawer.line(center + Vec3{-h, 0, h}, center + Vec3{h, 0, -h}, kBorder);
            } else if (lengthSquared(half) > 0.0f) {
                arrow(drawer, center - half, center + half, kLink);
            } else {
                circle(drawer, center, cellSize * 0.2f, kSeam);
            }
        }
    }
}

} // namespace nt::navigation
