#pragma once

#include <Nothonics/Geometry/Model.h>
#include <Nothonics/Navigation/NavWorld.h>
#include <Nothonics/Packs/Models/Houses.h>

namespace nt::packs::models {

// What the files of a building say about going into it, in its own space.
struct HouseShape {
    struct Leaf {
        Name name;
        Vec3 middle{};   // of the opening, on its floor. (Leaves are not turned while they are shut.)
        f32 side = 1.0f; // which way it turns to open
    };
    struct Rungs {
        Vec3 foot{}, top{};
    };
    navigation::NavWorld ways{navigation::NavWorldDesc{.agentRadius = 0.3f}};
    Array<Leaf> leaves;
    Array<Rungs> ladders;
    Array<Vec3> floors; // where the nodes floor0, floor1 ... are
    u32 reached = 0;     // so many of them can be reached from the street
};

// outside, inside and solid are the three files of the model; those that are not there are empty.
bool readHouse(u32 kind, u32 version, const geometry::ModelData& outside, const geometry::ModelData& inside, const geometry::ModelData& solid, HouseShape& out);

} // namespace nt::packs::models
