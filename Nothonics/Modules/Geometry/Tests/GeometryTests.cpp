#include <Nothonics/Geometry/Clay.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Boolean.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Geometry/ConvexHull.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Geometry/Modeling.h>
#include <Nothonics/Geometry/Optimize.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Simplify.h>
#include <Nothonics/Geometry/Subdivision.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::geometry;

namespace {

Mat4 translation(Vec3 t) {
    Mat4 m = Mat4::identity();
    m.columns[3] = Vec4{t, 1.0f};
    return m;
}

EditableMesh translated(EditableMesh m, Vec3 t) {
    m.transform(translation(t));
    return m;
}

bool closedManifold(const EditableMesh& m) { return m.isClosed() && m.isManifold(); }

// The face whose normal points most along `dir`.
u32 faceFacing(const EditableMesh& m, Vec3 dir) {
    u32 best = 0;
    for (u32 f = 1; f < m.faceCount(); ++f) {
        if (dot(m.faceNormal(f), dir) > dot(m.faceNormal(best), dir)) best = f;
    }
    return best;
}

} // namespace

// --- Mesh format, normals, tangents ----------------------------------------------------------------------

NT_TEST(GeometryMesh, StreamsBoundsAndInterleaving) {
    Mesh m = makeCube().toMesh();
    String error;
    NT_EXPECT(m.validate(&error));
    NT_EXPECT_EQ(m.vertexCount(), 24u); // flat faces split corners
    NT_EXPECT_EQ(m.triangleCount(), 12u);
    NT_EXPECT_NEAR(m.surfaceArea(), 6.0f, 1e-4f);
    NT_EXPECT_NEAR(m.volume(), 1.0f, 1e-4f);
    const Aabb box = m.bounds();
    NT_EXPECT_NEAR(box.min.x, -0.5f, 1e-6f);
    NT_EXPECT_NEAR(box.max.z, 0.5f, 1e-6f);
    const Sphere s = m.boundingSphere();
    for (const Vec3& p : m.positions) NT_EXPECT(distance(p, s.center) <= s.radius + 1e-4f);
    NT_EXPECT(s.radius < 0.9f);
    Mesh both = m;
    both.submeshes.clear();
    both.append(m, translation({3, 0, 0}));
    NT_EXPECT(both.validate());
    NT_EXPECT_EQ(both.vertexCount(), 48u);
    NT_EXPECT_EQ(both.resolvedSubmeshes().size(), 2u);
    NT_EXPECT_NEAR(both.volume(), 2.0f, 1e-3f);
    // A mirroring transform keeps triangles outward.
    Mesh mirrored = m;
    Mat4 flip = Mat4::identity();
    flip.columns[0] = Vec4{-1, 0, 0, 0};
    mirrored.transform(flip);
    NT_EXPECT_NEAR(mirrored.volume(), 1.0f, 1e-4f);
    // Bitangents are mirrored like any other direction.
    NT_REQUIRE(mirrored.tangents.size() == m.tangents.size() && !m.tangents.empty());
    for (u32 i = 0; i < m.tangents.size(); ++i) {
        const Vec3 before = cross(m.normals[i], m.tangents[i].xyz()) * m.tangents[i].w;
        const Vec3 after = cross(mirrored.normals[i], mirrored.tangents[i].xyz()) * mirrored.tangents[i].w;
        NT_EXPECT_NEAR(length(after - Vec3{-before.x, before.y, before.z}), 0.0f, 1e-4f);
    }
    // Interleaving.
    const VertexLayout layout = VertexLayout::compact();
    NT_EXPECT_EQ(layout.stride, 28u);
    Array<u8> bytes;
    interleave(m, layout, bytes);
    NT_EXPECT_EQ(bytes.size(), 28u * 24u);
    f32 x;
    __builtin_memcpy(&x, bytes.data(), 4);
    NT_EXPECT_EQ(x, m.positions[0].x);
    const i8 nz = static_cast<i8>(bytes[layout.elements[1].offset + 2]);
    NT_EXPECT(abs(static_cast<f32>(nz) / 127.0f - m.normals[0].z) < 0.01f);
    Mesh broken = m;
    broken.indices.push(999);
    broken.indices.push(0);
    broken.indices.push(1);
    NT_EXPECT(!broken.validate(&error));
}

NT_TEST(GeometryMesh, NormalsTangentsAndWelding) {
    // Smooth sphere normals point outward.
    Mesh sphere = makeUvSphere(1.0f, 32, 16).toMesh();
    for (u32 v = 0; v < sphere.vertexCount(); ++v) NT_EXPECT(dot(sphere.normals[v], normalize(sphere.positions[v])) > 0.98f);
    // A crease angle splits the cube's corners into 3 normals each.
    Mesh cube = makeCube().toMesh();
    cube.normals.clear();
    cube.uvs.clear();
    cube.tangents.clear();
    deduplicateVertices(cube);
    NT_EXPECT_EQ(cube.vertexCount(), 8u);
    generateNormals(cube, 0.5f);
    NT_EXPECT_EQ(cube.vertexCount(), 24u);
    Mesh smooth = cube;
    smooth.normals.clear();
    deduplicateVertices(smooth);
    generateNormals(smooth);
    NT_EXPECT_EQ(smooth.vertexCount(), 8u);
    for (u32 v = 0; v < 8; ++v) NT_EXPECT(dot(smooth.normals[v], normalize(smooth.positions[v])) > 0.99f);
    // Tangents: unit, perpendicular to normals, along +u.
    Mesh plane = makePlane({2, 2}, 2, 2).toMesh();
    NT_EXPECT(generateTangents(plane));
    for (u32 v = 0; v < plane.vertexCount(); ++v) {
        NT_EXPECT_NEAR(length(plane.tangents[v].xyz()), 1.0f, 1e-4f);
        NT_EXPECT(abs(dot(plane.tangents[v].xyz(), plane.normals[v])) < 1e-4f);
        NT_EXPECT(plane.tangents[v].x > 0.99f); // u grows along +x
    }
    Mesh flat = makeIcoSphere(1.0f, 1).toMesh();
    generateFlatNormals(flat);
    NT_EXPECT_EQ(flat.vertexCount(), flat.triangleCount() * 3);
    unweld(sphere);
    NT_EXPECT_EQ(sphere.vertexCount(), sphere.indices.size());
    deduplicateVertices(sphere);
    NT_EXPECT(sphere.vertexCount() < sphere.indices.size());
    Mesh sparse = makeCube().toMesh();
    sparse.positions.push(Vec3{9, 9, 9});
    sparse.normals.push(Vec3{});
    sparse.uvs.push(Vec2{});
    sparse.tangents.push(Vec4{});
    NT_EXPECT_EQ(removeUnusedVertices(sparse), 24u);

    // Boards of two woods, one after the other
    Mesh boards;
    for (u32 i = 0; i < 5; ++i) {
        Mesh board = makeCube().toMesh();
        board.submeshes.clear();
        board.submeshes.push(Submesh{0, board.indices.size(), i % 2 ? 7u : 3u});
        boards.append(board, Mat4::translation({static_cast<f32>(i) * 2.0f, 0, 0}));
    }
    const f32 volume = boards.volume();
    NT_EXPECT_EQ(boards.submeshes.size(), 5u);
    mergeSubmeshes(boards);
    NT_REQUIRE(boards.validate() && boards.submeshes.size() == 2);
    NT_EXPECT(boards.submeshes[0].material == 3 && boards.submeshes[0].indexCount == 36 * 3 && boards.submeshes[1].material == 7);
    NT_EXPECT_NEAR(boards.volume(), volume, 1e-4f);
}

// --- Editable mesh and primitives -----------------------------------------------------------------------

NT_TEST(GeometryPrimitives, ClosedAndCorrectVolumes) {
    struct Case {
        const char* name;
        EditableMesh mesh;
        f32 volume;
        f32 tolerance;
        i32 euler;
    };
    const f32 pi = kPi;
    const Vec2 cup[] = {{0, 0.1f}, {0.4f, 0.1f}, {0.4f, 1.0f}, {0.5f, 1.0f}, {0.5f, 0.0f}, {0, 0}}; // hollow, from the inside out
    Case cases[] = {
        {"cube", makeCube({1, 2, 3}, 2), 6.0f, 1e-3f, 2},
        {"uv sphere", makeUvSphere(0.5f, 64, 32), 4.0f / 3.0f * pi * 0.125f, 0.01f, 2},
        {"ico sphere", makeIcoSphere(0.5f, 4), 4.0f / 3.0f * pi * 0.125f, 0.01f, 2},
        {"cylinder", makeCylinder(0.5f, 2.0f, 64, 3), pi * 0.25f * 2.0f, 0.01f, 2},
        {"cone", makeCone(0.5f, 1.0f, 64), pi * 0.25f / 3.0f, 0.01f, 2},
        {"torus", makeTorus(1.0f, 0.25f, 96, 48), 2.0f * pi * pi * 1.0f * 0.0625f, 0.01f, 0},
        {"capsule", makeCapsule(0.25f, 1.5f, 64, 16), pi * 0.0625f * 1.0f + 4.0f / 3.0f * pi * 0.015625f, 0.01f, 2},
        {"cup", makeLathe(cup, 64), pi * (0.25f - 0.16f * 0.9f), 0.01f, 2},
    };
    const Vec2 angle[] = {{0, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 3}, {0, 3}}; // like an L
    const EditableMesh prism = makePrism(angle, 0.5f);
    NT_EXPECT(closedManifold(prism));
    NT_EXPECT_NEAR(prism.volume(), 2.0f, 1e-4f);
    NT_EXPECT_NEAR(prism.toMesh().volume(), 2.0f, 1e-4f);
    EditableMesh wall = makeCube({3, 2, 0.5f});
    projectUvs(wall, 2.0f);
    for (u32 f = 0; f < wall.faceCount(); ++f) {
        // As large on the texture as on the wall
        const u32 h = wall.faceHalfEdge(f);
        for (u32 k = 0; k < 4; ++k) NT_EXPECT_NEAR(length(wall.uv(h + (k + 1) % 4) - wall.uv(h + k)), 2.0f * distance(wall.position(wall.faceVertex(f, k)), wall.position(wall.faceVertex(f, (k + 1) % 4))), 1e-4f);
    }
    for (Case& c : cases) {
        const bool ok = closedManifold(c.mesh);
        if (!ok) NT_LOG_ERROR("GeometryTests", "%s is not closed", c.name);
        NT_EXPECT(ok);
        const f32 v = c.mesh.volume();
        const bool volumeOk = abs(v - c.volume) <= c.volume * c.tolerance;
        if (!volumeOk) NT_LOG_ERROR("GeometryTests", "%s volume %f, expected %f", c.name, v, c.volume);
        NT_EXPECT(volumeOk);
        NT_EXPECT_EQ(c.mesh.eulerCharacteristic(), c.euler);
        const Mesh m = c.mesh.toMesh();
        NT_EXPECT(m.validate());
        NT_EXPECT(abs(m.volume() - c.volume) <= c.volume * c.tolerance);
    }
    EditableMesh plane = makePlane({2, 1}, 4, 2);
    NT_EXPECT_EQ(plane.faceCount(), 8u);
    NT_EXPECT_EQ(plane.vertexCount(), 15u);
    NT_EXPECT(!plane.isClosed());
    NT_EXPECT(plane.faceNormal(0).y > 0.99f);
    Array<Array<u32>> loops;
    boundaryLoops(plane, loops);
    NT_EXPECT_EQ(loops.size(), 1u);
    NT_EXPECT_EQ(loops[0].size(), 12u);
}

