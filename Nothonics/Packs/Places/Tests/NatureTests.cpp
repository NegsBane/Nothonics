#include <Nothonics/Packs/Places/Land.h>
#include <Nothonics/Packs/Places/Wildlife.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::places;
using namespace nt::runtime;

namespace {
// A country known by its coordinates: meadow in the west and forest in the east, a road along z = 50, a river along z = -40,
// a house east of the middle, and the sea in the far north
bool country(f32 x, f32 z, Site& s) {
    s = {};
    s.biome = z < -150.0f ? Biome::Ocean : x < 0.0f ? Biome::Grass : Biome::Forest;
    s.woods = x < 0.0f ? 0.1f : 0.8f;
    s.road = abs(z - 50.0f);
    s.water = z < -150.0f ? 0.0f : min(max(abs(z + 40.0f) - 3.0f, 0.0f), z + 150.0f);
    s.surface = 0.6f, s.height = s.water > 0.0f ? 1.0f : 0.2f;
    s.free = s.water > 0.0f && !(x > 20.0f && x < 30.0f && z > 0.0f && z < 10.0f);
    return true;
}
bool inHouse(Vec3 p) { return p.x > 20.0f && p.x < 30.0f && p.z > 0.0f && p.z < 10.0f; }
bool inWater(Vec3 p) { return abs(p.z + 40.0f) <= 3.0f || p.z < -150.0f; }
u32 count(const Array<Cover::Plant>& plants, StringView kind, bool west) {
    u32 n = 0;
    for (const Cover::Plant& p : plants) n += StringView(Cover::kindName(p.kind)) == kind && (p.at.x < 0.0f) == west;
    return n;
}
} // namespace

NT_TEST(Cover, PlantsStandWhereTheGroundSuitsThem) {
    Array<Cover::Plant> plants;
    for (i32 z = -8; z < 8; ++z) {
        for (i32 x = -8; x < 8; ++x) {
            const u32 before = plants.size();
            Cover::grow(x, z, true, true, 1.0f, &country, plants);
            NT_EXPECT(plants.size() - before <= 64u + 16u + 4u); // never more than a patch has room for
        }
    }
    NT_EXPECT(plants.size() > 3000u);
    u32 reeds = 0, dry = 0;
    for (const Cover::Plant& p : plants) {
        NT_EXPECT(!inHouse(p.at) && !inWater(p.at));
        NT_EXPECT(abs(p.at.z - 50.0f) >= 0.5f); // nothing on the road
        NT_EXPECT(p.version >= 1 && p.scale > 0.3f && p.scale < 3.0f);
        const StringView kind = Cover::kindName(p.kind);
        if (kind == "Plants/Reeds" || kind == "Plants/Cattail") ++reeds, NT_EXPECT(abs(p.at.z + 40.0f) < 6.0f); // only at the water
        dry += p.tone && kind != "Plants/WildFlowers";
    }
    NT_EXPECT(reeds > 10u);
    NT_EXPECT_EQ(dry, 0u); // green country
    // Flowers in the open, ferns, young trees and fallen wood under the trees
    NT_EXPECT(count(plants, "Plants/WildFlowers", true) > 20u);
    NT_EXPECT_EQ(count(plants, "Plants/WildFlowers", false), 0u);
    NT_EXPECT(count(plants, "Plants/Fern", false) > 4u * count(plants, "Plants/Fern", true));
    NT_EXPECT(count(plants, "Plants/DeadWood", false) > 2u * count(plants, "Plants/DeadWood", true));
    NT_EXPECT(count(plants, "Plants/Sapling", false) > count(plants, "Plants/Sapling", true));
    NT_EXPECT(count(plants, "Plants/Meadow", true) > count(plants, "Plants/Meadow", false));
    // Thin beside the road: a strip along it has fewer than one further away
    u32 beside = 0, away = 0;
    for (const Cover::Plant& p : plants) beside += abs(p.at.z - 50.0f) < 2.5f, away += abs(p.at.z - 70.0f) < 2.5f;
    NT_EXPECT(beside * 2u < away);
}

