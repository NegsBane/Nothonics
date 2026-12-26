#pragma once

#include <Nothonics/Navigation/PathFinder.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>

// Buildings that people go into: doors that open for them, ladders to climb, and ways through the rooms to every floor.
//
//   Houses houses;  houses.create(engine, library);
//   houses.add("Buildings/House", luck, Transform::fromTranslation({20, 0, 0}));
//   each frame:     library.update(seen); houses.update(dt, whereEverybodyStands);
//   somebody walks: if (const u32 house = houses.at(feet); house != Houses::kNone) houses.way(house, feet, goal, next);
//
// The library shows them, with rooms and furniture for whoever is near. Buildings may turn, but not lean or be scaled.
namespace nt::packs::models {

struct HouseShape;

class Houses {
public:
    static constexpr u32 kNone = 0xFFFFFFFFu;
    static constexpr f32 kAround = 1.0f; // so far beyond its walls a building still answers for those who stand there, m

    void create(runtime::Engine& engine, ModelLibrary& library);
    void clear(); // takes them all away

    // Any building with a shape to walk on; version 0: by chance. Its number, which stays until it is removed; kNone: there is no such kind.
    u32 add(u32 kind, u32 luck, const Transform& at, const Wish& wish = {});
    u32 add(StringView kind, u32 luck, const Transform& at, const Wish& wish = {}) { return add(findKind(kind), luck, at, wish); }
    void remove(u32 house);
    // Doors open for whoever stands near. walkers: their feet
    void update(f32 dt, Span<const Vec3> walkers);

    u32 count() const { return m_houses.size(); } // with those that were removed
    ecs::Entity entity(u32 house) const { return m_houses[house].entity; }
    bool ready(u32 house) const; // its ways are known: the files have arrived
    u32 at(Vec3 place) const;    // in which one that is, or beside its walls
    bool inside(Vec3 place) const; // between the walls of one, under its roof. (Not on a gallery)
    Vec3 gate(u32 house) const;  // outside, in front of the door, just beyond what at() finds
    bool crosses(Vec3 from, Vec3 to) const; // whether walls of a building may be between them
    // Where to go first on the way there. Both are in this building or in front of it. False: there is no way, or it is not known yet.
    bool way(u32 house, Vec3 from, Vec3 to, Vec3& next);
    // The floor somebody at that height stands on; the same height where there is none
    f32 floorAt(u32 house, Vec3 place) const;

private:
    struct House {
        ecs::Entity entity;
        u32 kind = kNoKind, version = 1;
        Transform at, back; // back: from the world to its own space
        Aabb box;
        asset::AssetHandle<HouseShape> shape;
        bool climbs = false;     // its ladders are there
        f32 open[4]{};           // its doors
    };
    runtime::Engine* m_engine = nullptr;
    ModelLibrary* m_library = nullptr;
    Array<House> m_houses;
    navigation::PathFinder m_finder;
    navigation::NavPath m_path;
};

} // namespace nt::packs::models
