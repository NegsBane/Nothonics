#pragma once

// Navigation as lines. The module draws nothing itself: pass a drawer that forwards the lines, for example to
// render::DebugDraw.

#include <Nothonics/Navigation/Crowd.h>
#include <Nothonics/Navigation/Grid.h>

namespace nt::navigation {

class NavDrawer {
public:
    virtual ~NavDrawer() = default;
    // color: linear RGBA.
    virtual void line(Vec3 a, Vec3 b, Vec4 color) = 0;
};

struct NavDrawOptions {
    bool polygons = true; // edges inside of the ground, in the color of its area
    bool borders = true;  // where the ground ends
    bool tiles = false;   // where tiles meet
    bool links = true;
    bool obstacles = true;
    f32 lift = 0.05f;     // above the ground
    // Only what is near this point.
    Vec3 viewer{};
    f32 distance = 60.0f;
};

void draw(NavDrawer& drawer, const NavWorld& world, const NavDrawOptions& options = {});
void draw(NavDrawer& drawer, const NavPath& path, Vec4 color = {1.0f, 0.8f, 0.1f, 1.0f}, f32 lift = 0.1f);
// Agents as circles with their velocities (green) and the ones they want (gray). paths: the ways that are left.
void draw(NavDrawer& drawer, const Crowd& crowd, bool paths = true, f32 lift = 0.1f);
// An arrow in every cell. origin: of cell (0, 0) in the world; y counts along z.
void draw(NavDrawer& drawer, const GridMap& map, const FlowField& field, Vec3 origin, f32 cellSize);

} // namespace nt::navigation
