#pragma once

#include <Nothonics/Packs/Places/Land.h>

// The far country around a place under the sky. A town stands on level ground that ends where one leaves it; beyond that
// the land rolls on, rises into hills with woods on them and into mountains at the horizon, or falls to the sea, as the
// country is in each direction. Nobody gets there: it has no bodies. It is a few things to draw (the ground, all its
// trees in one mesh with a part for each sort of leaves, the sea if there is one), it stands still, and fog, rain, night and snow come over it as over all else.
//
//   BackdropPlan plan;
//   plan.low = {0, 0, 0}, plan.high = {width * kCell, 0, height * kCell}, plan.seed = 7;
//   plan.all(Biome::Forest);
//   for (u32 way = 1; way <= 3; ++way) plan.country[0][way] = Biome::Ocean; // the sea to the east
//   Backdrop far;  far.build(engine, kit, plan);
//   each frame:    far.update();
//   far.snow(1.0f);                                                          // winter has come
//
// The same plan gives the same country. PlacePlan::beyond should be the plan's apron: so far the place's own ground goes,
// and the country comes up through it a little before its rim, so that no edge is seen. Plants of the place can grow on
// where it is still level (`level`).
namespace nt::packs::places {

struct BackdropPlan {
    Vec3 low{}, high{};        // of the place: nothing of the backdrop is between them
    f32 apron = 30.0f;         // m of ground around the place that is the place's own: the country comes up through its rim
    u32 seed = 1;
    Ground ground = Ground::Grass; // what the apron is of, and with which luck PlaceKit::ground was asked for it: the country
    u32 groundLuck = 0;            // begins with the same
    f32 snow = 0.0f;           // how much lies, 0 to 1
    // What the country is like: where the place stands, and in eight directions from it (from the north on, clockwise, as
    // LandTile::road) nearby, farther away and at the horizon
    Biome here = Biome::Grass;
    Biome country[3][8] = {};
    void all(Biome biome) {
        here = biome;
        for (auto& ring : country) {
            for (Biome& way : ring) way = biome;
        }
    }
};

class Backdrop {
public:
    static constexpr f32 kReach = 1000.0f; // m beyond the place
    static constexpr f32 kSeaLevel = -0.45f;

    void build(runtime::Engine& engine, PlaceKit& kit, const BackdropPlan& plan);
    void clear(); // before the kit lets go of its materials
    bool built() const { return m_built; }
    void update();        // each frame: the pictures of the ground come by and by
    void snow(f32 much);  // the country turns white or green; PlaceKit::frost has the trees
    u32 coming() const;   // pictures of the ground that have not arrived
    // On the level ground of the place, where its own plants grow: not where the country has begun to rise or fall
    bool level(f32 x, f32 z) const { return m_built && levelAt(m_plan, x, z); }
    u32 draws() const { return m_draws; } // things that are drawn for it

    // What it is made of, without an engine: the same for the same plan.
    // How far a point lies outside the place, m; 0: within it
    static f32 beyond(const BackdropPlan& plan, f32 x, f32 z);
    // Whether the ground there is still level with the place: so it is for some sixty meters around it, and less far
    // where the sea is near
    static bool levelAt(const BackdropPlan& plan, f32 x, f32 z);
    // How high the country stands there, m above the place's ground. Level out to the apron
    static f32 heightAt(const BackdropPlan& plan, f32 x, f32 z);
    // How much of the country there is of one kind, 0 to 1
    static f32 share(const BackdropPlan& plan, f32 x, f32 z, Biome biome);
    struct Tree {
        Vec3 at{};
        u32 kind = 0;    // see treeName()
        u32 version = 1;
        f32 size = 1.0f, yaw = 0.0f;
        u32 luck = 0;
    };
    static void trees(const BackdropPlan& plan, Array<Tree>& out);
    static const char* treeName(u32 kind); // "Trees/Oak"
    static u32 treeKinds();
    // How tall a tree of the table stands at size 1: for the test that says when the table is out of date
    static f32 treeTop(u32 kind, u32 version);

private:
    void paint(); // the layers of the ground, with the snow that lies now

    runtime::Engine* m_engine = nullptr;
    PlaceKit* m_kit = nullptr;
    BackdropPlan m_plan;
    bool m_built = false;
    terrain::Heightfield m_field;
    terrain::SplatMap m_layers;
    Array<u8> m_bare;  // the layers without snow
    Array<u8> m_white; // for each sample: how much of it snow can cover
    runtime::Entity m_ground, m_trees, m_sea;
    render::MeshId m_mesh = render::kInvalidMesh;
    u32 m_painted = 0; // bits of the layers whose pictures have arrived
    f32 m_snow = 0.0f;
    u32 m_draws = 0;
};

} // namespace nt::packs::places
