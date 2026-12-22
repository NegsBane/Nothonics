#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/ShapeFile.h>

namespace nt::physics {

u64 ShapeData::sizeInBytes() const {
    u64 size = sizeof(ShapeData);
    if (m_hull) size += sizeof(ConvexHullData) + m_hull->vertices().size() * 12 + m_hull->faces().size() * sizeof(HullFace) + m_hull->indices().size() + m_hull->edges().size() * 4;
    if (m_mesh) size += sizeof(TriangleMeshData) + m_mesh->triangleCount() * 60ull;
    for (const UniquePtr<ShapeData>& part : m_parts) size += part->sizeInBytes() + sizeof(CompoundData::Child) * 2;
    return size;
}

void ShapeData::set(const Shape& simple) {
    NT_ASSERT(simple.type <= Shape::Type::Capsule, "ShapeData::set: this kind needs data");
    *this = ShapeData();
    m_shape = simple;
}

bool ShapeData::setHull(Span<const Vec3> points, u32 maxVertices) {
    *this = ShapeData();
    m_hull = makeUnique<ConvexHullData>();
    if (!m_hull->build(points, maxVertices)) return false;
    m_shape = Shape::makeConvexHull(*m_hull);
    return true;
}

bool ShapeData::setMesh(Span<const Vec3> positions, Span<const u32> indices) {
    *this = ShapeData();
    m_mesh = makeUnique<TriangleMeshData>();
    if (!m_mesh->build(positions, indices)) return false;
    m_shape = Shape::makeTriangleMesh(*m_mesh);
    return true;
}

void ShapeData::setParts(Array<UniquePtr<ShapeData>>&& parts, Span<const Pose> poses) {
    NT_ASSERT(parts.size() == poses.size(), "ShapeData::setParts: a pose for each part");
    Array<UniquePtr<ShapeData>> taken = move(parts);
    *this = ShapeData();
    m_parts = move(taken);
    m_compound = makeUnique<CompoundData>();
    for (u32 i = 0; i < m_parts.size(); ++i) {
        m_compound->add(m_parts[i]->shape(), poses[i]);
        m_poses.push(poses[i]);
    }
    m_compound->finish();
    m_shape = Shape::makeCompound(*m_compound);
}

// Reads and writes what build() computes.
struct ShapeFile {
    static constexpr u32 kMaxParts = 4096;

    template <typename T>
    static void writeAll(BinaryWriter& out, Span<const T> values) {
        out.writeVarU64(values.size());
        out.writeBytes(values.data(), values.size() * sizeof(T));
    }
    template <typename T>
    static bool readAll(BinaryReader& in, Array<T>& values) {
        const u64 count = in.readVarU64();
        if (in.failed() || count > in.remaining() / sizeof(T)) return false;
        values.resize(static_cast<u32>(count));
        return in.readBytes(values.data(), values.size() * sizeof(T));
    }

    static void write(BinaryWriter& out, const ShapeData& data) {
        const Shape& shape = data.m_shape;
        out.write(static_cast<u8>(shape.type));
        switch (shape.type) {
        case Shape::Type::Sphere: out.write(shape.sphere.radius); break;
        case Shape::Type::Box: out.write(shape.box.halfExtents); break;
        case Shape::Type::Capsule: out.write(shape.capsule.halfHeight), out.write(shape.capsule.radius); break;
        case Shape::Type::ConvexHull: {
            const ConvexHullData& hull = *data.m_hull;
            writeAll(out, hull.vertices());
            writeAll(out, hull.faces());
            writeAll(out, hull.indices());
            writeAll(out, hull.edges());
            out.write(hull.m_bounds);
            out.write(hull.m_unitMass);
            break;
        }
        case Shape::Type::TriangleMesh: {
            const TriangleMeshData& mesh = *data.m_mesh;
            writeAll<Vec3>(out, mesh.m_positions.span());
            writeAll<u32>(out, mesh.m_indices.span());
            writeAll<u8>(out, mesh.m_activeEdges.span());
            writeAll(out, mesh.m_bvh.nodes());
            writeAll(out, mesh.m_bvh.primitives());
            out.write(mesh.m_bounds);
            break;
        }
        case Shape::Type::Compound:
            out.writeVarU64(data.m_parts.size());
            for (u32 i = 0; i < data.m_parts.size(); ++i) {
                out.write(data.m_poses[i]);
                write(out, *data.m_parts[i]);
            }
            break;
        case Shape::Type::Heightfield: break; // ShapeData has none
        }
    }