NT_TEST(Cover, TheSamePatchGrowsTheSamePlantsAndDesertsAreNearlyBare) {
    Array<Cover::Plant> once, again, onlyTurf, onlyRest;
    Cover::grow(-3, 7, true, true, 1.0f, &country, once);
    Cover::grow(-3, 7, true, true, 1.0f, &country, again);
    NT_REQUIRE(once.size() == again.size() && !once.empty());
    for (u32 i = 0; i < once.size(); ++i) NT_EXPECT(once[i].kind == again[i].kind && once[i].version == again[i].version && distance(once[i].at, again[i].at) < 1e-4f);
    // The small ones and the rest are grown apart, and together they are the same
    Cover::grow(-3, 7, true, false, 1.0f, &country, onlyTurf);
    Cover::grow(-3, 7, false, true, 1.0f, &country, onlyRest);
    NT_EXPECT_EQ(onlyTurf.size() + onlyRest.size(), once.size());
    for (const Cover::Plant& p : onlyTurf) NT_EXPECT(p.small);
    for (const Cover::Plant& p : onlyRest) NT_EXPECT(!p.small);
    // Half as thick: fewer
    Array<Cover::Plant> thin;
    Cover::grow(-3, 7, true, true, 0.5f, &country, thin);
    NT_EXPECT(thin.size() < once.size() * 3u / 4u);
    const auto all = [](Biome biome, f32 snow) {
        Array<Cover::Plant> plants;
        const auto site = [&](f32, f32, Site& s) {
            s = {}, s.biome = biome, s.height = 5.0f, s.snow = snow, s.free = true;
            return true;
        };
        for (i32 i = 0; i < 16; ++i) Cover::grow(i, 3, true, true, 1.0f, site, plants);
        return plants;
    };
    const u32 meadow = all(Biome::Grass, 0.0f).size(), desert = all(Biome::Desert, 0.0f).size(), sea = all(Biome::Ocean, 0.0f).size();
    NT_EXPECT(desert * 5u < meadow && desert > 0u);
    NT_EXPECT_EQ(sea, 0u);
    // Under snow there are no flowers, and what grass shows is dry
    for (const Cover::Plant& p : all(Biome::Grass, 1.0f)) {
        const StringView kind = Cover::kindName(p.kind);
        NT_EXPECT(kind != "Plants/WildFlowers");
        if (kind == "Plants/Meadow") NT_EXPECT_EQ(p.tone, 1u);
    }
    for (const Cover::Plant& p : all(Biome::Desert, 0.0f)) NT_EXPECT(StringView(Cover::kindName(p.kind)) != "Plants/Fern");
}

NT_TEST(Wildlife, AnimalsLiveOnlyWhereAndWhenTheirKindDoes) {
    using Kind = Wildlife::Kind;
    Site meadow, forest, desert, shore, bank, town, sea;
    meadow.biome = Biome::Grass, forest.biome = Biome::Forest, forest.woods = 0.8f, desert.biome = Biome::Desert, shore.biome = Biome::Coast;
    bank.biome = Biome::Swamp, bank.water = 1.0f, town.biome = Biome::Grass, town.road = 2.0f, sea.biome = Biome::Ocean, sea.water = 0.0f;
    Site* const land[] = {&meadow, &forest, &desert, &shore, &bank, &town};
    for (Site* const s : land) s->free = true;
    NT_EXPECT(Wildlife::lives(Kind::Butterfly, meadow, 12.0f, 0.0f) && !Wildlife::lives(Kind::Butterfly, meadow, 23.0f, 0.0f) && !Wildlife::lives(Kind::Butterfly, meadow, 12.0f, 1.0f));
    NT_EXPECT(Wildlife::lives(Kind::Firefly, forest, 23.0f, 0.0f) && !Wildlife::lives(Kind::Firefly, forest, 12.0f, 0.0f) && !Wildlife::lives(Kind::Firefly, desert, 23.0f, 0.0f));
    NT_EXPECT(Wildlife::lives(Kind::Gull, shore, 12.0f, 0.0f) && !Wildlife::lives(Kind::Gull, forest, 12.0f, 0.0f));
    NT_EXPECT(Wildlife::lives(Kind::Raptor, desert, 12.0f, 0.0f) && !Wildlife::lives(Kind::Songbird, desert, 12.0f, 0.0f));
    NT_EXPECT(Wildlife::lives(Kind::Frog, bank, 12.0f, 0.0f) && !Wildlife::lives(Kind::Frog, meadow, 12.0f, 0.0f));
    NT_EXPECT(Wildlife::lives(Kind::Fish, sea, 12.0f, 0.0f) && !Wildlife::lives(Kind::Fish, meadow, 12.0f, 0.0f));
    NT_EXPECT(Wildlife::lives(Kind::Deer, forest, 12.0f, 0.0f) && !Wildlife::lives(Kind::Deer, desert, 12.0f, 0.0f) && Wildlife::lives(Kind::Hare, meadow, 2.0f, 0.0f));
    // In a town: birds and butterflies, but no deer and no hares
    NT_EXPECT(Wildlife::lives(Kind::Rook, town, 12.0f, 0.0f) && Wildlife::lives(Kind::Songbird, town, 12.0f, 0.0f) && !Wildlife::lives(Kind::Hare, town, 12.0f, 0.0f) && !Wildlife::lives(Kind::Deer, town, 12.0f, 0.0f));
    // Under snow no butterflies and no frogs
    meadow.snow = bank.snow = 1.0f;
    NT_EXPECT(!Wildlife::lives(Kind::Butterfly, meadow, 12.0f, 0.0f) && !Wildlife::lives(Kind::Frog, bank, 12.0f, 0.0f) && Wildlife::lives(Kind::Hare, meadow, 12.0f, 0.0f));
}

