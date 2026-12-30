#include <Nothonics/Packs/Places/Backdrop.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::places;
using namespace nt::runtime;

namespace {
// A town of 60 by 40 cells in the meadows
BackdropPlan town(u32 seed = 7) {
    BackdropPlan plan;
    plan.high = {180.0f, 0, 120.0f}, plan.seed = seed;
    plan.all(Biome::Grass);
    return plan;
}
// Looking from the middle of the place: 0 north, 2 east, 4 south, 6 west
Vec2 out(const BackdropPlan& plan, u32 way, f32 far) {
    const f32 turn = static_cast<f32>(way) * kPi * 0.25f;
    return {(plan.low.x + plan.high.x) * 0.5f + sin(turn) * far, (plan.low.z + plan.high.z) * 0.5f - cos(turn) * far};
}
u32 treesToward(const BackdropPlan& plan, const Array<Backdrop::Tree>& trees, u32 way) {
    const Vec2 middle = out(plan, 0, 0.0f), to = out(plan, way, 1.0f) - middle;
    u32 count = 0;
    for (const Backdrop::Tree& t : trees) count += dot(normalize(Vec2{t.at.x, t.at.z} - middle), to) > 0.85f ? 1u : 0u;
    return count;
}
} // namespace

NT_TEST(Backdrop, TheSamePlanGivesTheSameCountry) {
    const BackdropPlan plan = town();
    Array<Backdrop::Tree> first, again, other;
    Backdrop::trees(plan, first), Backdrop::trees(plan, again), Backdrop::trees(town(8), other);
    NT_REQUIRE(first.size() == again.size());
    NT_EXPECT(first.size() > 200);
    bool same = true, differs = first.size() != other.size();
    for (u32 i = 0; i < first.size(); ++i) {
        same &= first[i].at == again[i].at && first[i].kind == again[i].kind && first[i].version == again[i].version && first[i].size == again[i].size && first[i].yaw == again[i].yaw;
        differs |= i < other.size() && !(first[i].at == other[i].at);
    }
    NT_EXPECT(same);
    NT_EXPECT(differs); // another town has other woods
    u32 otherHills = 0;
    for (u32 way = 0; way < 8; ++way) {
        for (f32 far = 200.0f; far < 1000.0f; far += 90.0f) {
            const Vec2 p = out(plan, way, far);
            NT_EXPECT(Backdrop::heightAt(plan, p.x, p.y) == Backdrop::heightAt(plan, p.x, p.y));
            otherHills += abs(Backdrop::heightAt(plan, p.x, p.y) - Backdrop::heightAt(town(8), p.x, p.y)) > 0.5f ? 1u : 0u;
        }
    }
    NT_EXPECT(otherHills > 40);
}

NT_TEST(Backdrop, NothingOfItIsWithinThePlaceOrOnItsOwnGround) {
    BackdropPlan plan = town();
    plan.country[0][2] = plan.country[1][2] = Biome::Ocean, plan.country[0][0] = plan.country[2][0] = Biome::Mountains, plan.country[0][5] = Biome::Forest;
    for (f32 z = -plan.apron + 1.0f; z < plan.high.z + plan.apron; z += 7.0f) {
        for (f32 x = -plan.apron + 1.0f; x < plan.high.x + plan.apron; x += 7.0f) {
            if (Backdrop::beyond(plan, x, z) < plan.apron) NT_EXPECT(Backdrop::heightAt(plan, x, z) == 0.0f);
        }
    }
    NT_EXPECT(Backdrop::beyond(plan, 90.0f, 60.0f) == 0.0f);
    NT_EXPECT_NEAR(Backdrop::beyond(plan, 210.0f, 60.0f), 30.0f, 1e-3f);
    NT_EXPECT_NEAR(Backdrop::beyond(plan, 183.0f, -4.0f), 5.0f, 1e-3f);
    // Up to where the country begins it stays within a hand of the place's ground: nothing stands out of it, and no shore
    // cuts into it
    for (u32 way = 0; way < 8; ++way) {
        const Vec2 p = out(plan, way, 140.0f);
        if (Backdrop::beyond(plan, p.x, p.y) < plan.apron + 6.0f) NT_EXPECT(abs(Backdrop::heightAt(plan, p.x, p.y)) <= 0.31f);
    }
    Array<Backdrop::Tree> trees;
    Backdrop::trees(plan, trees);
    NT_REQUIRE(!trees.empty());
    f32 nearest = 1e9f, farthest = 0.0f;
    for (const Backdrop::Tree& t : trees) {
        nearest = min(nearest, Backdrop::beyond(plan, t.at.x, t.at.z)), farthest = max(farthest, Backdrop::beyond(plan, t.at.x, t.at.z));
        NT_EXPECT(t.kind < Backdrop::treeKinds() && t.version >= 1 && t.version <= 4);
    }
    NT_EXPECT(nearest > plan.apron + 8.0f);
    NT_EXPECT(farthest < Backdrop::kReach);

    // Built without a picture: it knows where the place's own ground ends, and draws nothing
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    PlaceKit kit;
    kit.create(engine);
    Backdrop far;
    NT_EXPECT(!far.built() && !far.level(90.0f, 60.0f));
    far.build(engine, kit, plan);
    NT_EXPECT(far.built() && far.draws() == 0 && far.coming() == 0);
    // Level ground goes on for some sixty meters where there is land (to the west), and ends sooner where the sea is (east)
    NT_EXPECT(far.level(90.0f, 60.0f) && far.level(-20.0f, 60.0f) && far.level(-45.0f, 60.0f));
    NT_EXPECT(!far.level(-70.0f, 60.0f) && !far.level(-300.0f, 60.0f));
    NT_EXPECT(far.level(180.0f + 20.0f, 60.0f) && !far.level(180.0f + 45.0f, 60.0f));
    far.snow(1.0f), far.update();
    far.clear();
    NT_EXPECT(!far.built());
    engine.shutdown();
}