NT_TEST(GeometryEditable, HalfEdgesAndTriangulation) {
    EditableMesh cube = makeCube();
    NT_EXPECT_EQ(cube.vertexCount(), 8u);
    NT_EXPECT_EQ(cube.faceCount(), 6u);
    NT_EXPECT_EQ(cube.edgeCount(), 12u);
    for (u32 h = 0; h < cube.halfEdgeCount(); ++h) {
        const u32 t = cube.twin(h);
        NT_EXPECT(t != kNone);
        NT_EXPECT_EQ(cube.twin(t), h);
        NT_EXPECT_EQ(cube.origin(t), cube.target(h));
        NT_EXPECT_EQ(cube.next(cube.prev(h)), h);
    }
    for (u32 v = 0; v < 8; ++v) NT_EXPECT_EQ(cube.valence(v), 3u);
    NT_EXPECT(cube.findHalfEdge(0, 1) != kNone || cube.findHalfEdge(1, 0) != kNone);
    // Welding a triangle soup back into a cube.
    const EditableMesh welded = EditableMesh::fromMesh(makeCube().toMesh());
    NT_EXPECT_EQ(welded.vertexCount(), 8u);
    NT_EXPECT(closedManifold(welded));
    // A concave L-shaped polygon triangulates with the right area.
    EditableMesh l;
    const Vec3 pts[6] = {{0, 0, 0}, {2, 0, 0}, {2, 1, 0}, {1, 1, 0}, {1, 2, 0}, {0, 2, 0}};
    u32 ids[6];
    for (u32 i = 0; i < 6; ++i) ids[i] = l.addVertex(pts[i]);
    l.addFace(Span<const u32>(ids, 6));
    NT_EXPECT_NEAR(l.faceArea(0), 3.0f, 1e-5f);
    const Mesh lm = l.toMesh();
    NT_EXPECT_EQ(lm.triangleCount(), 4u);
    NT_EXPECT_NEAR(lm.surfaceArea(), 3.0f, 1e-5f);
    // Removing faces opens the mesh; flipping inverts the volume.
    EditableMesh open = makeCube();
    const u32 top = faceFacing(open, {0, 1, 0});
    open.removeFaces(Span<const u32>(&top, 1));
    NT_EXPECT(!open.isClosed());
    NT_EXPECT(open.isBoundaryVertex(open.faceVertex(faceFacing(open, {1, 0, 0}), 2)) || open.edgeCount() == 12u);
    EditableMesh flipped = makeCube();
    flipped.flipFaces();
    NT_EXPECT_NEAR(flipped.volume(), -1.0f, 1e-5f);
    // Materials become submeshes.
    EditableMesh two = makeCube();
    two.setFaceMaterial(0, 3);
    const Mesh tm = two.toMesh();
    NT_EXPECT_EQ(tm.submeshes.size(), 2u);
}

// --- Modeling ------------------------------------------------------------------------------------------------

NT_TEST(GeometryModeling, ExtrudeInsetAndLoopCut) {
    EditableMesh m = makeCube();
    u32 top = faceFacing(m, {0, 1, 0});
    const Array<u32> extruded = extrudeFaces(m, Span<const u32>(&top, 1), 1.0f);
    NT_EXPECT_EQ(m.faceCount(), 10u);
    NT_EXPECT(closedManifold(m));
    NT_EXPECT_NEAR(m.volume(), 2.0f, 1e-4f);
    NT_EXPECT_NEAR(m.faceCenter(extruded[0]).y, 1.5f, 1e-5f);

    EditableMesh inset = makeCube();
    top = faceFacing(inset, {0, 1, 0});
    const Array<u32> inner = insetFaces(inset, Span<const u32>(&top, 1), 0.1f);
    NT_EXPECT_EQ(inset.faceCount(), 10u);
    NT_EXPECT(closedManifold(inset));
    NT_EXPECT_NEAR(inset.faceArea(inner[0]), 0.64f, 1e-4f);
    NT_EXPECT_NEAR(inset.volume(), 1.0f, 1e-4f);
    insetFaces(inset, Span<const u32>(inner.data(), 1), 0.05f, -0.2f); // a recess
    NT_EXPECT(closedManifold(inset));
    NT_EXPECT(inset.volume() < 1.0f);

    // A loop cut around the cube: four quads split, still closed.
    EditableMesh cut = makeCube();
    const u32 face = faceFacing(cut, {0, 0, 1});
    const u32 cuts = loopCut(cut, cut.faceHalfEdge(face), 0.25f);
    NT_EXPECT_EQ(cuts, 4u);
    NT_EXPECT_EQ(cut.faceCount(), 10u);
    NT_EXPECT_EQ(cut.vertexCount(), 12u);
    NT_EXPECT(closedManifold(cut));
    NT_EXPECT_NEAR(cut.volume(), 1.0f, 1e-4f);
}

NT_TEST(GeometryModeling, OpenEdges) {
    // A hole in a cube: filled again, and pulled out into a chimney.
    EditableMesh open = makeCube();
    const u32 top = faceFacing(open, {0, 1, 0});
    Array<u32> rim;
    open.faceVertices(top, rim);
    open.removeFaces(Span<const u32>(&top, 1));
    Array<u32> edges;
    for (u32 h = 0; h < open.halfEdgeCount(); ++h) {
        if (open.isBoundaryEdge(h)) edges.push(h);
    }
    NT_REQUIRE(edges.size() == 4);
    EditableMesh filled = open;
    NT_EXPECT(fillHole(filled, edges[2]) != kNone && closedManifold(filled) && abs(filled.volume() - 1.0f) < 1e-5f);
    NT_EXPECT(fillHole(filled, 0) == kNone);
    EditableMesh made = open;
    NT_EXPECT(makeFace(made, rim, {0, -1, 0}) != kNone && closedManifold(made) && abs(made.volume() - 1.0f) < 1e-5f); // as its neighbors
    EditableMesh taller = open;
    const Array<u32> sides = extrudeEdges(taller, edges, 0.5f);
    NT_EXPECT(sides.size() == 4 && taller.isManifold() && taller.faceCount() == 9 && taller.vertexCount() == 12);
    NT_EXPECT_NEAR(taller.bounds().max.y, 1.0f, 1e-5f); // straight up, as the walls go
    for (u32 h = 0; h < taller.halfEdgeCount(); ++h) {
        if (taller.isBoundaryEdge(h)) NT_EXPECT_NEAR(taller.position(taller.origin(h)).y, 1.0f, 1e-5f);
    }
    // One alone in space looks where it is told to.
    EditableMesh alone;
    const u32 ids[] = {alone.addVertex({0, 0, 0}), alone.addVertex({1, 0, 1}), alone.addVertex({1, 0, 0}), alone.addVertex({0, 0, 1})};
    NT_EXPECT(makeFace(alone, ids, {0, -1, 0}) == 0 && alone.faceNormal(0).y < -0.99f && abs(alone.faceArea(0) - 1.0f) < 1e-5f);
    // An edge of a plane, with the corner between two of them
    EditableMesh plane = makePlane({2, 2});
    const u32 two[] = {0, 1};
    NT_EXPECT_EQ(extrudeEdges(plane, two, 0.5f).size(), 2u);
    NT_EXPECT(plane.vertexCount() == 7 && abs(plane.bounds().min.y) < 1e-6f && abs(plane.bounds().max.y) < 1e-6f);
    NT_EXPECT_NEAR(max(plane.bounds().size().x, plane.bounds().size().z), 2.5f, 1e-4f);
}

