#include <Nothonics/Packs/Medieval/Breakables.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Surfaces.h>

namespace nt::packs::medieval {

using geometry::EditableMesh;

namespace {

// Materials, in the order of the list that every model gets
enum Look : u32 { kPlank, kSplit, kIron, kBrass, kRock, kRubble, kClay, kGlaze, kShard, kEmber, kCoal, kGold, kWax, kRed, kBlue, kGreen, kPaper, kLooks };

constexpr Vec3 kUp{0, 1, 0};
constexpr f32 kGap = 0.007f; // parts this near to each other hold together

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

// Collects the parts of one thing.
struct Builder {
    Array<UniquePtr<geometry::Mesh>> meshes;
    Array<geometry::FracturePart> parts;
    Pcg32 random{1};

    f32 chance() { return random.nextFloat(); }
    geometry::FracturePart& add(EditableMesh mesh, Look look, Vec3 at = {}, Quat turned = {}, f32 smoothing = 0.6f) {
        for (u32 f = 0; f < mesh.faceCount(); ++f) mesh.setFaceMaterial(f, look);
        meshes.push(makeUnique<geometry::Mesh>(mesh.toMesh(smoothing)));
        geometry::FracturePart part;
        part.mesh = meshes.back().get();
        part.place = Transform{at, turned, Vec3{1.0f}}.toMat4();
        parts.push(part);
        return parts.back();
    }
    geometry::FracturePart& box(Vec3 size, Look look, Vec3 at, Quat turned = {}) {
        // The grain goes along the longest side
        const Vec3 up = size.y >= size.x && size.y >= size.z ? kUp : size.x >= size.z ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
        EditableMesh mesh = geometry::makeCube(size);
        geometry::projectUvs(mesh, 1.0f, up);
        const Vec2 shift{chance(), chance()};
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) mesh.setUv(h, mesh.uv(h) + shift);
        return add(static_cast<EditableMesh&&>(mesh), look, at, turned);
    }
};

// A part of a round wall, between two angles: staves, hoops, rims. Rings from the bottom up.
struct Ring {
    f32 y, inner, outer;
};
EditableMesh makeShell(Span<const Ring> rings, f32 from, f32 to, u32 steps) {
    EditableMesh mesh;
    const u32 levels = static_cast<u32>(rings.size()), across = steps + 1;
    for (const Ring& ring : rings) {
        for (u32 i = 0; i < across; ++i) {
            const f32 a = from + (to - from) * static_cast<f32>(i) / static_cast<f32>(steps);
            mesh.addVertex({ring.outer * cos(a), ring.y, -ring.outer * sin(a)});
            mesh.addVertex({ring.inner * cos(a), ring.y, -ring.inner * sin(a)});
        }
    }
    const auto at = [&](u32 level, u32 i, u32 inside) { return (level * across + i) * 2 + inside; };
    const f32 width = rings[0].outer * (to - from), shift = from * 1.7f;
    const auto quad = [&](u32 a, u32 b, u32 c, u32 d, Vec2 ta, Vec2 tb, Vec2 tc, Vec2 td, bool smooth) {
        const u32 corners[] = {a, b, c, d};
        const Vec2 uvs[] = {ta, tb, tc, td};
        mesh.addFace(corners, uvs, 0, smooth);
    };
    const auto along = [&](u32 i) { return shift + width * static_cast<f32>(i) / static_cast<f32>(steps); };
    for (u32 k = 0; k + 1 < levels; ++k) {
        const f32 low = rings[k].y, high = rings[k + 1].y;
        for (u32 i = 0; i < steps; ++i) {
            quad(at(k, i, 0), at(k, i + 1, 0), at(k + 1, i + 1, 0), at(k + 1, i, 0), {along(i), low}, {along(i + 1), low}, {along(i + 1), high}, {along(i), high}, true);
            quad(at(k, i, 1), at(k + 1, i, 1), at(k + 1, i + 1, 1), at(k, i + 1, 1), {along(i), low}, {along(i), high}, {along(i + 1), high}, {along(i + 1), low}, true);
        }
        const f32 thick = rings[k].outer - rings[k].inner;
        quad(at(k, 0, 1), at(k, 0, 0), at(k + 1, 0, 0), at(k + 1, 0, 1), {0, low}, {thick, low}, {thick, high}, {0, high}, false);
        quad(at(k, steps, 0), at(k, steps, 1), at(k + 1, steps, 1), at(k + 1, steps, 0), {0, low}, {thick, low}, {thick, high}, {0, high}, false);
    }
    const u32 top = levels - 1;
    for (u32 i = 0; i < steps; ++i) {
        const f32 thick = rings[top].outer - rings[top].inner;
        quad(at(top, i, 0), at(top, i + 1, 0), at(top, i + 1, 1), at(top, i, 1), {along(i), 0}, {along(i + 1), 0}, {along(i + 1), thick}, {along(i), thick}, false);
        quad(at(0, i, 0), at(0, i, 1), at(0, i + 1, 1), at(0, i + 1, 0), {along(i), 0}, {along(i), thick}, {along(i + 1), thick}, {along(i + 1), 0}, false);
    }
    return mesh;
}

// Boards that make up a round lid, lying in XZ.
void addLid(Builder& b, f32 radius, f32 thickness, f32 y, u32 boards, u32 pieces) {
    for (u32 i = 0; i < boards; ++i) {
        const f32 low = -radius + 2.0f * radius * static_cast<f32>(i) / static_cast<f32>(boards), high = low + 2.0f * radius / static_cast<f32>(boards);
        Vec2 outline[14];
        for (u32 k = 0; k < 7; ++k) {
            const f32 h = low + (high - low) * static_cast<f32>(k) / 6.0f, wide = sqrt(max(radius * radius - h * h, 0.0f)) + 0.012f;
            outline[k] = {wide, h};
            outline[13 - k] = {-wide, h};
        }
        EditableMesh board = geometry::makePrism(outline, thickness);
        geometry::projectUvs(board, 1.0f, {1, 0, 0});
        b.add(static_cast<EditableMesh&&>(board), kPlank, {0, y, 0}, about({1, 0, 0}, -kHalfPi)).pieces = pieces;
    }
}

// --- Things of wood -----------------------------------------------------------------------------------------------------------------

void buildCrate(Builder& b, f32 size, u32 boards) {
    const f32 beam = size * 0.09f, inside = size - 2.0f * beam, thick = 0.022f, edge = (size - beam) * 0.5f, height = size * 0.5f;
    constexpr f32 kSigns[] = {-1.0f, 1.0f};
    for (const f32 x : kSigns) {
        for (const f32 z : kSigns) b.box({beam, size, beam}, kPlank, {x * edge, height, z * edge}).pieces = 2;
        for (const f32 y : kSigns) {
            b.box({beam, beam, inside}, kPlank, {x * edge, height + y * edge, 0});
            b.box({inside, beam, beam}, kPlank, {0, height + y * edge, x * edge});
        }
    }
    const f32 width = inside / static_cast<f32>(boards), out = size * 0.5f - 0.03f;
    for (u32 side = 0; side < 6; ++side) {
        const Quat turned = side < 4 ? about(kUp, static_cast<f32>(side) * kHalfPi) : about({1, 0, 0}, side == 4 ? -kHalfPi : kHalfPi);
        for (u32 i = 0; i < boards; ++i) {
            const Vec3 at{-inside * 0.5f + width * (static_cast<f32>(i) + 0.5f), 0, out};
            geometry::FracturePart& board = b.box({width - 0.004f, inside - 0.002f, thick}, kPlank, Vec3{0, height, 0} + turned.rotate(at), turned);
            board.pieces = i % 2 ? 2 : 1;
            board.stretch = side < 4 ? Vec3{1, 3, 1} : Vec3{1, 1, 3};
        }
        if (side < 4) b.box({beam * 0.95f, inside * 1.24f, thick}, kPlank, Vec3{0, height, 0} + turned.rotate({0, 0, out + thick}), turned * about({0, 0, 1}, side % 2 ? 0.785f : -0.785f)).pieces = 2;
    }
}

constexpr f32 kBarrel = 0.95f;
f32 barrelRadius(f32 y) { return 0.335f - 0.065f * square((y / kBarrel - 0.5f) * 2.0f); }

void buildBarrel(Builder& b) {
    constexpr u32 kStaves = 14, kArcs = 7;
    constexpr f32 kThick = 0.024f;
    Ring rings[7];
    for (u32 k = 0; k < 7; ++k) {
        const f32 y = kBarrel * static_cast<f32>(k) / 6.0f, r = barrelRadius(y);
        rings[k] = {y, r - kThick, r};
    }
    for (u32 i = 0; i < kStaves; ++i) {
        const f32 from = kTwoPi * static_cast<f32>(i) / static_cast<f32>(kStaves), to = from + kTwoPi / static_cast<f32>(kStaves) - 0.008f;
        geometry::FracturePart& stave = b.add(makeShell(rings, from, to, 2), kPlank);
        stave.pieces = i % 3 == 0 ? 2 : 1;
        stave.stretch = {1, 3, 1};
    }
    constexpr f32 kHoops[] = {0.07f, 0.29f, 0.66f, 0.88f};
    for (const f32 y : kHoops) {
        const Ring hoop[] = {{y - 0.022f, barrelRadius(y - 0.022f) + 0.001f, barrelRadius(y - 0.022f) + 0.009f}, {y + 0.022f, barrelRadius(y + 0.022f) + 0.001f, barrelRadius(y + 0.022f) + 0.009f}};
        for (u32 i = 0; i < kArcs; ++i) {
            const f32 from = kTwoPi * static_cast<f32>(i) / static_cast<f32>(kArcs);
            b.add(makeShell(hoop, from, from + kTwoPi / static_cast<f32>(kArcs) - 0.002f, 4), kIron).strength = 2.0f;
        }
    }
    addLid(b, barrelRadius(0.05f) - kThick - 0.012f, 0.025f, 0.05f, 3, 1);
    addLid(b, barrelRadius(kBarrel - 0.05f) - kThick - 0.012f, 0.025f, kBarrel - 0.05f, 3, 2);
}

void buildTable(Builder& b) {
    constexpr f32 kLong = 2.0f, kWide = 0.92f, kTop = 0.8f;
    for (u32 i = 0; i < 4; ++i) {
        geometry::FracturePart& board = b.box({kLong, 0.045f, kWide / 4.0f - 0.004f}, kPlank, {0, kTop - 0.0225f, kWide * (-0.375f + 0.25f * static_cast<f32>(i))});
        board.pieces = 3;
        board.stretch = {2, 1, 1};
    }
    constexpr f32 kSigns[] = {-1.0f, 1.0f};
    for (const f32 x : kSigns) {
        b.box({0.09f, 0.07f, kWide * 0.92f}, kPlank, {x * 0.74f, kTop - 0.08f, 0});
        for (const f32 z : kSigns) {
            geometry::FracturePart& leg = b.box({0.085f, kTop - 0.115f, 0.085f}, kPlank, {x * 0.74f, (kTop - 0.115f) * 0.5f, z * 0.34f});
            leg.pieces = 2;
            leg.stretch = {1, 3, 1};
        }
        b.box({0.05f, 0.08f, 0.6f - 0.002f}, kPlank, {x * 0.74f, 0.2f, 0});
    }
    b.box({1.43f, 0.07f, 0.045f}, kPlank, {0, 0.2f, 0}).pieces = 2;
}

void buildStool(Builder& b) {
    addLid(b, 0.19f, 0.045f, 0.46f, 3, 1);
    for (u32 i = 0; i < 3; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 3.0f + 0.4f;
        const Vec3 out{cos(a), 0, sin(a)}, foot = out * 0.19f + Vec3{0, 0.012f, 0}, top = out * 0.1f + Vec3{0, 0.445f, 0};
        b.box({0.045f, distance(foot, top), 0.045f}, kPlank, (foot + top) * 0.5f, Quat::fromTo(kUp, normalize(top - foot)));
        b.box({0.03f, 0.03f, 0.25f}, kPlank, out * 0.075f + Vec3{0, 0.2f, 0}, Quat::lookRotation(out));
    }
}

void buildShelf(Builder& b) {
    constexpr f32 kWide = 1.3f, kHigh = 1.9f, kDeep = 0.34f, kThick = 0.035f;
    constexpr f32 kSigns[] = {-1.0f, 1.0f};
    for (const f32 x : kSigns) {
        geometry::FracturePart& side = b.box({kThick, kHigh, kDeep}, kPlank, {x * (kWide - kThick) * 0.5f, kHigh * 0.5f, 0});
        side.pieces = 4;
        side.stretch = {1, 2, 1};
    }
    for (u32 i = 0; i < 4; ++i) b.box({(kWide - 2.0f * kThick) / 4.0f - 0.002f, kHigh - 0.02f, 0.018f}, kPlank, {(kWide - 2.0f * kThick) * (-0.375f + 0.25f * static_cast<f32>(i)), kHigh * 0.5f, -kDeep * 0.5f + 0.009f}).pieces = 2;
    for (u32 level = 0; level < 5; ++level) {
        const f32 y = 0.08f + 0.44f * static_cast<f32>(level);
        geometry::FracturePart& shelf = b.box({kWide - 2.0f * kThick - 0.002f, kThick, kDeep - 0.02f}, kPlank, {0, y, 0.01f});
        shelf.pieces = 3;
        shelf.stretch = {2, 1, 1};
        if (level == 4) continue;
        // Books, with a gap here and there
        constexpr Look kCovers[] = {kRed, kBlue, kGreen, kSplit, kRed, kGreen};
        for (f32 x = -kWide * 0.5f + kThick + 0.02f; x < kWide * 0.5f - kThick - 0.08f;) {
            const f32 thick = 0.035f + 0.035f * b.chance(), high = 0.24f + 0.1f * b.chance(), deep = 0.17f + 0.06f * b.chance();
            if (b.chance() < 0.18f) {
                x += 0.09f;
                continue;
            }
            const Vec3 at{x + thick * 0.5f, y + kThick * 0.5f + high * 0.5f + 0.001f, 0.04f};
            b.box({thick, high, deep}, kCovers[static_cast<u32>(b.chance() * 5.99f)], at).strength = 0.2f;
            x += thick + 0.002f;
        }
    }
}

void buildChest(Builder& b) {
    constexpr f32 kWide = 0.9f, kDeep = 0.56f, kHigh = 0.42f, kThick = 0.03f;
    constexpr f32 kSigns[] = {-1.0f, 1.0f};
    b.box({kWide, kThick, kDeep}, kPlank, {0, 0.02f, 0}).pieces = 3;
    for (const f32 z : kSigns) {
        for (u32 i = 0; i < 2; ++i) {
            geometry::FracturePart& board = b.box({kWide, kHigh * 0.5f - 0.003f, kThick}, kPlank, {0, 0.036f + kHigh * (0.25f + 0.5f * static_cast<f32>(i)), z * (kDeep - kThick) * 0.5f});
            board.pieces = 2;
            board.stretch = {3, 1, 1};
        }
        for (u32 i = 0; i < 2; ++i) b.box({kThick, kHigh * 0.5f - 0.003f, kDeep - 2.0f * kThick - 0.002f}, kPlank, {z * (kWide - kThick) * 0.5f, 0.036f + kHigh * (0.25f + 0.5f * static_cast<f32>(i)), 0});
    }
    // The lid is a part of a barrel, on its side
    const f32 lid = 0.036f + kHigh + 0.004f, radius = kDeep * 0.5f;
    const Quat lying = about({0, 0, 1}, -kHalfPi);
    const Ring wood[] = {{-kWide * 0.5f, radius - 0.025f, radius}, {kWide * 0.5f, radius - 0.025f, radius}};
    for (u32 i = 0; i < 6; ++i) {
        // Around x, from the front over the top to the back
        const f32 from = kHalfPi + kPi * static_cast<f32>(i) / 6.0f + 0.004f;
        geometry::FracturePart& board = b.add(makeShell(wood, from, from + kPi / 6.0f - 0.008f, 2), kPlank, {0, lid, 0}, lying);
        board.pieces = i % 2 ? 2 : 1;
        board.stretch = {3, 1, 1};
    }
    for (const f32 x : kSigns) {
        const Ring iron[] = {{x * 0.3f - 0.025f, radius + 0.001f, radius + 0.01f}, {x * 0.3f + 0.025f, radius + 0.001f, radius + 0.01f}};
        for (u32 i = 0; i < 3; ++i) b.add(makeShell(iron, kHalfPi + kPi * static_cast<f32>(i) / 3.0f, kHalfPi + kPi * static_cast<f32>(i + 1) / 3.0f - 0.002f, 4), kIron, {0, lid, 0}, lying);
        b.box({0.05f, kHigh, 0.01f}, kIron, {x * 0.3f, 0.036f + kHigh * 0.5f, kDeep * 0.5f + 0.006f});
        // The round sides of the lid
        Vec2 half[9];
        for (u32 k = 0; k < 9; ++k) half[k] = Vec2{cos(kPi * static_cast<f32>(k) / 8.0f), sin(kPi * static_cast<f32>(k) / 8.0f)} * (radius - 0.028f);
        EditableMesh cheek = geometry::makePrism(half, kThick);
        geometry::projectUvs(cheek, 1.0f, {1, 0, 0});
        b.add(static_cast<EditableMesh&&>(cheek), kPlank, {x * (kWide - kThick) * 0.5f, lid, 0}, about(kUp, kHalfPi));
    }
    b.box({0.12f, 0.14f, 0.014f}, kBrass, {0, 0.036f + kHigh - 0.09f, kDeep * 0.5f + 0.008f});
    // Gold
    for (u32 i = 0; i < 48; ++i) {
        const Vec3 at{-0.36f + 0.09f * static_cast<f32>(i % 8) + 0.005f, 0.036f + 0.0055f + 0.0112f * static_cast<f32>(i / 24), -0.09f + 0.09f * static_cast<f32>(i / 8 % 3)};
        b.add(geometry::makeCylinder(0.04f, 0.0105f, 12), kGold, at).strength = 0.5f;
    }
}

constexpr Vec3 kDoor{1.7f, 2.5f, 0.06f};
void buildDoor(Builder& b) {
    for (u32 i = 0; i < 5; ++i) {
        geometry::FracturePart& board = b.box({kDoor.x / 5.0f - 0.004f, kDoor.y, kDoor.z}, kPlank, {kDoor.x * (-0.4f + 0.2f * static_cast<f32>(i)), kDoor.y * 0.5f, 0});
        board.pieces = 6;
        board.stretch = {1, 4, 1};
    }
    constexpr f32 kBands[] = {0.4f, 1.25f, 2.1f};
    for (const f32 y : kBands) {
        for (u32 i = 0; i < 5; ++i) b.box({kDoor.x / 5.0f - 0.001f, 0.08f, 0.012f}, kIron, {kDoor.x * (-0.4f + 0.2f * static_cast<f32>(i)), y, kDoor.z * 0.5f + 0.007f});
    }
    b.add(geometry::makeTorus(0.07f, 0.011f, 16, 8), kBrass, {0.55f, 1.12f, kDoor.z * 0.5f + 0.03f}, about({1, 0, 0}, kHalfPi)).strength = 0.5f;
    b.box({0.06f, 0.06f, 0.03f}, kBrass, {0.55f, 1.19f, kDoor.z * 0.5f + 0.017f});
}

// --- Things of clay and stone -------------------------------------------------------------------------------------------------------

// Hollow: up the inner side, over the rim, and down the outer one.
void buildPot(Builder& b, Span<const Vec2> outside, f32 thick, u32 pieces, Look look) {
    Array<Vec2> outline;
    outline.push({0, outside.back().y + thick * 1.6f});
    for (u32 i = static_cast<u32>(outside.size()); i-- > 0;) {
        const f32 up = i + 1 == outside.size() ? thick * 1.6f : 0.0f;
        outline.push({max(outside[i].x - thick, 0.004f), outside[i].y + up});
    }
    for (const Vec2& p : outside) outline.push(p);
    outline.push({0, outside.back().y});
    b.add(geometry::makeLathe(outline, 20), look, {}, {}, 0.9f).pieces = pieces;
}

void buildWall(Builder& b) {
    constexpr f32 kWide = 3.0f, kHigh = 2.6f, kDeep = 0.36f;
    constexpr u32 kRows = 10, kColumns = 6;
    const f32 high = kHigh / static_cast<f32>(kRows), wide = kWide / static_cast<f32>(kColumns);
    for (u32 row = 0; row < kRows; ++row) {
        f32 from = -kWide * 0.5f;
        for (u32 i = 0; from < kWide * 0.5f - 0.01f; ++i) {
            const f32 to = min(from + (i == 0 && row % 2 ? wide * 0.5f : wide), kWide * 0.5f);
            const f32 out = 0.03f * (b.chance() - 0.5f);
            b.box({to - from - 0.005f, high - 0.005f, kDeep + 0.03f * (b.chance() - 0.5f)}, kRock, {(from + to) * 0.5f, high * (static_cast<f32>(row) + 0.5f), out});
            from = to;
        }
    }
}

void buildColumn(Builder& b) {
    b.box({0.8f, 0.2f, 0.8f}, kRock, {0, 0.1f, 0}).pieces = 3;
    const Vec2 foot[] = {{0, 0.36f}, {0.3f, 0.36f}, {0.36f, 0.31f}, {0.37f, 0.25f}, {0.36f, 0.201f}, {0, 0.201f}};
    b.add(geometry::makeLathe(foot, 20), kRock).pieces = 3;
    constexpr u32 kDrums = 4;
    for (u32 i = 0; i < kDrums; ++i) {
        const f32 r = 0.29f - 0.012f * static_cast<f32>(i);
        b.add(geometry::makeCylinder(r, 0.446f, 20), kRock, {0, 0.362f + 0.45f * (static_cast<f32>(i) + 0.5f), 0}, about(kUp, 0.7f * static_cast<f32>(i))).pieces = 5;
    }
    b.box({0.7f, 0.14f, 0.7f}, kRock, {0, 2.235f, 0}).pieces = 4;
}

void buildIdol(Builder& b) {
    b.box({0.9f, 0.5f, 0.9f}, kRock, {0, 0.25f, 0}).pieces = 6;
    // Somebody old, in a wide coat, with folded arms
    const Vec2 coat[] = {{0, 1.86f}, {0.12f, 1.86f}, {0.27f, 1.78f}, {0.33f, 1.62f}, {0.3f, 1.35f}, {0.25f, 1.1f}, {0.29f, 0.8f}, {0.37f, 0.502f}, {0, 0.502f}};
    geometry::FracturePart& body = b.add(geometry::makeLathe(coat, 20), kRock, {}, {}, 0.8f);
    body.pieces = 16;
    const Vec2 head[] = {{0, 2.32f}, {0.08f, 2.27f}, {0.15f, 2.16f}, {0.165f, 2.05f}, {0.14f, 1.94f}, {0.1f, 1.862f}, {0, 1.862f}};
    b.add(geometry::makeLathe(head, 18), kRock, {}, {}, 0.8f).pieces = 4;
    constexpr f32 kSigns[] = {-1.0f, 1.0f};
    for (const f32 x : kSigns) {
        b.add(geometry::makeCapsule(0.085f, 0.56f, 14, 5), kRock, {x * 0.2f, 1.38f, 0.29f}, about({0, 0, 1}, x * 1.05f)).pieces = 2;
        b.add(geometry::makeUvSphere(0.022f, 10, 6), kEmber, {x * 0.055f, 2.1f, 0.15f});
    }
}

// --- Things of metal, and fire ------------------------------------------------------------------------------------------------------

void addEmbers(Builder& b, Vec3 middle, f32 radius, u32 count, f32 size) {
    const auto turned = [&] { return about(normalize(Vec3{b.chance() - 0.5f, b.chance() - 0.5f, b.chance() + 0.1f}), kTwoPi * b.chance()); };
    b.add(geometry::makeIcoSphere(size * 1.35f, 1), kCoal, middle, turned()).strength = 0.3f;
    for (u32 i = 0; i < count; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / static_cast<f32>(count);
        b.add(geometry::makeIcoSphere(size * (0.8f + 0.4f * b.chance()), 1), kCoal, middle + Vec3{cos(a) * radius, 0.01f * b.chance(), sin(a) * radius}, turned()).strength = 0.3f;
    }
}

// Sticks out of a wall along +z.
void buildTorch(Builder& b) {
    b.box({0.13f, 0.3f, 0.02f}, kIron, {0, 0, 0.01f});
    b.box({0.03f, 0.03f, 0.17f}, kIron, {0, 0.04f, 0.105f});
    const Quat tilted = about({1, 0, 0}, 0.3f);
    const Vec3 middle{0, 0.05f, 0.21f};
    const Ring grip[] = {{-0.02f, 0.029f, 0.043f}, {0.02f, 0.029f, 0.043f}};
    for (u32 i = 0; i < 2; ++i) b.add(makeShell(grip, kPi * static_cast<f32>(i), kPi * static_cast<f32>(i + 1) - 0.01f, 5), kIron, middle, tilted);
    const Vec2 handle[] = {{0, 0.2f}, {0.036f, 0.2f}, {0.027f, -0.02f}, {0.02f, -0.36f}, {0, -0.36f}};
    geometry::FracturePart& stick = b.add(geometry::makeLathe(handle, 10), kPlank, middle, tilted);
    stick.pieces = 5;
    stick.stretch = {1, 3, 1};
    const Vec2 bowl[] = {{0, 0.21f}, {0.045f, 0.21f}, {0.082f, 0.33f}, {0.092f, 0.33f}, {0.055f, 0.197f}, {0, 0.197f}};
    b.add(geometry::makeLathe(bowl, 14), kIron, middle, tilted).pieces = 5;
    addEmbers(b, middle + tilted.rotate({0, 0.27f, 0}), 0.042f, 5, 0.026f);
}

void buildBrazier(Builder& b) {
    constexpr f32 kHigh = 0.86f;
    for (u32 i = 0; i < 3; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 3.0f;
        const Vec3 out{cos(a), 0, sin(a)}, foot = out * 0.3f + Vec3{0, 0.015f, 0}, top = out * 0.17f + Vec3{0, kHigh - 0.13f, 0};
        geometry::FracturePart& leg = b.box({0.035f, distance(foot, top), 0.035f}, kIron, (foot + top) * 0.5f, Quat::fromTo(kUp, normalize(top - foot)));
        leg.pieces = 2;
        leg.stretch = {1, 3, 1};
        b.box({0.02f, 0.02f, 0.25f}, kIron, out * 0.12f + Vec3{0, 0.3f, 0}, Quat::lookRotation(out));
    }
    const Vec2 bowl[] = {{0, kHigh - 0.14f}, {0.16f, kHigh - 0.12f}, {0.29f, kHigh}, {0.32f, kHigh}, {0.185f, kHigh - 0.15f}, {0, kHigh - 0.17f}};
    b.add(geometry::makeLathe(bowl, 20), kIron, {}, {}, 0.8f).pieces = 9;
    addEmbers(b, {0, kHigh - 0.085f, 0}, 0.11f, 7, 0.052f);
    for (u32 i = 0; i < 9; ++i) {
        const f32 a = kTwoPi * (static_cast<f32>(i) + 0.5f) / 9.0f;
        b.add(geometry::makeIcoSphere(0.04f, 1), kCoal, Vec3{cos(a) * 0.19f, kHigh - 0.055f, sin(a) * 0.19f}, about({0, 1, 0}, a * 2.7f)).strength = 0.3f;
    }
}

void buildGear(Builder& b, GearSize size, bool brass) {
    const f32 pitch = size.radius, tooth = kPi * size.radius / static_cast<f32>(size.teeth), deep = 0.13f, rim = min(pitch * 0.2f, 0.11f);
    const f32 root = pitch - tooth * 0.62f, tip = pitch + tooth * 0.55f, inner = root - rim, sector = kTwoPi / static_cast<f32>(size.teeth);
    const Look look = brass ? kBrass : kIron;
    const auto at = [](f32 r, f32 a) { return Vec2{r * cos(a), r * sin(a)}; };
    for (u32 i = 0; i < size.teeth; ++i) {
        const f32 a = sector * static_cast<f32>(i), half = sector * 0.5f - 0.002f;
        const Vec2 outline[] = {at(inner, a - half), at(root, a - half), at(root, a - sector * 0.27f), at(tip, a - sector * 0.13f), at(tip, a + sector * 0.13f), at(root, a + sector * 0.27f), at(root, a + half), at(inner, a + half), at(inner / cos(half) * 0.999f, a)};
        EditableMesh mesh = geometry::makePrism(outline, deep);
        for (u32 f = 0; f < mesh.faceCount(); ++f) mesh.setFaceSmooth(f, false);
        b.add(static_cast<EditableMesh&&>(mesh), look);
    }
    const u32 spokes = size.teeth >= 18 ? 6 : 4;
    const f32 hub = min(pitch * 0.24f, 0.14f);
    for (u32 i = 0; i < spokes; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / static_cast<f32>(spokes) + (spokes == 6 ? sector : 0.0f) * 0.5f, middle = (hub + inner) * 0.5f;
        b.box({inner - hub + 0.012f, max(pitch * 0.12f, 0.05f), deep * 0.55f}, look, {middle * cos(a), middle * sin(a), 0}, about({0, 0, 1}, a));
    }
    b.add(geometry::makeCylinder(hub, deep * 1.25f, 24), brass ? kIron : kBrass, {}, about({1, 0, 0}, kHalfPi)).pieces = 3;
}

constexpr f32 kCrown = 0.78f; // of the chandelier: its radius
void buildChandelier(Builder& b) {
    // Hangs from the origin
    b.add(geometry::makeTorus(0.05f, 0.012f, 14, 8), kIron, {0, -0.06f, 0}, about({1, 0, 0}, kHalfPi));
    b.add(geometry::makeCylinder(0.035f, 0.68f, 12), kIron, {0, -0.45f, 0}).pieces = 2;
    b.add(geometry::makeCylinder(0.1f, 0.1f, 16), kPlank, {0, -0.75f, 0}).pieces = 2;
    const Ring rim[] = {{-0.79f, kCrown - 0.035f, kCrown + 0.035f}, {-0.71f, kCrown - 0.035f, kCrown + 0.035f}};
    for (u32 i = 0; i < kCandles; ++i) {
        const f32 from = kTwoPi * (static_cast<f32>(i) - 0.5f) / static_cast<f32>(kCandles);
        b.add(makeShell(rim, from, from + kTwoPi / static_cast<f32>(kCandles) - 0.004f, 4), kPlank).pieces = 2;
        const Vec3 wick = candleAt(i);
        b.add(geometry::makeCylinder(0.05f, 0.016f, 14), kIron, {wick.x, -0.702f, wick.z});
        b.add(geometry::makeCylinder(0.024f, 0.14f, 12), kWax, {wick.x, -0.622f, wick.z});
    }
    for (u32 i = 0; i < 4; ++i) {
        const f32 a = kHalfPi * static_cast<f32>(i), middle = (kCrown + 0.06f) * 0.5f;
        const Vec3 out{cos(a), 0, sin(a)};
        b.box({0.045f, 0.05f, kCrown - 0.12f}, kPlank, out * middle + Vec3{0, -0.75f, 0}, Quat::lookRotation(out));
        const Vec3 low = out * (kCrown - 0.02f) + Vec3{0, -0.72f, 0}, high{0, -0.16f, 0};
        b.box({0.014f, distance(low, high), 0.014f}, kIron, (low + high) * 0.5f, Quat::fromTo(kUp, normalize(high - low)));
    }
}

// On a wall, along +z: a drum with the end of a rope.
void buildWinch(Builder& b) {
    for (u32 i = 0; i < 2; ++i) b.box({0.19f, 0.62f, 0.04f}, kPlank, {i ? 0.0965f : -0.0965f, 0, 0.02f}).pieces = 3;
    constexpr f32 kSigns[] = {-1.0f, 1.0f};
    for (const f32 x : kSigns) b.box({0.03f, 0.13f, 0.2f}, kIron, {x * 0.15f, 0, 0.142f});
    b.add(geometry::makeCylinder(0.065f, 0.265f, 16), kPlank, {0, 0, 0.17f}, about({0, 0, 1}, kHalfPi)).pieces = 4;
    b.add(geometry::makeCylinder(0.085f, 0.14f, 16), kPaper, {0, 0, 0.17f}, about({0, 0, 1}, kHalfPi)).pieces = 4; // the rope around it
    b.box({0.02f, 0.2f, 0.03f}, kIron, {0.177f, 0.07f, 0.17f});
    b.add(geometry::makeCylinder(0.016f, 0.12f, 10), kPlank, {0.245f, 0.15f, 0.17f}, about({0, 0, 1}, kHalfPi));
}

bool buildParts(Kind kind, Builder& b, geometry::FractureSettings& settings) {
    b.random = Pcg32(static_cast<u32>(kind) * 97 + 5);
    settings.seed = static_cast<u64>(kind) * 31 + 3;
    settings.insideMaterial = infoOf(kind).stuff == Stuff::Wood ? kSplit : infoOf(kind).stuff == Stuff::Clay ? kShard : infoOf(kind).stuff == Stuff::Stone ? kRubble : kIron;
    switch (kind) {
    case Kind::Crate: buildCrate(b, 0.86f, 4); break;
    case Kind::Box: buildCrate(b, 0.55f, 3); break;
    case Kind::Barrel: buildBarrel(b); break;
    case Kind::Vase: {
        const Vec2 outside[] = {{0.115f, 0.72f}, {0.07f, 0.64f}, {0.07f, 0.58f}, {0.16f, 0.47f}, {0.205f, 0.36f}, {0.19f, 0.24f}, {0.12f, 0.09f}, {0.095f, 0.03f}, {0.11f, 0.0f}};
        buildPot(b, outside, 0.016f, 20, kGlaze);
        break;
    }
    case Kind::Urn: {
        const Vec2 outside[] = {{0.24f, 0.98f}, {0.18f, 0.9f}, {0.2f, 0.82f}, {0.32f, 0.66f}, {0.36f, 0.48f}, {0.31f, 0.27f}, {0.2f, 0.08f}, {0.2f, 0.0f}};
        buildPot(b, outside, 0.024f, 30, kClay);
        break;
    }
    case Kind::Jug: {
        const Vec2 outside[] = {{0.06f, 0.3f}, {0.045f, 0.25f}, {0.08f, 0.17f}, {0.095f, 0.1f}, {0.075f, 0.02f}, {0.07f, 0.0f}};
        buildPot(b, outside, 0.01f, 10, kClay);
        break;
    }
    case Kind::Torch: buildTorch(b); break;
    case Kind::Brazier: buildBrazier(b); break;
    case Kind::Table: buildTable(b); break;
    case Kind::Stool:
    case Kind::Chair: buildStool(b); break;
    case Kind::Shelf: buildShelf(b); break;
    case Kind::Chest: buildChest(b); break;
    case Kind::Door: buildDoor(b); break;
    case Kind::Wall: buildWall(b); break;
    case Kind::Column: buildColumn(b); break;
    case Kind::Idol: buildIdol(b); break;
    case Kind::GearLarge:
    case Kind::GearSmall: buildGear(b, gearOf(kind), false); break;
    case Kind::GearMiddle: buildGear(b, gearOf(kind), true); break;
    case Kind::Chandelier: buildChandelier(b); break;
    case Kind::Winch: buildWinch(b); break;
    case Kind::Count: return false;
    }
    return true;
}

} // namespace