NT_TEST(Wildlife, TheyComeStayOutOfWaterAndHousesAndAreNeverTooMany) {
    using Kind = Wildlife::Kind;
    using Doing = Wildlife::Doing;
    Wildlife wildlife; // without an engine: they live, but nobody sees them
    const Vec3 walker{-30, 1, 0};
    u32 most = 0, kinds = 0;
    for (u32 i = 0; i < 60 * 40; ++i) {
        wildlife.update(1.0f / 60.0f, walker, Span<const Vec3>(&walker, 1), &country);
        most = max(most, wildlife.count());
        for (u32 k = 0; k < wildlife.count(); ++k) {
            const Wildlife::Animal& a = wildlife.animal(k);
            kinds |= 1u << static_cast<u32>(a.kind);
            Site s;
            country(a.at.x, a.at.z, s);
            // Whoever stands or walks is on free ground, and not nearer to anybody than it dares
            if (a.doing == Doing::Rests && !Wildlife::flies(a.kind)) NT_EXPECT(!inHouse(a.at) && !inWater(a.at));
            if (a.doing == Doing::Rests && a.kind <= Kind::Gull) NT_EXPECT(!inHouse(a.at) && !inWater(a.at) && a.at.y < 1.2f);
            if (a.kind == Kind::Butterfly) NT_EXPECT(a.at.y > 1.0f && a.at.y < 3.2f && length(Vec3{a.at.x - walker.x, 0, a.at.z - walker.z}) < 40.0f);
            if (a.kind == Kind::Frog && a.doing == Doing::Rests) NT_EXPECT(abs(a.at.z + 40.0f) < 7.0f);
            if (a.kind == Kind::Raptor) NT_EXPECT(a.at.y > 40.0f);
            NT_EXPECT(a.kind != Kind::Gull && a.kind != Kind::Goat && a.kind != Kind::Firefly); // no shore, no mountains, no night
        }
    }
    NT_EXPECT(most <= wildlife.most && most >= 10u);
    NT_EXPECT((kinds >> static_cast<u32>(Kind::Songbird) & 1) && (kinds >> static_cast<u32>(Kind::Butterfly) & 1) && (kinds >> static_cast<u32>(Kind::Raptor) & 1));
    NT_EXPECT(wildlife.count(Kind::Deer) + wildlife.count(Kind::Hare) + wildlife.count(Kind::Fox) <= 3u && wildlife.count(Kind::Deer) + wildlife.count(Kind::Hare) + wildlife.count(Kind::Fox) >= 1u);
    // Fewer of them if somebody wants that, and none at all
    wildlife.clear();
    wildlife.much = 0.0f;
    for (u32 i = 0; i < 300; ++i) wildlife.update(1.0f / 60.0f, walker, Span<const Vec3>(&walker, 1), &country);
    NT_EXPECT_EQ(wildlife.count(), 0u);
    // Night: fireflies, and the birds are gone
    wildlife.much = 1.0f, wildlife.hour = 23.0f;
    const Vec3 woods{60, 1, 100};
    for (u32 i = 0; i < 60 * 20; ++i) wildlife.update(1.0f / 60.0f, woods, Span<const Vec3>(&woods, 1), &country);
    NT_EXPECT(wildlife.count(Kind::Firefly) >= 5u);
    NT_EXPECT_EQ(wildlife.count(Kind::Songbird) + wildlife.count(Kind::Butterfly) + wildlife.count(Kind::Raptor), 0u);
}

