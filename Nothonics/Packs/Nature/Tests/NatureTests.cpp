#include <Nothonics/Geometry/EditableMesh.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Nature/Forest.h>
#include <Nothonics/Packs/Nature/Plants.h>
#include <Nothonics/Packs/Nature/Rocks.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::nature;

namespace {
f32 volumeOf(const geometry::Mesh& mesh) { // more than 0: the faces look outwards
    f32 sum = 0.0f;
    for (u32 i = 0; i + 2 < mesh.indices.size(); i += 3) sum += dot(mesh.positions[mesh.indices[i]], cross(mesh.positions[mesh.indices[i + 1]], mesh.positions[mesh.indices[i + 2]])) / 6.0f;
    return sum;
}
} // namespace

NT_TEST(Nature, TreesStandOnTheGround) {
    const Tree kinds[] = {Tree::Pine, Tree::Oak};
    for (const Tree kind : kinds) {
        const geometry::Mesh tree = makeTree(kind);
        Aabb box = Aabb::empty();
        for (const Vec3 p : tree.positions) box.expand(p);
        NT_EXPECT(box.min.y > -0.3f && box.min.y < 0.1f);
        NT_EXPECT(box.max.y > 4.0f && box.max.y < 11.0f);
        bool leaves = false, trunk = false;
        for (const geometry::Submesh& part : tree.submeshes) (part.material ? leaves : trunk) = true;
        NT_EXPECT(leaves && trunk);
    }
}

NT_TEST(Nature, IslandsAreClosedAndAllDifferent) {
    FloatingIsland one, same, other;
    makeFloatingIsland(5.0f, 5, one), makeFloatingIsland(5.0f, 5, same), makeFloatingIsland(5.0f, 82, other);
    NT_REQUIRE(one.rock.positions.size() == other.rock.positions.size());
    f32 difference = 0.0f, none = 0.0f;
    for (u32 i = 0; i < one.rock.positions.size(); ++i) difference += length(one.rock.positions[i] - other.rock.positions[i]), none += length(one.rock.positions[i] - same.rock.positions[i]);
    NT_EXPECT(difference > 1.0f);
    NT_EXPECT_EQ(none, 0.0f);
    one.grass.append(one.rock);
    NT_EXPECT(volumeOf(one.grass) > 100.0f);
    for (const Vec3 p : one.grass.positions) NT_EXPECT(p.y <= 0.0f && length(Vec3{p.x, 0, p.z}) < 6.5f);
}

NT_TEST(Nature, CrystalsAreAsLargeAsAsked) {
    const geometry::Mesh crystal = makeCrystal(1.0f, 2.0f);
    Aabb box = Aabb::empty();
    for (const Vec3 p : crystal.positions) box.expand(p);
    NT_EXPECT_NEAR(box.max.y, 2.0f, 1e-5f);
    NT_EXPECT_NEAR(box.min.y, -2.0f, 1e-5f);
    NT_EXPECT_NEAR(box.max.x, 1.0f, 1e-4f);
    NT_EXPECT(volumeOf(crystal) > 1.0f);
}

NT_TEST(Nature, TheForestIsRootedAndEveryPlantIsAnother) {
    struct Kind {
        geometry::Mesh (*make)(u32);
        f32 low, high; // how tall
        u32 materials;
    };
    const Kind kinds[] = {{&makeOldTree, 10.0f, 18.0f, 2}, {&makeLog, 0.4f, 1.2f, 3}, {&makeFern, 0.3f, 0.9f, 1}, {&makeMushrooms, 0.05f, 0.4f, 2}, {[](u32 seed) { return makeBoulder(0.8f, seed); }, 0.5f, 1.8f, 1}};
    for (const Kind& kind : kinds) {
        const geometry::Mesh one = kind.make(1), same = kind.make(1), other = kind.make(2);
        NT_EXPECT(one.validate() && other.validate());
        Aabb box = Aabb::empty();
        for (const Vec3 p : one.positions) box.expand(p);
        NT_EXPECT(box.min.y <= 0.02f && box.min.y > -1.0f);
        NT_EXPECT(box.max.y > kind.low && box.max.y < kind.high);
        for (const geometry::Submesh& part : one.submeshes) NT_EXPECT(part.material < kind.materials);
        NT_REQUIRE(one.positions.size() == same.positions.size());
        bool differs = one.positions.size() != other.positions.size();
        for (u32 i = 0; i < one.positions.size(); ++i) {
            NT_EXPECT(one.positions[i] == same.positions[i]);
            differs = differs || !(one.positions[i] == other.positions[i]);
        }
        NT_EXPECT(differs);
    }
}