const KindInfo& infoOf(Kind kind) {
    static constexpr KindInfo kInfos[kKinds] = {
        {"crate", Stuff::Wood, 3, 600, 2500, 3.0f, 4.6f},       {"box", Stuff::Wood, 2, 600, 2500, 2.0f, 4.8f},
        {"barrel", Stuff::Wood, 3, 700, 2500, 3.0f, 4.6f},      {"vase", Stuff::Clay, 1, 1800, 5000, 30.0f, 3.6f},
        {"urn", Stuff::Clay, 2, 1800, 7000, 5.0f, 3.4f},         {"jug", Stuff::Clay, 1, 1800, 2500, 30.0f, 3.8f},
        {"torch", Stuff::Metal, 1, 1500, 9000, 30.0f, 3.8f},    {"brazier", Stuff::Metal, 2, 1800, 9000, 6.0f, 4.0f},
        {"table", Stuff::Wood, 3, 650, 800, 6.0f, 4.0f},       {"stool", Stuff::Wood, 2, 650, 3000, 2.0f, 4.6f},
        {"chair", Stuff::Wood, 2, 650, 3000, 2.5f, 4.4f},
        {"bookcase", Stuff::Wood, 3, 600, 2500, 5.0f, 3.6f},    {"chest", Stuff::Wood, 3, 800, 6000, 4.0f, 4.0f},
        {"door", Stuff::Wood, 3, 600, 9000, 12.0f, 5.0f},       {"wall", Stuff::Stone, 3, 1500, 9000, 110.0f, 3.8f},
        {"column", Stuff::Stone, 3, 1500, 6000, 70.0f, 3.0f},   {"idol", Stuff::Stone, 3, 1500, 6000, 70.0f, 3.0f},
        {"great gear", Stuff::Metal, 3, 2500, 60000, 40.0f, 4.0f}, {"brass gear", Stuff::Metal, 3, 2500, 60000, 40.0f, 4.0f},
        {"small gear", Stuff::Metal, 2, 2500, 60000, 40.0f, 4.0f}, {"chandelier", Stuff::Metal, 2, 1200, 700, 6.0f, 4.0f},
        {"winch", Stuff::Wood, 1, 700, 9000, 30.0f, 4.0f},
    };
    return kInfos[static_cast<u32>(kind)];
}