NT_TEST(GeometryModeling, DissolveAndFlip) {
    // A cut that is taken back leaves the cube, without the vertices on its edges.
    EditableMesh cut = makeCube();
    loopCut(cut, cut.faceHalfEdge(faceFacing(cut, {0, 0, 1})), 0.25f);
    Array<u32> edges;
    for (u32 h = 0; h < cut.halfEdgeCount(); ++h) {
        if (cut.origin(h) >= 8 && cut.target(h) >= 8 && cut.origin(h) < cut.target(h)) edges.push(h);
    }
    NT_REQUIRE(edges.size() == 4);
    NT_EXPECT_EQ(dissolveEdges(cut, edges), 4u);
    NT_EXPECT(cut.faceCount() == 6 && cut.vertexCount() == 8 && closedManifold(cut) && abs(cut.volume() - 1.0f) < 1e-5f);
    // Real corners stay: two sides of the cube become one bent polygon.
    const u32 edge = cut.faceHalfEdge(0);
    NT_EXPECT_EQ(dissolveEdges(cut, Span<const u32>(&edge, 1)), 1u);
    NT_EXPECT(cut.faceCount() == 5 && cut.vertexCount() == 8 && closedManifold(cut));
    // All edges of a grid at once, with those that the joined polygons share twice.
    EditableMesh grid = makePlane({1, 1}, 4, 4);
    edges.clear();
    for (u32 h = 0; h < grid.halfEdgeCount(); ++h) edges.push(h);
    dissolveEdges(grid, edges);
    NT_EXPECT(grid.faceCount() == 1 && grid.vertexCount() == 4 && abs(grid.faceArea(0) - 1.0f) < 1e-5f);

    EditableMesh two = makeCube();
    EditableMesh other = makeCube();
    other.transform(Mat4::translation({3, 0, 0}));
    two.append(other);
    const u32 one = 8;
    const Array<u32> part = connectedFaces(two, Span<const u32>(&one, 1));
    NT_EXPECT(part.size() == 6 && part[0] == 6 && part[5] == 11);
    flipFaces(two, part);
    NT_EXPECT(two.isManifold() && abs(two.volume()) < 1e-5f);
    const EditableMesh copy = copyFaces(two, part);
    NT_EXPECT(copy.vertexCount() == 8 && copy.faceCount() == 6 && abs(copy.volume() + 1.0f) < 1e-4f && copy.bounds().min.x > 2.4f);
}

NT_TEST(GeometryModeling, LoopsAndRings) {
    const EditableMesh cube = makeCube({1, 1, 1}, 4);
    for (u32 h = 0; h < cube.halfEdgeCount(); h += 7) {
        const Array<u32> ring = edgeRing(cube, h);
        NT_EXPECT_EQ(ring.size(), 16u); // around the cube
    }
    for (u32 n = 1; n <= 40; ++n) NT_EXPECT(makeCube({0.7f, 1.3f, 3.1f}, n).isClosed());
    const EditableMesh odd = makeCube({1, 1, 1}, 3);
    for (u32 h = 0; h < odd.halfEdgeCount(); ++h) NT_EXPECT_EQ(edgeRing(odd, h).size(), 12u);
    const EditableMesh torus = makeTorus(0.5f, 0.2f, 12, 8);
    const Array<u32> around = edgeLoop(torus, 0), across = edgeLoop(torus, torus.next(0));
    NT_EXPECT((around.size() == 12 && across.size() == 8) || (around.size() == 8 && across.size() == 12));
    const EditableMesh plane = makePlane({1, 1}, 3, 2);
    u32 open = 0, inner = 0;
    while (!plane.isBoundaryEdge(open)) ++open;
    while (plane.isBoundaryEdge(inner)) ++inner;
    NT_EXPECT_EQ(edgeLoop(plane, open).size(), 10u);
    const u32 straight = edgeLoop(plane, inner).size(); // from side to side
    NT_EXPECT(straight == 2 || straight == 3);
    NT_EXPECT(edgeRing(plane, open).size() == 3 || edgeRing(plane, open).size() == 4);
}

NT_TEST(GeometryModeling, Bevel) {
    EditableMesh one = makeCube();
    const u32 h = one.faceHalfEdge(0);
    bevelEdges(one, Span<const u32>(&h, 1), 0.1f);
    NT_EXPECT(closedManifold(one));
    NT_EXPECT_EQ(one.faceCount(), 7u);
    NT_EXPECT(one.volume() < 1.0f && one.volume() > 0.98f);

    EditableMesh all = makeCube();
    Array<u32> edges;
    for (u32 e = 0; e < all.halfEdgeCount(); ++e) {
        if (e < all.twin(e)) edges.push(e);
    }
    NT_EXPECT_EQ(edges.size(), 12u);
    bevelEdges(all, edges.span(), 0.1f);
    NT_EXPECT(closedManifold(all));
    NT_EXPECT_EQ(all.faceCount(), 26u); // 6 faces, 12 edge quads, 8 corner triangles
    NT_EXPECT_EQ(all.vertexCount(), 24u);
    NT_EXPECT(all.volume() < 1.0f && all.volume() > 0.9f);
}

NT_TEST(GeometryModeling, BridgeWeldMergeMirror) {
    // Two cubes joined by a tunnel between facing faces.
    EditableMesh m = makeCube();
    m.append(translated(makeCube(), {3, 0, 0}));
    NT_EXPECT_EQ(m.eulerCharacteristic(), 4);
    u32 right = 0, left = 0;
    for (u32 f = 0; f < m.faceCount(); ++f) {
        const Vec3 c = m.faceCenter(f);
        if (c.x > 0.49f && c.x < 0.51f) right = f;
        if (c.x > 2.49f && c.x < 2.51f) left = f;
    }
    NT_EXPECT(bridgeFaces(m, right, left));
    NT_EXPECT(closedManifold(m));
    NT_EXPECT_EQ(m.faceCount(), 14u);
    NT_EXPECT_EQ(m.eulerCharacteristic(), 2);
    NT_EXPECT_NEAR(m.volume(), 4.0f, 1e-3f); // two cubes plus a 1x1x2 tunnel

    // Welding an unwelded soup.
    EditableMesh soup = EditableMesh::fromMesh(makeCube().toMesh(), false);
    NT_EXPECT_EQ(soup.vertexCount(), 24u);
    NT_EXPECT(!soup.isClosed());
    NT_EXPECT_EQ(weldVertices(soup, 1e-5f), 16u);
    NT_EXPECT(closedManifold(soup));

    // Merging a face's vertices collapses it (a pyramid from the top face).
    EditableMesh pyramid = makeCube();
    const u32 top = faceFacing(pyramid, {0, 1, 0});
    Array<u32> verts;
    pyramid.faceVertices(top, verts);
    mergeVertices(pyramid, verts.span());
    NT_EXPECT_EQ(pyramid.vertexCount(), 5u);
    NT_EXPECT_EQ(pyramid.faceCount(), 5u);
    NT_EXPECT(closedManifold(pyramid));
    NT_EXPECT_NEAR(pyramid.volume(), 1.0f / 3.0f, 1e-4f);

    // Mirroring a plane across its right edge joins the halves.
    EditableMesh plane = makePlane({1, 1});
    mirror(plane, {1, 0, 0}, 0.5f);
    NT_EXPECT_EQ(plane.vertexCount(), 6u);
    NT_EXPECT_EQ(plane.faceCount(), 2u);
    NT_EXPECT(plane.faceNormal(1).y > 0.99f);
    Array<Array<u32>> loops;
    boundaryLoops(plane, loops);
    NT_EXPECT_EQ(loops.size(), 1u);
    // Mirroring half a box closes it.
    EditableMesh half = makeCube();
    const u32 side = faceFacing(half, {1, 0, 0});
    half.removeFaces(Span<const u32>(&side, 1));
    half.transform(translation({-0.5f, 0, 0}));
    mirror(half, {1, 0, 0}, 0.0f);
    NT_EXPECT(closedManifold(half));
    NT_EXPECT_NEAR(half.volume(), 2.0f, 1e-4f);
}

NT_TEST(GeometryModeling, Booleans) {
    const EditableMesh a = makeCube();
    const EditableMesh b = translated(makeCube(), {0.5f, 0.5f, 0.5f});
    const EditableMesh u = booleanOp(a, b, BooleanOp::Union);
    const EditableMesh s = booleanOp(a, b, BooleanOp::Subtract);
    const EditableMesh i = booleanOp(a, b, BooleanOp::Intersect);
    NT_EXPECT_NEAR(u.volume(), 1.875f, 1e-3f);
    NT_EXPECT_NEAR(s.volume(), 0.875f, 1e-3f);
    NT_EXPECT_NEAR(i.volume(), 0.125f, 1e-3f);
    NT_EXPECT(u.isClosed());
    NT_EXPECT(s.isClosed());
    NT_EXPECT(i.isClosed());
    // A drilled block: a cylinder through a cube.
    const EditableMesh drilled = booleanOp(makeCube(), makeCylinder(0.25f, 2.0f, 32), BooleanOp::Subtract);
    const f32 hole = makeCylinder(0.25f, 1.0f, 32).volume();
    NT_EXPECT_NEAR(drilled.volume(), 1.0f - hole, 1e-3f);
    NT_EXPECT(drilled.isClosed());
    NT_EXPECT_EQ(drilled.eulerCharacteristic(), 0); // a hole through: genus 1
}

NT_TEST(GeometryModeling, CatmullClark) {
    const EditableMesh cube = makeCube();
    const EditableMesh once = subdivideCatmullClark(cube, 1);
    NT_EXPECT_EQ(once.faceCount(), 24u);
    NT_EXPECT_EQ(once.vertexCount(), 26u);
    NT_EXPECT(closedManifold(once));
    const EditableMesh twice = subdivideCatmullClark(cube, 2);
    NT_EXPECT_EQ(twice.faceCount(), 96u);
    for (u32 f = 0; f < twice.faceCount(); ++f) NT_EXPECT_EQ(twice.faceSize(f), 4u);
    // It converges inside the cage, toward a rounded shape.
    NT_EXPECT(twice.volume() < once.volume() && once.volume() < 1.0f);
    NT_LOG_INFO("GeometryTests", "Catmull-Clark cube volume: %.4f, %.4f", once.volume(), twice.volume());
    NT_EXPECT_NEAR(once.volume(), 0.4167f, 2e-3f);
    NT_EXPECT(twice.volume() > 0.3f);
    // Boundaries stay where the cage's boundary is (end points of a plane edge stay fixed).
    const EditableMesh plane = subdivideCatmullClark(makePlane({2, 2}, 2, 2), 1);
    NT_EXPECT_EQ(plane.faceCount(), 16u);
    const Aabb box = plane.bounds();
    NT_EXPECT_NEAR(box.max.x, 1.0f, 1e-5f);
}

