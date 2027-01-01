#pragma once

#include "FaceShape.h"

// Tools for what is made for a face by the program: FaceParts.cpp, FaceEars.cpp, FaceTeeth.cpp
namespace nt::packs::models::face {

inline constexpr f32 kSides[] = {1.0f, -1.0f};

// The skin of the head as it was modeled, where somebody looks at it
class Skin {
public:
    explicit Skin(const Making& making);
    // Only triangles near this box are asked from now on
    void near(Vec3 low, Vec3 high);
    bool hit(Vec3 from, Vec3 way, Spot& spot) const;
    const geometry::Mesh* mesh() const { return m_mesh; }

private:
    asset::AssetHandle<runtime::Model> m_file;
    const geometry::Mesh* m_mesh = nullptr;
    Array<u32> m_some;
};

// Triangles that are put together point by point; all move with the head
struct Clay {
    geometry::Mesh mesh;
    u16 joint = 0;

    explicit Clay(const Making& making);
    u32 point(Vec3 at, Vec3 out, Vec2 uv, Vec3 shade);
    u32 point(Vec3 at, Vec3 out, Vec2 uv, f32 shade) { return point(at, out, uv, Vec3(shade)); }
    // Rows of `wide` points from `first` on; seen from the side where the first row is above and the points go to the right. closed: the last point of a row joins the first
    void sheet(u32 first, u32 wide, u32 rows, bool turned, bool closed = false);
    // All after this triangle become a part with this material
    void part(u32 material);
    // Normals from the triangles, for the points from `first` on
    void light(u32 first);
    // A round thing along a line of points, closed at its end: horns, teeth, tusks. The radius of each point; `flat` makes it thinner towards `across`
    void tube(Span<const Vec3> way, Span<const f32> radii, u32 sides, Vec3 across, f32 flat, Span<const Vec3> shades);

private:
    u32 m_done = 0; // indices that belong to a part already
};

bool hasFace(const Making& making);
u32 hatBits(const Making& making); // Wear, of all that is worn
// What skin is painted with: as the skin says, or plain
render::MaterialId skinMaterial(const Making& making, StringView kind, StringView node, const char* named);

void addEars(const Making& making, const Shaper& shaper, Array<Grown>& grown);
void addMouth(const Making& making, const Shaper& shaper, Array<Grown>& grown);
void addCrest(const Making& making, const Shaper& shaper, Array<Grown>& grown);
bool onDragonEar(const Making& making, f32 side, f32 t, EarSpot& spot);

} // namespace nt::packs::models::face