u32 modelOf(Kind kind) {
    switch (kind) {
    case Kind::Crate: return models::findKind("Breakables/Crate");
    case Kind::Box: return models::findKind("Breakables/Box");
    case Kind::Barrel: return models::findKind("Breakables/Barrel");
    case Kind::Vase: return models::findKind("Breakables/Vase");
    case Kind::Urn: return models::findKind("Breakables/Urn");
    case Kind::Jug: return models::findKind("Breakables/Jug");
    case Kind::Torch: return models::findKind("Breakables/Torch");
    case Kind::Brazier: return models::findKind("Breakables/Brazier");
    case Kind::Table: return models::findKind("Breakables/Table");
    case Kind::Stool: return models::findKind("Breakables/Stool");
    case Kind::Chair: return models::findKind("Breakables/Chair");
    case Kind::Shelf: return models::findKind("Breakables/Shelf");
    case Kind::Chest: return models::findKind("Breakables/Chest");
    case Kind::Chandelier: return models::findKind("Breakables/Chandelier");
    default: return models::kNoKind;
    }
}

GearSize gearOf(Kind kind) {
    if (kind == Kind::GearLarge) return {24, 0.9f};
    if (kind == Kind::GearMiddle) return {14, 0.525f};
    return {10, 0.375f};
}