// --- UVs ------------------------------------------------------------------------------------------------------

NT_TEST(GeometryUv, UnwrapAndPack) {
    // A flat grid is one chart, mapped without distortion (angles and relative areas kept).
    EditableMesh plane = makePlane({2, 1}, 8, 4);
    const u32 planeCharts = unwrapUvs(plane);
    NT_EXPECT_EQ(planeCharts, 1u);
    for (u32 f = 0; f < plane.faceCount(); ++f) {
        const u32 h = plane.faceHalfEdge(f);
        const Vec2 a = plane.uv(h), b = plane.uv(h + 1), c = plane.uv(h + 2);
        const f32 e1 = length(b - a), e2 = length(c - b);
        NT_EXPECT_NEAR(e1, e2, 0.02f * e1); // square cells stay square
        NT_EXPECT(abs(dot(normalize(b - a), normalize(c - b))) < 0.02f);
    }
    // A sphere splits into several charts, all inside the unit square without overlap.
    EditableMesh sphere = makeUvSphere(1.0f, 32, 16);
    const u32 charts = unwrapUvs(sphere);
    NT_EXPECT(charts >= 4);
    Array<u32> chartOf;
    NT_EXPECT_EQ(findUvCharts(sphere, chartOf), charts);
    Array<Aabb> boxes;
    boxes.resize(charts);
    for (Aabb& b : boxes) b = Aabb::empty();
    f32 uvArea = 0.0f;
    bool inside = true;
    for (u32 f = 0; f < sphere.faceCount(); ++f) {
        const u32 first = sphere.faceHalfEdge(f), n = sphere.faceSize(f);
        f32 a = 0.0f;
        for (u32 i = 0; i < n; ++i) {
            const Vec2 p = sphere.uv(first + i), q = sphere.uv(first + (i + 1) % n);
            inside = inside && p.x >= -1e-4f && p.y >= -1e-4f && p.x <= 1.0001f && p.y <= 1.0001f;
            boxes[chartOf[f]].min = min(boxes[chartOf[f]].min, Vec3{p.x, p.y, 0});
            boxes[chartOf[f]].max = max(boxes[chartOf[f]].max, Vec3{p.x, p.y, 0});
            a += p.x * q.y - q.x * p.y;
        }
        NT_EXPECT(a > 0.0f); // front-facing in UV space
        uvArea += a * 0.5f;
    }
    NT_EXPECT(inside);
    NT_EXPECT(uvArea > 0.3f && uvArea < 1.0f);
    // Packed chart rectangles do not overlap (they were placed as rectangles with padding).
    u32 overlaps = 0;
    for (u32 i = 0; i < charts; ++i) {
        for (u32 j = i + 1; j < charts; ++j) {
            const Aabb& p = boxes[i];
            const Aabb& q = boxes[j];
            const f32 ox = min(p.max.x, q.max.x) - max(p.min.x, q.min.x);
            const f32 oy = min(p.max.y, q.max.y) - max(p.min.y, q.min.y);
            if (ox > 1e-4f && oy > 1e-4f) ++overlaps;
        }
    }
    // Principal-axis rotation makes chart boxes rotated rectangles of the placed ones: allow none.
    NT_EXPECT_EQ(overlaps, 0u);
    NT_EXPECT(packUvs(sphere) > 0.3f);
}

// --- Simplification and optimization ----------------------------------------------------------------------------

NT_TEST(GeometryOptimize, SimplifyAndLods) {
    Mesh sphere = makeIcoSphere(1.0f, 4).toMesh(); // smooth: one vertex per position
    const u32 before = sphere.triangleCount();
    const f32 volume = sphere.volume();
    SimplifySettings settings;
    settings.targetTriangles = before / 4;
    settings.maxError = 0.05f;
    const SimplifyResult r = simplify(sphere, settings);
    NT_EXPECT(r.triangles <= before / 4);
    NT_EXPECT(r.error < 0.05f);
    NT_EXPECT(abs(sphere.volume() - volume) < volume * 0.05f);
    EditableMesh check = EditableMesh::fromMesh(sphere);
    check.removeUnusedVertices();
    NT_EXPECT(closedManifold(check));
    // Seams (UV sphere poles and the u seam) stay intact: the result remains closed.
    Mesh uvSphere = makeUvSphere(1.0f, 48, 24).toMesh();
    settings.targetTriangles = uvSphere.triangleCount() / 3;
    simplify(uvSphere, settings);
    NT_EXPECT(EditableMesh::fromMesh(uvSphere).isClosed());
    // An error bound stops simplification of a cube (nothing can go without changing the shape).
    Mesh cube = makeCube({1, 1, 1}, 4).toMesh();
    settings.targetTriangles = 12;
    settings.maxError = 0.001f;
    simplify(cube, settings);
    NT_EXPECT_NEAR(cube.volume(), 1.0f, 1e-4f);
    // LODs.
    Array<Mesh> lods;
    generateLods(makeIcoSphere(1.0f, 4).toMesh(), 4, 0.5f, 0.1f, lods);
    NT_EXPECT_EQ(lods.size(), 4u);
    for (u32 i = 1; i < lods.size(); ++i) {
        NT_EXPECT(lods[i].triangleCount() < lods[i - 1].triangleCount());
        NT_EXPECT(lods[i].vertexCount() < lods[i - 1].vertexCount());
    }
}

NT_TEST(GeometryOptimize, VertexCacheFetchAndMeshlets) {
    Mesh grid = makePlane({1, 1}, 64, 64).toMesh();
    // Shuffle the triangles to make the order cache-hostile.
    Pcg32 random(7);
    const u32 tris = grid.triangleCount();
    for (u32 t = tris - 1; t > 0; --t) {
        const u32 o = random.nextBelow(t + 1);
        for (u32 k = 0; k < 3; ++k) {
            const u32 tmp = grid.indices[t * 3 + k];
            grid.indices[t * 3 + k] = grid.indices[o * 3 + k];
            grid.indices[o * 3 + k] = tmp;
        }
    }
    const f32 shuffled = averageCacheMissRatio(grid.indices.span(), grid.vertexCount());
    optimizeVertexCache(grid);
    const f32 optimized = averageCacheMissRatio(grid.indices.span(), grid.vertexCount());
    NT_LOG_INFO("GeometryTests", "ACMR shuffled %.3f, optimized %.3f", shuffled, optimized);
    NT_EXPECT(optimized < 0.8f);
    NT_EXPECT(optimized < shuffled * 0.5f);
    NT_EXPECT(grid.validate());
    // Fetch order: vertices appear in first-use order.
    optimizeVertexFetch(grid);
    u32 next = 0;
    bool ordered = true;
    for (u32 i : grid.indices) {
        if (i > next) ordered = false;
        if (i == next) ++next;
    }
    NT_EXPECT(ordered);
    // Meshlets cover every triangle once and respect the limits.
    Mesh sphere = makeIcoSphere(1.0f, 4).toMesh();
    Meshlets meshlets;
    buildMeshlets(sphere.indices.span(), sphere.positions.span(), meshlets, 64, 124);
    u32 covered = 0;
    for (const Meshlet& m : meshlets.meshlets) {
        NT_EXPECT(m.vertexCount <= 64 && m.triangleCount <= 124);
        covered += m.triangleCount;
        for (u32 v = 0; v < m.vertexCount; ++v) {
            const Vec3 p = sphere.positions[meshlets.vertices[m.vertexOffset + v]];
            NT_EXPECT(distance(p, m.sphere.xyz()) <= m.sphere.w + 1e-4f);
        }
        NT_EXPECT(m.cone.w <= 1.0f); // small patches of a sphere have cones
    }
    NT_EXPECT_EQ(covered, sphere.triangleCount());
    NT_EXPECT(meshlets.meshlets.size() <= sphere.triangleCount() / 60);
}

// --- Hulls, decomposition, BVH -------------------------------------------------------------------------------------