NT_TEST(Backdrop, TheCountryIsAsItWasTold) {
    BackdropPlan plan = town();
    // The sea to the east, mountains in the north behind hills, woods in the south, desert in the west
    for (u32 ring = 0; ring < 3; ++ring) {
        for (u32 way = 1; way <= 3; ++way) plan.country[ring][way] = Biome::Ocean;
        plan.country[ring][0] = ring == 0 ? Biome::Hills : Biome::Mountains;
        plan.country[ring][4] = Biome::Forest;
        plan.country[ring][6] = Biome::Desert;
    }
    NT_EXPECT(Backdrop::share(plan, out(plan, 2, 500.0f).x, out(plan, 2, 500.0f).y, Biome::Ocean) > 0.9f);
    NT_EXPECT(Backdrop::share(plan, out(plan, 4, 500.0f).x, out(plan, 4, 500.0f).y, Biome::Forest) > 0.9f);
    NT_EXPECT(Backdrop::share(plan, out(plan, 0, 0.0f).x, out(plan, 0, 0.0f).y, Biome::Grass) > 0.99f); // the place itself
    f32 highest[8] = {}, lowest[8] = {};
    for (u32 way = 0; way < 8; way += 2) {
        lowest[way] = 1e9f, highest[way] = -1e9f;
        for (f32 far = 260.0f; far < 1050.0f; far += 20.0f) {
            for (f32 aside = -40.0f; aside <= 40.0f; aside += 20.0f) {
                const Vec2 p = out(plan, way, far) + Vec2{way % 4 == 0 ? aside : 0.0f, way % 4 == 0 ? 0.0f : aside};
                const f32 h = Backdrop::heightAt(plan, p.x, p.y);
                highest[way] = max(highest[way], h), lowest[way] = min(lowest[way], h);
            }
        }
    }
    NT_EXPECT(highest[2] < Backdrop::kSeaLevel - 2.0f);       // all of it under water
    NT_EXPECT(highest[0] > 150.0f && highest[0] < 450.0f);    // peaks
    NT_EXPECT(highest[4] > 12.0f && highest[4] < 80.0f);      // rolling ground under the woods
    NT_EXPECT(lowest[4] > Backdrop::kSeaLevel + 0.4f && lowest[6] > Backdrop::kSeaLevel + 0.4f && lowest[0] > Backdrop::kSeaLevel + 0.4f); // no ponds by chance
    NT_EXPECT(highest[6] > 10.0f);                            // dunes and ridges

    Array<Backdrop::Tree> trees;
    Backdrop::trees(plan, trees);
    const u32 south = treesToward(plan, trees, 4), west = treesToward(plan, trees, 6), east = treesToward(plan, trees, 2);
    NT_EXPECT(south > 450);
    NT_EXPECT(west * 8 < south);  // the desert is bare: only what stands beside it is seen that way
    NT_EXPECT(east * 20 < south); // and nothing grows in the sea
    for (const Backdrop::Tree& t : trees) NT_EXPECT(t.at.y > 0.2f);

    // All around woods: still few enough to draw at once
    BackdropPlan woods = town();
    woods.all(Biome::Forest);
    Backdrop::trees(woods, trees);
    NT_EXPECT(trees.size() > 3000 && trees.size() <= 9000);
    // Around a large town too
    woods.high = {600.0f, 0, 420.0f};
    Backdrop::trees(woods, trees);
    NT_EXPECT(trees.size() > 3000 && trees.size() <= 9000);
}

NT_TEST(Backdrop, TheSkylineIsNotALine) {
    // Even meadows all around rise and fall along the horizon, by more than a house is high
    const BackdropPlan plan = town();
    f32 low = 1e9f, high = -1e9f;
    for (u32 i = 0; i < 180; ++i) {
        const f32 turn = static_cast<f32>(i) / 180.0f * kTwoPi;
        f32 top = -1e9f; // what stands highest against the sky in this direction, as an angle from the place
        for (f32 far = 200.0f; far < 1000.0f; far += 25.0f) top = max(top, Backdrop::heightAt(plan, 90.0f + sin(turn) * far, 60.0f - cos(turn) * far) / far);
        low = min(low, top), high = max(high, top);
    }
    NT_EXPECT(low > 0.004f);          // it is above the plain everywhere
    NT_EXPECT(high - low > 0.012f);   // and by more in some directions than in others
}

NT_TEST(Backdrop, KnowsTheTreesAsTheyAre) {
    // Its table (FarTrees.inl) is made from the models: if this fails, the trees were made anew. Run Tools/FarTrees.cjs
    NT_EXPECT(Backdrop::treeKinds() == 12);
    for (u32 kind = 0; kind < Backdrop::treeKinds(); ++kind) {
        const u32 model = packs::models::findKind(Backdrop::treeName(kind));
        NT_REQUIRE(model != packs::models::kNoKind);
        NT_REQUIRE(packs::models::versionsOf(model) >= 4);
        for (u32 version = 1; version <= 4; ++version) {
            NT_EXPECT(packs::models::hasExtra(model, version, packs::models::Far));
            const f32 top = packs::models::boundsOf(model, version).max.y;
            // The picture is a square around the crown: it ends at the top of the tree, or somewhat above it
            NT_EXPECT(Backdrop::treeTop(kind, version) > top - 0.3f && Backdrop::treeTop(kind, version) < top * 1.4f + 1.0f);
        }
    }
}