Vec3 candleAt(u32 index) {
    const f32 a = kTwoPi * static_cast<f32>(index) / static_cast<f32>(kCandles);
    return {kCrown * cos(a), -0.54f, -kCrown * sin(a)};
}

bool BreakableKit::assemble(Kind kind, geometry::Fracture& out) {
    Builder builder;
    geometry::FractureSettings settings;
    return buildParts(kind, builder, settings) && geometry::assembleFracture(builder.parts, settings, kGap, out);
}

geometry::Mesh makeSlab(Vec3 size, f32 repeats, Vec3 up, Vec2 shift) {
    EditableMesh mesh = geometry::makeCube(size);
    geometry::projectUvs(mesh, repeats, up);
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) mesh.setUv(h, mesh.uv(h) + shift);
    return mesh.toMesh(0.6f);
}

namespace {
void addLooks(render::Scene& scene, render::MaterialId (&looks)[kLooks]) {
    const auto plain = [&](u32 color, f32 roughness, f32 metallic) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color);
        desc.roughness = roughness;
        desc.metallic = metallic;
        return scene.addMaterial(desc);
    };
    looks[kPlank] = basics::addMaterial(scene, basics::makeWood(512, colorFromHex(0x9C8054), colorFromHex(0x57442B)), 1.6f);
    looks[kSplit] = basics::addMaterial(scene, basics::makeWood(256, colorFromHex(0xD9B27C), colorFromHex(0xB0824E)), 2.5f);
    looks[kIron] = plain(0x55585E, 0.5f, 1.0f);
    looks[kBrass] = plain(0xB98A45, 0.36f, 1.0f);
    looks[kRock] = basics::addMaterial(scene, basics::makeStones(256, 1, 1, colorFromHex(0xA39A8C), colorFromHex(0x8E867A)), 0.9f);
    looks[kRubble] = plain(0xB4AA99, 0.95f, 0.0f);
    looks[kClay] = basics::addMaterial(scene, basics::makeGlaze(512, colorFromHex(0xB5653A), colorFromHex(0x3A2A22)), 1.0f);
    looks[kGlaze] = basics::addMaterial(scene, basics::makeGlaze(512, colorFromHex(0xD8CDB4), colorFromHex(0x274E86)), 1.0f);
    looks[kShard] = plain(0xC98B62, 0.9f, 0.0f);
    render::MaterialDesc ember;
    ember.baseColor = colorFromHex(0x1A0D08);
    ember.roughness = 0.95f;
    ember.emissive = colorFromHex(0xFF5A14);
    ember.emissiveIntensity = 260.0f;
    looks[kEmber] = scene.addMaterial(ember);
    looks[kCoal] = basics::addCoals(scene);
    looks[kGold] = plain(0xF2C14A, 0.24f, 1.0f);
    looks[kWax] = plain(0xEFE6CF, 0.5f, 0.0f);
    looks[kRed] = plain(0x7E2A22, 0.7f, 0.0f);
    looks[kBlue] = plain(0x2B4468, 0.7f, 0.0f);
    looks[kGreen] = plain(0x37543A, 0.7f, 0.0f);
    looks[kPaper] = plain(0xC9B48A, 0.95f, 0.0f);
}