NT_TEST(GeometryHull, QuickhullAndDecomposition) {
    Pcg32 random(3);
    Array<Vec3> points;
    for (u32 i = 0; i < 500; ++i) points.push(Vec3{random.nextFloat(-0.5f, 0.5f), random.nextFloat(-0.5f, 0.5f), random.nextFloat(-0.5f, 0.5f)});
    for (u32 c = 0; c < 8; ++c) points.push(Vec3{(c & 1) ? 0.5f : -0.5f, (c & 2) ? 0.5f : -0.5f, (c & 4) ? 0.5f : -0.5f});
    ConvexHull hull;
    NT_REQUIRE(computeConvexHull(points.span(), hull));
    NT_EXPECT_EQ(hull.vertices.size(), 8u);
    NT_EXPECT_NEAR(hull.volume(), 1.0f, 1e-4f);
    NT_EXPECT(length(hull.centroid()) < 1e-4f);
    for (const Vec3& p : points) NT_EXPECT(hull.contains(p, 1e-4f));
    NT_EXPECT(!hull.contains(Vec3{0.6f, 0, 0}));
    const Mesh shown = toFlatMesh(hull);
    NT_EXPECT_EQ(shown.positions.size(), 36u);
    NT_REQUIRE(shown.normals.size() == 36u);
    for (u32 i = 0; i < 36; ++i) NT_EXPECT_NEAR(dot(shown.normals[i], shown.positions[i]), 0.5f, 1e-3f); // outwards
    // Points on a sphere: every one on the hull.
    Array<Vec3> sphere;
    for (u32 i = 0; i < 300; ++i) {
        const Vec3 d{random.nextFloat(-1, 1), random.nextFloat(-1, 1), random.nextFloat(-1, 1)};
        if (lengthSquared(d) > 0.01f) sphere.push(normalize(d));
    }
    NT_REQUIRE(computeConvexHull(sphere.span(), hull));
    NT_EXPECT_EQ(hull.vertices.size(), sphere.size());
    NT_EXPECT(hull.volume() > 3.5f && hull.volume() < 4.19f);
    // Degenerate input.
    const Vec3 flat[4] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    NT_EXPECT(!computeConvexHull(Span<const Vec3>(flat, 4), hull));

    // An L-shaped solid needs at least two hulls; together they cover it closely.
    EditableMesh l = booleanOp(makeCube({2, 1, 1}), translated(makeCube({1, 1, 1}), {-0.5f, 1.0f, 0.0f}), BooleanOp::Union);
    const Mesh lm = l.toMesh();
    Array<ConvexHull> hulls;
    ConvexDecompositionSettings settings;
    decomposeConvex(lm.positions.span(), lm.indices.span(), settings, hulls);
    NT_EXPECT(hulls.size() >= 2);
    f32 total = 0.0f;
    for (const ConvexHull& h : hulls) total += h.volume();
    NT_LOG_INFO("GeometryTests", "decomposition: %u hulls, %.3f volume (solid 3.0)", hulls.size(), total);
    NT_EXPECT(total > 2.9f && total < 3.8f);
    for (const Vec3& p : lm.positions) {
        bool covered = false;
        for (const ConvexHull& h : hulls) covered = covered || h.contains(p, 0.1f);
        NT_EXPECT(covered);
    }
}

NT_TEST(GeometryBvh, QueriesRaysAndRefit) {
    Pcg32 random(11);
    Array<Aabb> boxes;
    for (u32 i = 0; i < 2000; ++i) {
        const Vec3 c{random.nextFloat(-50, 50), random.nextFloat(-50, 50), random.nextFloat(-50, 50)};
        const Vec3 e{random.nextFloat(0.1f, 2), random.nextFloat(0.1f, 2), random.nextFloat(0.1f, 2)};
        boxes.push(Aabb{c - e, c + e});
    }
    Bvh bvh;
    bvh.build(boxes.span());
    NT_EXPECT(bvh.depth() < 40);
    NT_EXPECT_EQ(bvh.primitives().size(), 2000u);
    auto overlaps = [](const Aabb& a, const Aabb& b) {
        return a.min.x <= b.max.x && a.max.x >= b.min.x && a.min.y <= b.max.y && a.max.y >= b.min.y && a.min.z <= b.max.z && a.max.z >= b.min.z;
    };
    for (u32 q = 0; q < 50; ++q) {
        const Vec3 c{random.nextFloat(-50, 50), random.nextFloat(-50, 50), random.nextFloat(-50, 50)};
        const Aabb query{c - Vec3{5, 5, 5}, c + Vec3{5, 5, 5}};
        u32 found = 0, expected = 0;
        bvh.query(query, [&](u32 p) { found += overlaps(boxes[p], query) ? 1 : 0; });
        for (const Aabb& b : boxes) expected += overlaps(b, query) ? 1 : 0;
        NT_EXPECT_EQ(found, expected);
    }
    // Rays against a sphere mesh hit at the right distance.
    const Mesh sphere = makeIcoSphere(1.0f, 4).toMesh();
    Bvh tris;
    buildTriangleBvh(tris, sphere.positions.span(), sphere.indices.span());
    for (u32 r = 0; r < 100; ++r) {
        const Vec3 dir = normalize(Vec3{random.nextFloat(-1, 1), random.nextFloat(-1, 1), random.nextFloat(-1, 1)});
        RayHit hit;
        NT_REQUIRE(raycastTriangles(tris, sphere.positions.span(), sphere.indices.span(), -dir * 5.0f, dir, 100.0f, hit));
        NT_EXPECT(abs(hit.t - 4.0f) < 0.01f);
    }
    RayHit miss;
    NT_EXPECT(!raycastTriangles(tris, sphere.positions.span(), sphere.indices.span(), Vec3{5, 5, 5}, Vec3{1, 0, 0}, 100.0f, miss));
    // Refit after moving everything.
    for (Aabb& b : boxes) {
        b.min += Vec3{100, 0, 0};
        b.max += Vec3{100, 0, 0};
    }
    bvh.refit(boxes.span());
    NT_EXPECT(bvh.nodes()[0].min.x > 40.0f);
    u32 found = 0;
    bvh.query(Aabb{Vec3{40, -60, -60}, Vec3{160, 60, 60}}, [&](u32) { ++found; });
    NT_EXPECT_EQ(found, 2000u);
}

// --- Formats -------------------------------------------------------------------------------------------------------------