NT_TEST(Wildlife, BirdsFlyOffAndDeerRunWhenSomebodyComesNear) {
    using Kind = Wildlife::Kind;
    using Doing = Wildlife::Doing;
    Wildlife wildlife;
    Vec3 walker{-60, 1, 120};
    const auto pass = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) wildlife.update(1.0f / 60.0f, walker, Span<const Vec3>(&walker, 1), &country), wildlife.step(1.0f / 60.0f);
    };
    const auto find = [&](Kind kind, Doing doing, Vec3& at) {
        for (u32 k = 0; k < wildlife.count(); ++k) {
            if (wildlife.animal(k).kind == kind && wildlife.animal(k).doing == doing) return at = wildlife.animal(k).at, true;
        }
        return false;
    };
    pass(60 * 45);
    // A small bird on the ground: walk up to it, and it is in the air before one is there
    Vec3 bird;
    NT_REQUIRE(find(Kind::Songbird, Doing::Rests, bird));
    walker = {bird.x + 3.0f, 1, bird.z};
    pass(30);
    u32 near = 0;
    for (u32 k = 0; k < wildlife.count(); ++k) {
        const Wildlife::Animal& a = wildlife.animal(k);
        near += a.kind == Kind::Songbird && a.doing == Doing::Rests && length(Vec3{a.at.x - walker.x, 0, a.at.z - walker.z}) < Wildlife::fears(Kind::Songbird) - 0.5f;
    }
    NT_EXPECT_EQ(near, 0u);
    // Those that walk: they run, and are far away a few seconds later
    Vec3 beast;
    bool found = false;
    constexpr Kind kWalkers[] = {Kind::Hare, Kind::Deer, Kind::Fox};
    for (const Kind kind : kWalkers) found = found || find(kind, Doing::Rests, beast) || find(kind, Doing::Moves, beast);
    NT_REQUIRE(found);
    walker = {beast.x + 6.0f, 1, beast.z};
    pass(60 * 4);
    f32 nearest = 1e9f;
    for (u32 k = 0; k < wildlife.count(); ++k) {
        const Wildlife::Animal& a = wildlife.animal(k);
        if (!Wildlife::walks(a.kind)) continue;
        nearest = min(nearest, length(Vec3{a.at.x - walker.x, 0, a.at.z - walker.z}));
        NT_EXPECT(!inHouse(a.at) && !inWater(a.at));
    }
    NT_EXPECT(nearest > 25.0f);
}

NT_TEST(Land, TellsPlantsAndAnimalsWhatItsGroundIsLike) {
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Land land;
    land.create(engine, kit);
    LandTile tiles[kLandChunk * kLandChunk];
    // Sea in the west, forest in the east, a road from north to south through tile 6 and a river through tile 10
    for (u32 i = 0; i < 12; ++i) {
        land.update({100, 0, 100}, 0.1f);
        for (i32 x, y; land.asks(x, y);) {
            for (u32 k = 0; k < kLandChunk * kLandChunk; ++k) {
                const i32 tx = x * kLandChunk + static_cast<i32>(k % kLandChunk);
                tiles[k] = {}, tiles[k].biome = tx < 0 ? Biome::Ocean : tx < 8 ? Biome::Grass : Biome::Forest, tiles[k].height = tx < 0 ? u8(100) : u8(140);
                if (tx == 6) tiles[k].road = 1 | 16;
                if (tx == 10) tiles[k].river = 1 | 16;
            }
            land.give(x, y, tiles);
        }
    }
    Site s;
    NT_REQUIRE(land.site(40.0f, 100.0f, s));
    NT_EXPECT(s.biome == Biome::Grass && s.free && s.water > 20.0f && s.road > 20.0f && abs(s.height - land.height(40.0f, 100.0f)) < 1e-3f);
    NT_REQUIRE(land.site(104.0f, 100.0f, s)); // on the road
    NT_EXPECT(s.road < 1.0f && s.free);
    NT_REQUIRE(land.site(168.0f, 100.0f, s)); // in the river
    NT_EXPECT(s.water <= 0.0f && s.surface > s.height);
    NT_REQUIRE(land.site(176.0f, 100.0f, s)); // on its bank, under trees
    NT_EXPECT(s.water > 0.0f && s.water < 8.0f && s.biome == Biome::Forest && s.woods > 0.0f);
    NT_REQUIRE(land.site(-60.0f, 100.0f, s));
    NT_EXPECT(!s.free && s.water <= 0.0f);
    NT_REQUIRE(land.site(6.0f, 100.0f, s)); // the shore
    NT_EXPECT(s.water < 7.0f);
    NT_EXPECT(!land.site(5000.0f, 100.0f, s)); // nothing is known there
    // Snow lies everywhere but in deserts
    land.snow(1.0f);
    NT_REQUIRE(land.site(40.0f, 100.0f, s));
    NT_EXPECT(s.snow > 0.9f);
    land.clear();
    engine.shutdown();
}