    static bool read(BinaryReader& in, ShapeData& out, bool part) {
        out = ShapeData();
        switch (static_cast<Shape::Type>(in.read<u8>())) {
        case Shape::Type::Sphere: out.m_shape = Shape::makeSphere(in.read<f32>()); return !in.failed();
        case Shape::Type::Box: out.m_shape = Shape::makeBox(in.read<Vec3>()); return !in.failed();
        case Shape::Type::Capsule: {
            const f32 halfHeight = in.read<f32>(), radius = in.read<f32>();
            out.m_shape = Shape::makeCapsule(halfHeight, radius);
            return !in.failed();
        }
        case Shape::Type::ConvexHull: {
            out.m_hull = makeUnique<ConvexHullData>();
            ConvexHullData& hull = *out.m_hull;
            if (!readAll(in, hull.m_vertices) || !readAll(in, hull.m_faces) || !readAll(in, hull.m_indices) || !readAll(in, hull.m_edges)) return false;
            hull.m_bounds = in.read<Aabb>();
            hull.m_unitMass = in.read<MassProperties>();
            const u32 vertices = hull.m_vertices.size(), faces = hull.m_faces.size();
            if (in.failed() || vertices < 4 || vertices > ConvexHullData::kMaxVertices || faces < 4 || faces > 255) return false;
            for (const HullFace& f : hull.m_faces) {
                if (f.count < 3 || static_cast<u64>(f.firstIndex) + f.count > hull.m_indices.size()) return false;
            }
            for (const u8 index : hull.m_indices) {
                if (index >= vertices) return false;
            }
            for (const HullEdge& e : hull.m_edges) {
                if (e.v0 >= vertices || e.v1 >= vertices || e.face0 >= faces || e.face1 >= faces) return false;
            }
            out.m_shape = Shape::makeConvexHull(hull);
            return true;
        }
        case Shape::Type::TriangleMesh: {
            out.m_mesh = makeUnique<TriangleMeshData>();
            TriangleMeshData& mesh = *out.m_mesh;
            Array<geometry::BvhNode> nodes;
            Array<u32> primitives;
            if (!readAll(in, mesh.m_positions) || !readAll(in, mesh.m_indices) || !readAll(in, mesh.m_activeEdges) || !readAll(in, nodes) || !readAll(in, primitives)) return false;
            mesh.m_bounds = in.read<Aabb>();
            const u32 triangles = mesh.m_indices.size() / 3;
            if (in.failed() || triangles == 0 || mesh.m_indices.size() % 3 != 0 || mesh.m_activeEdges.size() != triangles || primitives.size() != triangles) return false;
            for (const u32 index : mesh.m_indices) {
                if (index >= mesh.m_positions.size()) return false;
            }
            if (!mesh.m_bvh.restore(move(nodes), move(primitives))) return false;
            out.m_shape = Shape::makeTriangleMesh(mesh);
            return true;
        }
        case Shape::Type::Compound: {
            const u64 count = in.readVarU64();
            if (part || in.failed() || count == 0 || count > kMaxParts) return false;
            Array<UniquePtr<ShapeData>> parts;
            Array<Pose> poses;
            for (u32 i = 0; i < count; ++i) {
                poses.push(in.read<Pose>());
                parts.push(makeUnique<ShapeData>());
                if (!read(in, *parts.back(), true)) return false;
            }
            out.setParts(move(parts), poses.span());
            return true;
        }
        default: return false;
        }
    }
};

namespace {

constexpr FileFormat kShapeFile{fileType("SHPE"), 1, 1, {}};

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

// Hulls and meshes of a model
bool fromModel(const JsonValue& text, StringView kind, FileLoader load, ShapeData& out, String* error) {
    geometry::ModelData model;
    if (assetReference(text["model"]).empty()) return fail(error, "\"model\" must be the path of a model: \"@Models/Rock.glb\"");
    if (!geometry::loadModel(text["model"].asString(), load, model, error)) return false;
    const StringView node = text["node"].asString();
    const Mat4 scale = Mat4::scale(Vec3{static_cast<f32>(text["scale"].asNumber(1.0))});
    const u32 vertices = static_cast<u32>(clamp<i64>(text["vertices"].asInt(32), 8, ConvexHullData::kMaxVertices));
    i32 root = -1;
    for (u32 n = 0; n < model.nodes.size() && !node.empty(); ++n) {
        if (model.nodes[n].name == node) root = static_cast<i32>(n);
    }
    if (!node.empty() && root < 0) return fail(error, String::format("the model has no part '%.*s'", static_cast<int>(node.size()), node.data()));
    const Mat4 toRoot = root < 0 ? Mat4::identity() : inverse(model.worldMatrix(root)); // a part is relative to itself
    Array<UniquePtr<ShapeData>> hulls;
    Array<Vec3> positions;
    Array<u32> indices;
    const auto add = [&](const geometry::Mesh& mesh, const Mat4& place) {
        if (kind == "hulls") positions.clear();
        const u32 first = positions.size();
        for (const Vec3& p : mesh.positions) positions.push(place.transformPoint(p));
        for (const u32 i : mesh.indices) indices.push(first + i);
        if (kind != "hulls") return;
        hulls.push(makeUnique<ShapeData>());
        if (!hulls.back()->setHull(positions.span(), vertices)) hulls.pop(); // flat: nothing to collide with
    };
    for (u32 n = 0; n < model.nodes.size(); ++n) {
        if (model.nodes[n].mesh < 0) continue;
        i32 up = static_cast<i32>(n);
        for (u32 steps = 0; root >= 0 && up >= 0 && up != root && steps < model.nodes.size(); ++steps) up = model.nodes[static_cast<u32>(up)].parent;
        if (root >= 0 && up != root) continue;
        add(model.meshes[static_cast<u32>(model.nodes[n].mesh)], scale * toRoot * model.worldMatrix(static_cast<i32>(n)));
    }
    if (model.nodes.empty()) { // .obj files have none
        for (const geometry::Mesh& mesh : model.meshes) add(mesh, scale);
    }
    if (kind == "hull") return out.setHull(positions.span(), vertices) || fail(error, "the model is flat: it has no hull");
    if (kind == "mesh") return out.setMesh(positions.span(), indices.span()) || fail(error, "the model has no triangles");
    if (hulls.empty()) return fail(error, "the model is flat: it has no hulls");
    if (hulls.size() > ShapeFile::kMaxParts) return fail(error, "too many parts");
    Array<Pose> poses;
    poses.resize(hulls.size());
    out.setParts(move(hulls), poses.span());
    return true;
}

bool fromText(const JsonValue& text, FileLoader load, ShapeData& out, bool part, String* error) {
    const StringView kind = text["shape"].asString();
    const auto positive = [&](const char* name, f32& value) {
        value = static_cast<f32>(text[name].asNumber());
        return (value > 0.0f && value < 1e6f) || fail(error, String::format("\"%s\" must be more than 0", name));
    };
    f32 radius = 0.0f, halfHeight = 0.0f;
    if (kind == "sphere") {
        if (!positive("radius", radius)) return false;
        out.set(Shape::makeSphere(radius));
        return true;
    }
    if (kind == "capsule") {
        if (!positive("radius", radius) || !positive("halfHeight", halfHeight)) return false;
        out.set(Shape::makeCapsule(halfHeight, radius));
        return true;
    }
    if (kind == "box") {
        Vec3 halfExtents{};
        if (!readJson(text["halfExtents"], halfExtents) || !(minComponent(halfExtents) > 0.0f)) return fail(error, "\"halfExtents\" must be three numbers above 0");
        out.set(Shape::makeBox(halfExtents));
        return true;
    }
    if (kind == "hull" || kind == "mesh" || (kind == "hulls" && !part)) return fromModel(text, kind, load, out, error);
    if (part || !text["parts"].isArray()) return fail(error, String::format("'%.*s' is no shape%s", static_cast<int>(kind.size()), kind.data(), part ? " for a part" : ""));
    Array<UniquePtr<ShapeData>> parts;
    Array<Pose> poses;
    for (const JsonValue& item : text["parts"].items()) {
        Pose& pose = poses.emplace();
        parts.push(makeUnique<ShapeData>());
        if (const JsonValue* position = item.find("position"); position && !readJson(*position, pose.position)) return fail(error, "\"position\" must be three numbers");
        if (const JsonValue* rotation = item.find("rotation"); rotation && !readJson(*rotation, pose.rotation)) return fail(error, "\"rotation\" must be four numbers");
        pose.rotation = normalize(pose.rotation);
        if (!fromText(item, load, *parts.back(), true, error)) return false;
    }
    if (parts.empty() || parts.size() > ShapeFile::kMaxParts) return fail(error, "\"parts\" must have at least one part");
    out.setParts(move(parts), poses.span());
    return true;
}

} // namespace

bool loadShape(Span<const u8> file, FileLoader load, ShapeData& out, String* error) {
    if (isAssetText(file)) {
        JsonDocument text;
        return parseAssetText(file, text, error) && fromText(text.root(), load, out, false, error);
    }
    VersionedFile opened;
    if (!opened.open(kShapeFile, file, error)) return false;
    BinaryReader in(opened.content());
    if (ShapeFile::read(in, out, false) && in.atEnd()) return true;
    out = ShapeData();
    return fail(error, "damaged");
}

void encodeShape(const ShapeData& shape, Array<u8>& file) {
    BinaryWriter out;
    ShapeFile::write(out, shape);
    writeVersionedFile(kShapeFile, out.bytes(), file);
}

} // namespace nt::physics