NT_TEST(GeometryFormats, GltfRoundTrip) {
    ModelData model;
    Mesh cube = makeCube().toMesh();
    cube.colors.resize(cube.vertexCount());
    for (u32 v = 0; v < cube.vertexCount(); ++v) cube.colors[v] = Vec4{0.5f, 0.25f, 1.0f, 1.0f};
    model.meshes.push(cube);
    Mesh sphere = makeUvSphere(0.5f, 16, 8).toMesh();
    sphere.submeshes.clear();
    sphere.joints.resize(sphere.vertexCount());
    sphere.weights.resize(sphere.vertexCount());
    for (u32 v = 0; v < sphere.vertexCount(); ++v) {
        sphere.joints[v].index[0] = 1;
        sphere.weights[v] = Vec4{1, 0, 0, 0};
    }
    model.meshes.push(sphere);
    MaterialInfo red;
    red.name = String("red");
    red.baseColor = {1, 0, 0, 1};
    red.metallic = 0.25f;
    red.roughness = 0.75f;
    red.baseColorTexture = 0;
    red.alphaMode = AlphaMode::Mask;
    red.doubleSided = true;
    model.materials.push(red);
    TextureInfo tex;
    tex.name = String("checker");
    tex.mimeType = String("image/png");
    tex.data.pushAll(u8{1}, u8{2}, u8{3}, u8{4}, u8{5});
    model.textures.push(tex);
    NodeInfo root, child;
    root.name = String("root");
    root.mesh = 0;
    root.children.push(1);
    root.local = translation({1, 2, 3});
    child.name = String("child");
    child.parent = 0;
    child.mesh = 1;
    child.skin = 0;
    child.local = translation({0, 1, 0});
    model.nodes.push(root);
    model.nodes.push(child);
    model.roots.push(0);
    SkinInfo skin;
    skin.joints.pushAll(0, 1);
    skin.inverseBindMatrices.push(Mat4::identity());
    skin.inverseBindMatrices.push(translation({0, -1, 0}));
    model.skins.push(skin);
    // Morph targets on the sphere, and an animation of the child.
    model.morphs.resize(2);
    MorphShape smile;
    smile.name = String("smile");
    smile.positions.resize(sphere.vertexCount());
    smile.positions[7] = Vec3{0, 0.5f, 0};
    model.morphs[1].shapes.push(smile);
    model.morphs[1].weights.push(0.25f);
    AnimationInfo animation;
    animation.name = String("wave");
    AnimationChannel turn;
    turn.node = 1;
    turn.path = AnimationChannel::Path::Rotation;
    turn.times.pushAll(0.0f, 1.5f);
    turn.values.pushAll(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    animation.channels.push(turn);
    AnimationChannel weights;
    weights.node = 1;
    weights.path = AnimationChannel::Path::Weights;
    weights.interpolation = AnimationChannel::Interpolation::Cubic;
    weights.times.pushAll(0.0f, 1.0f);
    weights.values.pushAll(0.0f, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f);
    animation.channels.push(weights);
    model.animations.push(animation);

    const GltfFormat formats[2] = {GltfFormat::Binary, GltfFormat::Embedded};
    for (GltfFormat format : formats) {
        Array<u8> bytes;
        NT_REQUIRE(exportGltf(model, format, bytes));
        ModelData back;
        String error;
        const bool ok = importGltf(bytes.span(), noResources, back, &error);
        if (!ok) NT_LOG_ERROR("GeometryTests", "glTF import: %s", error.cStr());
        NT_REQUIRE(ok);
        NT_EXPECT_EQ(back.meshes.size(), 2u);
        NT_EXPECT_EQ(back.meshes[0].vertexCount(), cube.vertexCount());
        NT_EXPECT_EQ(back.meshes[0].indices.size(), cube.indices.size());
        NT_EXPECT_EQ(back.meshes[0].colors.size(), cube.vertexCount());
        NT_EXPECT_NEAR(back.meshes[0].colors[3].y, 0.25f, 1e-6f);
        NT_EXPECT_EQ(back.meshes[0].tangents.size(), cube.vertexCount());
        NT_EXPECT_NEAR(back.meshes[0].volume(), 1.0f, 1e-4f);
        NT_EXPECT_EQ(back.meshes[1].joints[5].index[0], 1u);
        NT_EXPECT_EQ(back.materials.size(), 1u);
        NT_EXPECT(back.materials[0].name == "red");
        NT_EXPECT_NEAR(back.materials[0].roughness, 0.75f, 1e-6f);
        NT_EXPECT(back.materials[0].alphaMode == AlphaMode::Mask);
        NT_EXPECT(back.materials[0].doubleSided);
        NT_EXPECT_EQ(back.materials[0].baseColorTexture, 0);
        NT_EXPECT_EQ(back.textures.size(), 1u);
        NT_EXPECT_EQ(back.textures[0].data.size(), 5u);
        NT_EXPECT_EQ(back.nodes.size(), 2u);
        NT_EXPECT_EQ(back.nodes[1].parent, 0);
        NT_EXPECT_NEAR(back.worldMatrix(1).columns[3].y, 3.0f, 1e-6f);
        NT_EXPECT_EQ(back.skins.size(), 1u);
        NT_EXPECT_NEAR(back.skins[0].inverseBindMatrices[1].columns[3].y, -1.0f, 1e-6f);
        NT_REQUIRE(back.morphs.size() == 2 && back.morphs[1].shapes.size() == 1);
        NT_EXPECT(back.morphs[1].shapes[0].name == "smile");
        NT_EXPECT_NEAR(back.morphs[1].shapes[0].positions[7].y, 0.5f, 1e-6f);
        NT_EXPECT_NEAR(back.morphs[1].weights[0], 0.25f, 1e-6f);
        NT_REQUIRE(back.animations.size() == 1 && back.animations[0].channels.size() == 2);
        NT_EXPECT(back.animations[0].name == "wave");
        NT_EXPECT(back.animations[0].channels[0].path == AnimationChannel::Path::Rotation);
        NT_EXPECT_NEAR(back.animations[0].channels[0].times[1], 1.5f, 1e-6f);
        NT_EXPECT_NEAR(back.animations[0].channels[0].values[5], 1.0f, 1e-6f);
        NT_EXPECT(back.animations[0].channels[1].interpolation == AnimationChannel::Interpolation::Cubic);
        NT_EXPECT_NEAR(back.animations[0].channels[1].values[4], 0.4f, 1e-6f);
        const Mesh flat = back.flatten();
        NT_EXPECT_EQ(flat.vertexCount(), cube.vertexCount() + sphere.vertexCount());
        NT_EXPECT_NEAR(flat.bounds().max.x, 1.5f, 1e-4f);
    }
}

NT_TEST(GeometryFormats, GltfHandWritten) {
    // One triangle strip (two triangles) with a data-URI buffer: 4 positions then 4 u16 indices.
    const f32 positions[12] = {0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0};
    const u16 indices[4] = {0, 1, 2, 3};
    Array<u8> buffer;
    buffer.resize(56);
    __builtin_memcpy(buffer.data(), positions, 48);
    __builtin_memcpy(buffer.data() + 48, indices, 8);
    String uri;
    encodeBase64(buffer.span(), uri);
    String json = String::format(
        "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":56,\"uri\":\"data:application/octet-stream;base64,%s\"}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":48},{\"buffer\":0,\"byteOffset\":48,\"byteLength\":8}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":4,\"type\":\"SCALAR\"}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5}]}],"
        "\"nodes\":[{\"mesh\":0,\"translation\":[0,0,5],\"scale\":[2,2,2]}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0}",
        uri.cStr());
    ModelData model;
    String error;
    NT_REQUIRE(importGltf(Span<const u8>(reinterpret_cast<const u8*>(json.cStr()), json.size()), noResources, model, &error));
    NT_EXPECT_EQ(model.meshes[0].triangleCount(), 2u);
    NT_EXPECT_NEAR(model.meshes[0].surfaceArea(), 1.0f, 1e-6f);
    const Mesh flat = model.flatten();
    NT_EXPECT_NEAR(flat.surfaceArea(), 4.0f, 1e-5f);
    NT_EXPECT_NEAR(flat.bounds().min.z, 5.0f, 1e-6f);
    // An external buffer through the loader; a missing one fails cleanly.
    const char* external = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":56,\"uri\":\"mesh%20data.bin\"}]}";
    String requested;
    auto loader = [&](StringView name, Array<u8>& out) {
        requested = String(name);
        out = buffer;
        return true;
    };
    NT_EXPECT(importGltf(Span<const u8>(reinterpret_cast<const u8*>(external), __builtin_strlen(external)), loader, model, &error));
    NT_EXPECT(requested == "mesh data.bin");
    NT_EXPECT(!importGltf(Span<const u8>(reinterpret_cast<const u8*>(external), __builtin_strlen(external)), noResources, model, &error));
    NT_EXPECT(!importGltf(Span<const u8>(reinterpret_cast<const u8*>("{nope"), 5), noResources, model, &error));
    Array<u8> decoded;
    NT_EXPECT(decodeBase64("aGVsbG8=", decoded));
    NT_EXPECT_EQ(decoded.size(), 5u);
    NT_EXPECT_EQ(decoded[4], u8{'o'});
}

NT_TEST(GeometryFormats, ObjImport) {
    const char* obj =
        "# a cube top and a triangle\n"
        "mtllib materials.mtl\n"
        "v -1 0 -1\nv 1 0 -1\nv 1 0 1\nv -1 0 1\nv 0 2 0 1 0 0\n"
        "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
        "vn 0 1 0\n"
        "usemtl grass\n"
        "f 4/4/1 3/3/1 2/2/1 1/1/1\n"
        "usemtl \\\n"
        "  stone\n"
        "f -5 -4 -1\n";
    const char* mtl = "newmtl grass\nKd 0.1 0.8 0.1\nNs 10\nmap_Kd grass.png\nnewmtl stone\nKd 0.5 0.5 0.5\nd 0.5\n";
    auto loader = [&](StringView name, Array<u8>& out) {
        if (name != StringView("materials.mtl")) return false;
        out.resize(static_cast<u32>(__builtin_strlen(mtl)));
        __builtin_memcpy(out.data(), mtl, out.size());
        return true;
    };
    ModelData model;
    String error;
    NT_REQUIRE(importObj(obj, loader, model, &error));
    NT_EXPECT_EQ(model.meshes.size(), 1u);
    const Mesh& m = model.meshes[0];
    NT_EXPECT(m.validate());
    NT_EXPECT_EQ(m.triangleCount(), 3u);
    NT_EXPECT_EQ(m.submeshes.size(), 2u);
    NT_EXPECT_EQ(model.materials.size(), 2u);
    NT_EXPECT(model.materials[0].name == "grass");
    NT_EXPECT_NEAR(model.materials[0].baseColor.g, 0.8f, 1e-6f);
    NT_EXPECT(model.materials[0].roughness < 0.5f);
    NT_EXPECT_EQ(model.materials[0].baseColorTexture, 0);
    NT_EXPECT(model.textures[0].uri == "grass.png");
    NT_EXPECT(model.materials[1].alphaMode == AlphaMode::Blend);
    NT_EXPECT_EQ(m.uvs.size(), m.vertexCount());
    NT_EXPECT_EQ(m.colors.size(), m.vertexCount());
    // The quad faces up (CCW from above) with the given normal.
    NT_EXPECT_NEAR(m.normals[0].y, 1.0f, 1e-6f);
    NT_EXPECT_NEAR(m.surfaceArea(), 4.0f + sqrt(5.0f), 1e-3f);
    NT_EXPECT(!importObj("f 1 2 3\n", noResources, model, &error));
}

namespace {
bool parseGltf(const char* json, ModelData& out) {
    const StringView text(json);
    return importGltf({reinterpret_cast<const u8*>(text.data()), text.size()}, noResources, out);
}
// What code using an imported model relies on.
bool consistent(const ModelData& model) {
    for (const Mesh& mesh : model.meshes) {
        for (u32 i : mesh.indices) {
            if (i >= mesh.vertexCount()) return false;
        }
    }
    const i32 nodes = static_cast<i32>(model.nodes.size());
    for (const NodeInfo& node : model.nodes) {
        if (node.mesh >= static_cast<i32>(model.meshes.size()) || node.skin >= static_cast<i32>(model.skins.size()) || node.parent >= nodes) return false;
        for (i32 child : node.children) {
            if (child < 0 || child >= nodes) return false;
        }
    }
    for (i32 root : model.roots) {
        if (root < 0 || root >= nodes) return false;
    }
    for (const SkinInfo& skin : model.skins) {
        for (i32 joint : skin.joints) {
            if (joint < 0 || joint >= nodes) return false;
        }
    }
    return true;
}
} // namespace

NT_TEST(GeometryFormats, DamagedFiles) {
    ModelData model;
    model.meshes.push(makeCube().toMesh());
    NodeInfo root, child;
    root.mesh = 0;
    root.children.push(1);
    child.parent = 0;
    child.skin = 0;
    model.nodes.push(root);
    model.nodes.push(child);
    model.roots.push(0);
    SkinInfo skin;
    skin.joints.push(1);
    skin.inverseBindMatrices.push(Mat4::identity());
    model.skins.push(skin);
    const GltfFormat formats[] = {GltfFormat::Binary, GltfFormat::Embedded};
    bool allConsistent = true;
    for (GltfFormat format : formats) {
        Array<u8> bytes;
        exportGltf(model, format, bytes);
        test::fuzz(bytes.span(), [&](Span<const u8> damaged) {
            ModelData loaded;
            if (importGltf(damaged, noResources, loaded)) allConsistent = allConsistent && consistent(loaded);
        });
    }
    const StringView obj = "mtllib a.mtl\no x\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\nusemtl m\nf 1/1/1 2/1/1 3/1/1\nf -1//-1 -2//-1 -3//-1\n";
    test::fuzz({reinterpret_cast<const u8*>(obj.data()), obj.size()}, [&](Span<const u8> damaged) {
        ModelData loaded;
        if (importObj(StringView(reinterpret_cast<const char*>(damaged.data()), damaged.size()), noResources, loaded)) {
            allConsistent = allConsistent && consistent(loaded);
        }
    });
    NT_EXPECT(allConsistent);
}

NT_TEST(GeometryFormats, GltfRejectsBrokenReferences) {
    // 36 bytes of zeros: three vertices at the origin.
#define NT_GLTF_BUFFER "\"buffers\":[{\"byteLength\":36,\"uri\":\"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}],"
#define NT_GLTF_MESH "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
#define NT_GLTF_VIEW "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],"
#define NT_GLTF_ASSET "\"asset\":{\"version\":\"2.0\"}}"
    ModelData model;
    NT_EXPECT(parseGltf("{" NT_GLTF_BUFFER NT_GLTF_VIEW NT_GLTF_MESH "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," NT_GLTF_ASSET, model));
    const char* const broken[] = {
        // counts beyond the data, and so large that count * size overflows
        "{" NT_GLTF_BUFFER NT_GLTF_VIEW NT_GLTF_MESH "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"}]," NT_GLTF_ASSET,
        "{" NT_GLTF_BUFFER NT_GLTF_VIEW NT_GLTF_MESH "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":1431655766,\"type\":\"VEC3\"}]," NT_GLTF_ASSET,
        "{" NT_GLTF_BUFFER NT_GLTF_VIEW NT_GLTF_MESH "\"accessors\":[{\"componentType\":5126,\"count\":4294967295,\"type\":\"VEC3\"}]," NT_GLTF_ASSET,
        "{" NT_GLTF_BUFFER NT_GLTF_VIEW NT_GLTF_MESH "\"accessors\":[{\"bufferView\":0,\"byteOffset\":-12,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," NT_GLTF_ASSET,
        // elements that overlap, and a view past the buffer's end
        "{" NT_GLTF_BUFFER "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36,\"byteStride\":4}]," NT_GLTF_MESH
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," NT_GLTF_ASSET,
        "{" NT_GLTF_BUFFER "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":12,\"byteLength\":36}]," NT_GLTF_MESH
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," NT_GLTF_ASSET,
        // nodes: a child that does not exist, two parents, a loop
        "{\"nodes\":[{\"children\":[5]}]," NT_GLTF_ASSET,
        "{\"nodes\":[{\"children\":[2]},{\"children\":[2]},{}]," NT_GLTF_ASSET,
        "{\"nodes\":[{\"children\":[1]},{\"children\":[0]}]," NT_GLTF_ASSET,
        "{\"nodes\":[{}],\"skins\":[{\"joints\":[1]}]," NT_GLTF_ASSET,
    };
    for (const char* file : broken) {
        ModelData rejected;
        NT_EXPECT(!parseGltf(file, rejected));
    }
}

