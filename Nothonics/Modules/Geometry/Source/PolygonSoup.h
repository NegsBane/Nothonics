#pragma once

// The polygons of an editable mesh as plain lists, for operations that rewrite topology: edit the
// lists, then write() rebuilds the mesh (and its connectivity) in one go.

#include <Nothonics/Geometry/EditableMesh.h>

namespace nt::geometry::detail {

struct Polygon {
    Array<u32> vertices;
    Array<Vec2> uvs; // one per vertex
    u32 material = 0;
    bool smooth = true;
};

struct PolygonSoup {
    Array<Vec3> positions;
    Array<Polygon> polygons;

    static PolygonSoup from(const EditableMesh& mesh) {
        PolygonSoup soup;
        soup.positions.reserve(mesh.vertexCount());
        for (u32 v = 0; v < mesh.vertexCount(); ++v) soup.positions.push(mesh.position(v));
        soup.polygons.resize(mesh.faceCount());
        for (u32 f = 0; f < mesh.faceCount(); ++f) {
            Polygon& p = soup.polygons[f];
            const u32 first = mesh.faceHalfEdge(f);
            for (u32 i = 0; i < mesh.faceSize(f); ++i) {
                p.vertices.push(mesh.origin(first + i));
                p.uvs.push(mesh.uv(first + i));
            }
            p.material = mesh.faceMaterial(f);
            p.smooth = mesh.faceSmooth(f);
        }
        return soup;
    }

    u32 addVertex(Vec3 p) {
        positions.push(p);
        return positions.size() - 1;
    }

    // Replaces the mesh's contents (faces keep the polygon order; degenerate polygons are dropped).
    void write(EditableMesh& mesh) const {
        EditableMesh out;
        for (const Vec3& p : positions) out.addVertex(p);
        for (const Polygon& p : polygons) {
            Array<Vec2> uvs = p.uvs;
            uvs.resize(p.vertices.size());
            out.addFace(p.vertices.span(), uvs.span(), p.material, p.smooth);
        }
        mesh = static_cast<EditableMesh&&>(out);
    }
};

} // namespace nt::geometry::detail