void takeLooks(models::ModelLibrary& library, render::MaterialId (&looks)[kLooks]) {
    looks[kPlank] = library.material("WoodOak"), looks[kSplit] = library.material("WoodPale"), looks[kIron] = library.material("Iron");
    looks[kBrass] = library.material("Brass"), looks[kRock] = library.material("StoneCut"), looks[kRubble] = library.material("StoneRough");
    looks[kClay] = library.material("Clay"), looks[kGlaze] = library.material("Glaze", 0xD8CDB4), looks[kShard] = library.material("Terracotta");
    looks[kEmber] = library.material("Ember"), looks[kCoal] = library.material("Coal"), looks[kGold] = library.material("Gold"), looks[kWax] = library.material("Wax");
    looks[kRed] = library.material("LeatherPale", 0x7E2A22), looks[kBlue] = library.material("LeatherPale", 0x2B4468), looks[kGreen] = library.material("LeatherPale", 0x37543A);
    looks[kPaper] = library.material("Paper");
}
} // namespace

bool BreakableKit::make(runtime::Engine& engine, models::ModelLibrary* library) {
    render::Scene* const scene = engine.headless() ? nullptr : &engine.scene();
    render::MaterialId looks[kLooks] = {};
    if (scene && library) takeLooks(*library, looks);
    else if (scene) addLooks(*scene, looks);
    wood = looks[kPlank], iron = looks[kIron], stone = looks[kRock], brass = looks[kBrass];

    for (u32 i = 0; i < kKinds; ++i) {
        if (const u32 better = library ? modelOf(static_cast<Kind>(i)) : models::kNoKind; better != models::kNoKind) {
            m_bounds[i] = Aabb::empty();
            for (u32 version = 1; version <= models::versionsOf(better); ++version) {
                const Aabb box = models::boundsOf(better, version);
                m_bounds[i].expand(box.min), m_bounds[i].expand(box.max);
            }
            continue;
        }
        Builder builder;
        geometry::FractureSettings settings;
        if (!buildParts(static_cast<Kind>(i), builder, settings) || !m_models[i].build(scene, builder.parts, settings, kGap, looks)) {
            NT_LOG_ERROR("Medieval", "The %s cannot be built", infoOf(static_cast<Kind>(i)).name);
            return false;
        }
        m_bounds[i] = Aabb::empty();
        for (const physics::DestructibleData::Piece& piece : m_models[i].data().pieces()) {
            m_bounds[i].min = min(m_bounds[i].min, piece.bounds.min);
            m_bounds[i].max = max(m_bounds[i].max, piece.bounds.max);
        }
    }
    return true;
}

} // namespace nt::packs::medieval