NT_TEST(GeometryFormats, GltfSparseAccessors) {
    // Positions start as zeros; the sparse part replaces vertex 2 with (1, 2, 3).
    // Buffer: u16 index 2, 2 bytes of padding, then three floats.
    ModelData model;
    NT_REQUIRE(parseGltf("{\"buffers\":[{\"byteLength\":16,\"uri\":\"data:application/octet-stream;base64,AgAAAAAAgD8AAABAAABAQA==\"}],"
                         "\"bufferViews\":[{\"buffer\":0,\"byteLength\":2},{\"buffer\":0,\"byteOffset\":4,\"byteLength\":12}],"
                         "\"accessors\":[{\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"sparse\":{\"count\":1,"
                         "\"indices\":{\"bufferView\":0,\"componentType\":5123},\"values\":{\"bufferView\":1}}}]," NT_GLTF_MESH NT_GLTF_ASSET, model));
    NT_REQUIRE(model.meshes.size() == 1 && model.meshes[0].vertexCount() == 3);
    NT_EXPECT(model.meshes[0].positions[1] == Vec3(0.0f, 0.0f, 0.0f));
    NT_EXPECT(model.meshes[0].positions[2] == Vec3(1.0f, 2.0f, 3.0f));
}

NT_TEST(Simplify, LodsShareVertices) {
    Mesh mesh = makeUvSphere(1.0f, 64, 32).toMesh();
    const u32 half = mesh.indices.size() / 6 * 3;
    mesh.submeshes.clear();
    mesh.submeshes.pushAll(Submesh{0, half, 3}, Submesh{half, mesh.indices.size() - half, 5});
    Array<MeshLod> lods;
    generateLods(mesh, 4, 0.5f, 0.05f, lods);
    NT_REQUIRE(lods.size() >= 3u);
    u32 before = mesh.indices.size();
    f32 error = 0.0f;
    for (const MeshLod& lod : lods) {
        NT_EXPECT(lod.indices.size() < before && !lod.indices.empty());
        NT_EXPECT(lod.error > 0.0f && lod.error >= error && lod.error < 0.2f);
        NT_EXPECT(lod.submeshes.size() == 2 && lod.submeshes[1].material == 5);
        for (u32 i : lod.indices) NT_EXPECT(i < mesh.vertexCount());
        before = lod.indices.size();
        error = lod.error;
    }
}

NT_TEST(GeometryUv, LightmapCoordinates) {
    for (u32 kind = 0; kind < 3; ++kind) {
        Mesh mesh = kind == 0 ? makeCube(Vec3{1.0f}).toMesh() : kind == 1 ? makeUvSphere(1.0f, 24, 12).toMesh() : makeTorus(1.0f, 0.3f, 24, 12).toMesh();
        const Mesh before = mesh;
        constexpr u32 kSize = 256;
        NT_REQUIRE(generateLightmapUvs(mesh, kSize));
        NT_REQUIRE(mesh.validate() && mesh.uvs2.size() == mesh.vertexCount() && mesh.triangleCount() == before.triangleCount());
        for (u32 i = 0; i < mesh.indices.size(); ++i) {
            NT_EXPECT(mesh.positions[mesh.indices[i]] == before.positions[before.indices[i]]);
            NT_EXPECT(mesh.normals[mesh.indices[i]] == before.normals[before.indices[i]]);
        }
        // No place in the texture belongs to two triangles.
        Array<u8> used;
        used.resize(kSize * kSize);
        u32 covered = 0, twice = 0;
        for (u32 t = 0; t < mesh.indices.size(); t += 3) {
            const f32 size = static_cast<f32>(kSize);
            const Vec2 a = mesh.uvs2[mesh.indices[t]] * size, b = mesh.uvs2[mesh.indices[t + 1]] * size, c = mesh.uvs2[mesh.indices[t + 2]] * size;
            const f32 area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (area == 0.0f) continue;
            for (u32 y = static_cast<u32>(max(min(a.y, min(b.y, c.y)), 0.0f)); y < kSize && static_cast<f32>(y) < max(a.y, max(b.y, c.y)); ++y) {
                for (u32 x = static_cast<u32>(max(min(a.x, min(b.x, c.x)), 0.0f)); x < kSize && static_cast<f32>(x) < max(a.x, max(b.x, c.x)); ++x) {
                    const Vec2 p{static_cast<f32>(x) + 0.5f, static_cast<f32>(y) + 0.5f};
                    const f32 u = ((p.x - a.x) * (c.y - a.y) - (p.y - a.y) * (c.x - a.x)) / area, v = ((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)) / area;
                    if (u <= 0.0f || v <= 0.0f || u + v >= 1.0f) continue;
                    twice += used[y * kSize + x];
                    used[y * kSize + x] = 1;
                    ++covered;
                }
            }
        }
        NT_LOG_INFO("Geometry", "Lightmap coordinates: %u vertices of %u, %u texels, %u twice", mesh.vertexCount(), before.vertexCount(), covered, twice);
        NT_EXPECT(covered > kSize * kSize / 4 && twice <= covered / 200);
    }
}

NT_TEST(GeometryFracture, PiecesFillTheSolid) {
    EditableMesh ring = makeTorus(1.0f, 0.35f, 24, 12);
    Mesh glass = booleanOp(makeCylinder(0.5f, 1.4f, 20), makeCylinder(0.42f, 1.32f, 20), BooleanOp::Subtract).toMesh(); // hollow, and closed
    struct Case {
        const char* name;
        Mesh mesh;
        u32 pieces;
    } cases[] = {{"box", makeCube({4, 2, 0.3f}).toMesh(), 40}, {"torus", ring.toMesh(), 24}, {"hollow", static_cast<Mesh&&>(glass), 16}, {"sphere", makeIcoSphere(1.0f, 2).toMesh(), 30}};
    for (const Case& c : cases) {
        FractureSettings settings;
        settings.pieces = c.pieces;
        Fracture broken;
        NT_REQUIRE(fractureMesh(c.mesh, settings, broken));
        f32 volume = 0.0f, inside = 0.0f, outside = 0.0f, bonded = 0.0f;
        u32 closed = 0;
        for (const FracturePiece& piece : broken.pieces) {
            NT_EXPECT(piece.mesh.validate());
            NT_EXPECT(piece.volume > 0.0f);
            NT_EXPECT_NEAR(piece.mesh.volume(), piece.volume, 1e-3f * piece.volume + 1e-6f);
            closed += EditableMesh::fromMesh(piece.mesh).isClosed() ? 1 : 0;
            volume += piece.volume;
            for (const Submesh& part : piece.mesh.resolvedSubmeshes()) {
                for (u32 i = part.firstIndex; i < part.firstIndex + part.indexCount; i += 3) {
                    const Vec3 a = piece.mesh.positions[piece.mesh.indices[i]];
                    const f32 area = 0.5f * length(cross(piece.mesh.positions[piece.mesh.indices[i + 1]] - a, piece.mesh.positions[piece.mesh.indices[i + 2]] - a));
                    (part.material == 1 ? inside : outside) += area;
                }
            }
        }
        for (const FractureBond& bond : broken.bonds) {
            bonded += bond.area;
            NT_EXPECT(bond.a < bond.b && bond.b < broken.pieces.size());
            NT_EXPECT(dot(bond.normal, broken.pieces[bond.b].center - broken.pieces[bond.a].center) > 0.0f);
        }
        NT_LOG_INFO("Geometry", "%s: %u pieces (%u closed), %u bonds, volume %.4f of %.4f, cracks %.3f, bonds %.3f", c.name, broken.pieces.size(), closed,
                    broken.bonds.size(), static_cast<f64>(volume), static_cast<f64>(c.mesh.volume()), static_cast<f64>(inside), static_cast<f64>(bonded));
        NT_EXPECT(broken.pieces.size() >= c.pieces);
        NT_EXPECT_NEAR(volume / c.mesh.volume(), 1.0f, 2e-3f);
        NT_EXPECT_NEAR(outside / c.mesh.surfaceArea(), 1.0f, 2e-3f);
        // Every crack has two sides, and holds a bond.
        NT_EXPECT_NEAR(bonded / (0.5f * inside), 1.0f, 0.01f);
        // (Slivers of a curved surface may vanish when it is welded again.)
        NT_EXPECT(closed >= broken.pieces.size() * 2 / 3);
    }
    // Splinters along y, the same every time.
    FractureSettings wood;
    wood.pieces = 12;
    wood.stretch = {1, 12, 1};
    Fracture first, second;
    const Mesh beam = makeCube({0.2f, 3, 0.2f}).toMesh();
    NT_REQUIRE(fractureMesh(beam, wood, first) && fractureMesh(beam, wood, second));
    f32 tall = 0.0f;
    for (const FracturePiece& piece : first.pieces) {
        const Vec3 size = piece.mesh.bounds().max - piece.mesh.bounds().min;
        tall += size.y / max(size.x, size.z) / static_cast<f32>(first.pieces.size());
    }
    NT_EXPECT(tall > 5.0f);
    NT_REQUIRE(first.pieces.size() == second.pieces.size());
    for (u32 i = 0; i < first.pieces.size(); ++i) NT_EXPECT(first.pieces[i].center == second.pieces[i].center);
    NT_EXPECT(!fractureMesh(makePlane({1, 1}).toMesh(), {}, first)); // not closed
}

