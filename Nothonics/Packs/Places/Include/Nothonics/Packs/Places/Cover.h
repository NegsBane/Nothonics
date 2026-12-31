#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>

// What grows and lies between the trees: turf, drifts of flowers, ferns, reeds, young trees, fallen wood, stones. There are
// thousands of them around whoever travels, so they are no entities: nobody bumps into them, and they go again in the distance.
// Plants stand as they do outside: in drifts and patches, thick under trees and thin on roads, each kind where it likes it.
//
//   Cover cover;  cover.create(engine, kit.library);
//   each frame:   cover.update(feet, [&](f32 x, f32 z, Site& site) { return land.site(x, z, site); });
//
// Land has one of its own. A town tells its plants and animals about its ground in the same words.
namespace nt::packs::places {

enum class Biome : u8; // Land.h

// What the ground is like at one point, for whatever wants to grow or live there
struct Site {
    Biome biome{};
    f32 height = 0.0f;  // of the ground, m
    Vec2 slope{};       // how much it rises to the east and to the south, m per m
    f32 water = 99.0f;  // m to the next river, pond or sea; 0: in it
    f32 surface = 0.0f; // how high that water stands, m
    f32 road = 99.0f;   // m to the next road or pavement; 0: on it
    f32 floor = 99.0f;  // m to the next floor that somebody laid: no plant is so wide that it reaches over it
    f32 verge = 99.0f;  // m to the edge of a path or a square through the grass: tufts come up along it, and they may lean over it
    f32 woods = 0.0f;   // how close the trees stand: 0 open country, 1 deep forest
    f32 snow = 0.0f;    // how much lies, 0 to 1
    bool free = false;  // something can grow or stand here: no sea, no house, nothing built
};
// False: nothing is known about that point yet
using SiteOf = FunctionRef<bool(f32 x, f32 z, Site& site)>;

class Cover {
public:
    void create(runtime::Engine& engine, models::ModelLibrary& library);
    void clear(); // before the library lets go of its materials
    // Each frame: grows a little of what is missing around `seen`, and takes away what is far
    void update(Vec3 seen, SiteOf site);
    void renew(); // the ground has changed everywhere: snow fell
    void renew(Vec3 at, f32 far); // only within so many meters of a point: something was built or cleared there
    f32 reach = 66.0f; // m: how far plants are seen
    f32 turf = 36.0f;  // m: how far the smallest ones are, grass above all
    f32 density = 1.0f; // of everything: less for slow machines
    u32 shown() const { return m_shown; }         // plants that are drawn now
    // Patches that the last update() grew, and plants whose models are still on their way. 0: all that is seen is there
    u32 growing() const { return m_growing; }
    u32 triangles() const { return m_triangles; } // of all of them, before the engine leaves out what is not seen

    // One plant of a patch
    struct Plant {
        u16 kind = 0;     // see kindName()
        u8 version = 1;
        u8 tone = 0;      // 0 green, 1 dry; of flowers: one of four colors
        bool small = false; // one of the many that are only near
        Vec3 at{};
        f32 yaw = 0.0f, scale = 1.0f;
        Vec2 slope{};     // it lies on the ground as that falls
    };
    static constexpr f32 kPatch = 12.0f; // m
    // What grows on the patch (x, z), always the same for the same ground. turf: the many small ones; rest: all others.
    // Without an engine: for tests, and for whoever draws plants in another way.
    static void grow(i32 x, i32 z, bool turf, bool rest, f32 density, SiteOf site, Array<Plant>& out);
    static const char* kindName(u32 kind); // "Plants/Fern"

private:
    struct Sort { // one version of one kind in one color
        asset::AssetHandle<runtime::Model> model;
        Array<render::MaterialId> looks;
        bool asked = false;
    };
    struct Patch {
        i32 x = 0, z = 0;
        bool turf = false;              // has its small ones
        Array<Plant> waiting;           // their models are on the way
        Array<render::InstanceId> small, large;
        u32 count[2]{}, triangles[2]{};  // of the large and of the small ones that are drawn
    };
    Sort& sort(const Plant& plant);
    bool show(Patch& patch, const Plant& plant); // false: not yet
    void drop(Patch& patch, bool small);

    runtime::Engine* m_engine = nullptr;
    models::ModelLibrary* m_library = nullptr;
    Array<Sort> m_sorts;
    Array<UniquePtr<Patch>> m_patches;
    u32 m_shown = 0, m_triangles = 0, m_growing = 0;
};

} // namespace nt::packs::places