NT_TEST(GeometryFracture, PartsAreBondedWhereTheyTouch) {
    const Mesh brick = makeCube({1, 0.5f, 0.5f}).toMesh(), post = makeCylinder(0.1f, 2.0f, 12).toMesh(), far = makeCube(Vec3{0.2f}).toMesh();
    // Two bricks side by side, one half over each, a post stuck through that one, and something that touches nothing.
    FracturePart parts[5];
    parts[0].mesh = parts[1].mesh = parts[2].mesh = &brick;
    parts[1].place = Mat4::translation({1.002f, 0, 0});
    parts[2].place = Mat4::translation({0.5f, 0.501f, 0});
    parts[2].strength = 0.5f;
    parts[3].mesh = &post;
    parts[3].place = Mat4::translation({0.5f, 1.4f, 0});
    parts[4].mesh = &far;
    parts[4].place = Mat4::translation({5, 0, 0});
    Fracture broken;
    Mesh whole;
    NT_REQUIRE(assembleFracture(parts, {}, 0.005f, broken, &whole));
    NT_EXPECT_EQ(broken.pieces.size(), 5u);
    NT_EXPECT_EQ(whole.triangleCount(), brick.triangleCount() * 3 + post.triangleCount() + far.triangleCount());
    NT_REQUIRE(broken.bonds.size() == 4u);
    const auto bond = [&](u32 a, u32 b) {
        for (const FractureBond& found : broken.bonds) {
            if (found.a == a && found.b == b) return found;
        }
        return FractureBond{};
    };
    NT_EXPECT_NEAR(bond(0, 1).area, 0.25f, 1e-3f);
    NT_EXPECT_NEAR(bond(0, 1).normal.x, 1.0f, 1e-3f);
    NT_EXPECT_NEAR(bond(0, 1).center.x, 0.5f, 0.01f);
    NT_EXPECT_EQ(bond(0, 1).strength, 1.0f);
    NT_EXPECT_NEAR(bond(0, 2).area, 0.25f, 3e-3f);
    NT_EXPECT_NEAR(bond(1, 2).area, 0.25f, 3e-3f);
    NT_EXPECT_NEAR(bond(0, 2).normal.y, 1.0f, 1e-3f);
    NT_EXPECT_EQ(bond(0, 2).strength, 0.5f);
    NT_EXPECT(bond(2, 3).area > 0.005f && bond(2, 3).area < 0.2f);
    // Parts that break further keep their number.
    parts[0].pieces = 6;
    NT_REQUIRE(assembleFracture(parts, {}, 0.005f, broken));
    u32 ofFirst = 0;
    f32 area = 0.0f;
    for (const FracturePiece& piece : broken.pieces) ofFirst += piece.part == 0 ? 1 : 0;
    for (const FractureBond& found : broken.bonds) {
        if (broken.pieces[found.a].part == 0 && broken.pieces[found.b].part == 1) area += found.area;
    }
    NT_EXPECT(ofFirst >= 6 && broken.pieces.size() == ofFirst + 4);
    NT_EXPECT_NEAR(area, 0.25f, 3e-3f);
    const Mesh sheet = makePlane({1, 1}).toMesh();
    parts[4].mesh = &sheet;
    NT_EXPECT(!assembleFracture(parts, {}, 0.005f, broken));
}

namespace {
// The areas of a closed surface cancel out.
bool watertight(const Mesh& mesh) {
    Vec3 sum{};
    f32 all = 0.0f;
    for (u32 i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3 a = mesh.positions[mesh.indices[i]], area = cross(mesh.positions[mesh.indices[i + 1]] - a, mesh.positions[mesh.indices[i + 2]] - a);
        sum += area, all += length(area);
    }
    return all > 0.0f && length(sum) < 1e-4f * all;
}
} // namespace

NT_TEST(Clay, ShapesMeltIntoEachOtherAndAreClosed) {
    Clay clay;
    clay.ball({0, 0, 0}, 0.5f);
    const Mesh ball = clay.toMesh(0.05f);
    NT_EXPECT(EditableMesh::fromMesh(ball).isClosed());
    NT_EXPECT_NEAR(ball.volume(), 4.0f / 3.0f * kPi * 0.125f, 0.01f);
    for (u32 i = 0; i < ball.positions.size(); ++i) NT_EXPECT(dot(normalize(ball.positions[i]), ball.normals[i]) > 0.99f);
    // Two that touch are one, softly; what is cut away makes it smaller
    clay.mirrored = true;
    clay.cone({0.3f, 0, 0}, 0.3f, {1.2f, 0, 0}, 0.1f, 0.2f);
    const Mesh arms = clay.toMesh(0.05f);
    NT_EXPECT(EditableMesh::fromMesh(arms).isClosed() && arms.volume() > ball.volume() + 0.1f);
    NT_EXPECT_NEAR(arms.bounds().min.x, -1.3f, 0.02f);
    NT_EXPECT_NEAR(arms.bounds().max.x, 1.3f, 0.02f);
    clay.egg({0, 0.5f, 0}, {0.2f, 0.3f, 0.2f}, -0.02f);
    const Mesh hollow = clay.toMesh(0.05f);
    NT_EXPECT(watertight(ball) && watertight(arms) && watertight(hollow));
    NT_EXPECT(hollow.volume() < arms.volume() - 0.01f);
    NT_EXPECT(Clay{}.toMesh(0.1f).positions.empty());
}

NT_TEST(GeometrySimplify, SmallThingsKeepTheirShape) {
    // The tolerance is a distance: a thin twig loses as little of its shape as a large trunk
    const f32 sizes[] = {1.0f, 0.001f};
    for (const f32 size : sizes) {
        Mesh twig = makeIcoSphere(1.0f, 5).toMesh();
        for (Vec3& p : twig.positions) p = p * Vec3{size, 12.0f * size, size};
        const f32 before = twig.volume();
        const u32 triangles = twig.triangleCount();
        const SimplifyResult result = simplify(twig, {.targetTriangles = 4, .maxError = 0.001f});
        NT_EXPECT(result.triangles < triangles * 3 / 4);
        NT_EXPECT_NEAR(twig.volume() / before, 1.0f, 0.06f);
    }
}

NT_TEST(Gltf, SharedVerticesAreReadOnce) {
    // Many materials on one mesh: each is a primitive, and all have the same vertices
    ModelData model;
    Mesh cube = makeCube({1, 1, 1}).toMesh();
    const u32 vertices = cube.vertexCount(), indices = cube.indices.size();
    cube.submeshes.clear();
    for (u32 i = 0; i < 6; ++i) {
        MaterialInfo material;
        material.name = String::format("side %u", i);
        model.materials.push(material);
        cube.submeshes.push(Submesh{i * 6, 6, i});
    }
    model.meshes.push(cube);
    NodeInfo node;
    node.mesh = 0;
    model.nodes.push(node);
    model.roots.push(0);
    Array<u8> bytes;
    NT_REQUIRE(exportGltf(model, GltfFormat::Binary, bytes));
    ModelData back;
    NT_REQUIRE(importGltf(bytes.span(), [](StringView, Array<u8>&) { return false; }, back, nullptr));
    NT_REQUIRE(back.meshes.size() == 1 && back.meshes[0].submeshes.size() == 6);
    NT_EXPECT_EQ(back.meshes[0].vertexCount(), vertices);
    NT_EXPECT_EQ(back.meshes[0].indices.size(), indices);
    NT_EXPECT_EQ(back.meshes[0].submeshes[5].material, 5u);
    NT_EXPECT_EQ(back.meshes[0].submeshes[5].firstIndex, 30u);
    NT_EXPECT_NEAR(back.meshes[0].volume(), 1.0f, 1e-4f);
}

NT_TEST(Primitives, TubesAreClosedAndLookOutward) {
    const Vec3 line[] = {{0, 0, 0}, {0, 1, 0}, {0.5f, 2, 0}, {1.5f, 2.5f, 0}};
    const Mesh tube = makeTube(line, [](f32) { return 0.1f; }, 32);
    f32 long_ = 0.0f;
    for (u32 i = 0; i < 3; ++i) long_ += length(line[i + 1] - line[i]);
    NT_EXPECT(tube.validate());
    NT_EXPECT_NEAR(tube.volume(), kPi * 0.01f * long_, 0.05f * kPi * 0.01f * long_);
    NT_EXPECT(makeTube(Span<const Vec3>(line, 1), [](f32) { return 0.1f; }).positions.empty());
}
