#include <Nothonics/Core/NumberStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>
#include <Nothonics/Navigation/NavMeshFile.h>

#include "Weld.h"

namespace nt::navigation {
namespace {

constexpr FileFormat kNavMeshFile{fileType("NAVM"), 1, 1, {}};

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

bool fromText(const JsonValue& text, FileLoader load, NavMesh& out, String* error) {
    geometry::ModelData model;
    if (assetReference(text["model"]).empty()) return fail(error, "\"model\" must be the path of a model: \"@Levels/Harbor.glb\"");
    if (!geometry::loadModel(text["model"].asString(), load, model, error)) return false;
    Array<NavArea> areas;
    u64 blocked = 0; // one bit for each area
    for (const JsonValue& item : text["areas"].items()) {
        areas.push({String(item["name"].asString()), static_cast<f32>(item["cost"].asNumber(1.0))});
        if (areas.back().name.empty() || !(areas.back().cost >= 1.0f)) return fail(error, "an area needs a \"name\", and its \"cost\" must be 1 or more");
        if (item["blocked"].asBool(false) && areas.size() <= NavMesh::kMaxAreas) blocked |= 1ull << (areas.size() - 1);
    }
    if (areas.size() > NavMesh::kMaxAreas) return fail(error, "too many areas");
    const auto areaNamed = [&](StringView name) {
        for (u32 a = 0; a < areas.size(); ++a) {
            if (areas[a].name == name) return static_cast<u16>(a);
        }
        return static_cast<u16>(0xFFFF);
    };
    const StringView node = text["node"].asString();
    i32 root = -1;
    for (u32 n = 0; n < model.nodes.size() && !node.empty(); ++n) {
        if (model.nodes[n].name == node) root = static_cast<i32>(n);
    }
    if (!node.empty() && root < 0) return fail(error, String::format("the model has no part '%.*s'", static_cast<int>(node.size()), node.data()));
    const f32 flattest = cos(clamp(static_cast<f32>(text["maxSlope"].asNumber(45.0)), 0.0f, 89.0f) * kDegreesToRadians);

    const JsonValue& generate = text["generate"];
    NavMeshSettings settings;
    NavGeometry level;
    if (generate.isObject()) {
        const auto number = [&](const char* name, f32& value) { value = static_cast<f32>(generate[name].asNumber(static_cast<f64>(value))); };
        number("cellSize", settings.cellSize);
        number("agentRadius", settings.agentRadius);
        number("agentHeight", settings.agentHeight);
        number("climb", settings.climb);
        number("maxSlope", settings.maxSlope);
        number("borderError", settings.borderError);
        number("heightError", settings.heightError);
        number("smallestArea", settings.smallestArea);
        settings.solid = generate["solid"].asBool(settings.solid);
        if (!(settings.cellSize >= 0.01f)) return fail(error, "\"cellSize\" must be 0.01 or more");
    } else if (!generate.isNull()) {
        return fail(error, "\"generate\" must be an object: {} for the usual values");
    }

    Welder welder;
    Array<u32> corners;
    Array<u16> counts, polygonAreas;
    const auto add = [&](const geometry::Mesh& mesh, const Mat4& place) {
        const auto addRange = [&](u32 first, u32 count, u16 area) {
            const bool isBlocked = (blocked >> area & 1) != 0;
            if (generate.isObject()) {
                const u32 last = min(first + count, mesh.indices.size());
                if (first < last) level.add(mesh.positions.span(), mesh.indices.span().subspan(first, last - first), place, isBlocked ? NavGeometry::kBlocked : static_cast<u8>(area));
                return;
            }
            if (isBlocked) return;
            for (u32 i = first; i + 2 < first + count && i + 2 < mesh.indices.size(); i += 3) {
                u32 t[3];
                for (u32 k = 0; k < 3; ++k) t[k] = welder.add(place.transformPoint(mesh.positions[mesh.indices[i + k]]));
                const Vec3 normal = cross(welder.positions[t[1]] - welder.positions[t[0]], welder.positions[t[2]] - welder.positions[t[0]]);
                if (t[0] == t[1] || t[1] == t[2] || t[2] == t[0] || !(normal.y > 0.0f) || normal.y < flattest * length(normal)) continue;
                for (const u32 corner : t) corners.push(corner);
                counts.push(3);
                polygonAreas.push(area);
            }
        };
        if (mesh.submeshes.empty()) addRange(0, mesh.indices.size(), 0);
        for (const geometry::Submesh& part : mesh.submeshes) {
            const u16 area = static_cast<u32>(part.material) < model.materials.size() ? areaNamed(model.materials[static_cast<u32>(part.material)].name) : static_cast<u16>(0);
            addRange(part.firstIndex, part.indexCount, area == 0xFFFF ? static_cast<u16>(0) : area);
        }
    };
    for (u32 n = 0; n < model.nodes.size(); ++n) {
        if (model.nodes[n].mesh < 0) continue;
        i32 up = static_cast<i32>(n);
        for (u32 steps = 0; root >= 0 && up >= 0 && up != root && steps < model.nodes.size(); ++steps) up = model.nodes[static_cast<u32>(up)].parent;
        if (root < 0 || up == root) add(model.meshes[static_cast<u32>(model.nodes[n].mesh)], model.worldMatrix(static_cast<i32>(n)));
    }
    if (model.nodes.empty()) {
        for (const geometry::Mesh& mesh : model.meshes) add(mesh, Mat4::identity());
    }
    if (generate.isObject()) {
        if (!NavMeshBuilder(settings, level).build(out)) return fail(error, "there is no ground in the model with enough room to walk on");
    } else if (counts.empty()) {
        return fail(error, "nothing in the model is flat enough to walk on");
    } else if (!out.build(move(welder.positions), move(corners), counts.span(), polygonAreas.span())) {
        return fail(error, "the model is too large");
    }

    Array<NavLink> links;
    for (const JsonValue& item : text["links"].items()) {
        NavLink& link = links.emplace();
        if (!readJson(item["from"], link.from) || !readJson(item["to"], link.to)) return fail(error, "a link needs \"from\" and \"to\", three numbers each");
        link.radius = static_cast<f32>(item["radius"].asNumber(0.5));
        link.twoWay = item["twoWay"].asBool(true);
        const StringView area = item["area"].asString();
        if (!area.empty() && (link.area = areaNamed(area)) == 0xFFFF) return fail(error, String::format("a link has the unknown area '%.*s'", static_cast<int>(area.size()), area.data()));
    }
    out.setAreas(move(areas));
    out.setLinks(move(links));
    for (u32 i = 0; i < out.links().size(); ++i) {
        const NavLink& link = out.links()[i];
        if (link.fromPolygon == NavMesh::kNone || link.toPolygon == NavMesh::kNone) return fail(error, String::format("link %u does not begin and end on walkable ground", i + 1));
    }
    return true;
}

} // namespace

bool loadNavMesh(Span<const u8> file, FileLoader load, NavMesh& out, String* error) {
    out.clear();
    if (isAssetText(file)) {
        JsonDocument text;
        return parseAssetText(file, text, error) && fromText(text.root(), load, out, error);
    }
    VersionedFile opened;
    if (!opened.open(kNavMeshFile, file, error)) return false;
    BinaryReader in(opened.content());
    const u32 positionCount = in.read<u32>(), polygonCount = in.read<u32>(), cornerCount = in.read<u32>();
    if (in.failed() || positionCount > in.remaining() / sizeof(Vec3) || polygonCount > cornerCount / 3 || cornerCount / 1024 > in.remaining()) return fail(error, "damaged");
    Array<Vec3> positions;
    positions.resize(positionCount);
    in.readBytes(positions.data(), positionCount * sizeof(Vec3));
    Array<u16> counts, polygonAreas;
    Array<u32> corners;
    counts.resize(polygonCount);
    polygonAreas.resize(polygonCount);
    corners.resize(cornerCount);
    if (!readNumbers(in, polygonCount, [&](u32 i, u32 v) { counts[i] = static_cast<u16>(min(v, 65535u)); }) ||
        !readNumbers(in, polygonCount, [&](u32 i, u32 v) { polygonAreas[i] = static_cast<u16>(min(v, 65535u)); }) ||
        !readNumbers(in, cornerCount, [&](u32 i, u32 v) { corners[i] = v; }) || !out.build(move(positions), move(corners), counts.span(), polygonAreas.span())) {
        return fail(error, "damaged");
    }
    Array<NavArea> areas;
    const u64 areaCount = in.readVarU64();
    for (u64 i = 0; i < areaCount && !in.failed() && i <= NavMesh::kMaxAreas; ++i) {
        NavArea& area = areas.emplace();
        area.name = String(in.readString());
        area.cost = in.read<f32>();
    }
    Array<NavLink> links;
    const u64 linkCount = in.readVarU64();
    for (u64 i = 0; i < linkCount && !in.failed(); ++i) {
        NavLink& link = links.emplace();
        link.from = in.read<Vec3>();
        link.to = in.read<Vec3>();
        link.radius = in.read<f32>();
        link.area = in.read<u16>();
        link.twoWay = in.read<u8>() != 0;
        if (!(link.radius >= 0.0f && link.radius < 1e6f)) return fail(error, "damaged");
    }
    if (in.failed() || !in.atEnd() || areas.size() > NavMesh::kMaxAreas) return fail(error, "damaged");
    out.setAreas(move(areas));
    out.setLinks(move(links));
    return true;
}

void encodeNavMesh(const NavMesh& mesh, Array<u8>& file) {
    BinaryWriter out;
    out.write(static_cast<u32>(mesh.positions().size()));
    out.write(static_cast<u32>(mesh.polygons().size()));
    out.write(static_cast<u32>(mesh.corners().size()));
    out.writeBytes(mesh.positions().data(), mesh.positions().size() * sizeof(Vec3));
    const Span<const NavPolygon> polygons = mesh.polygons();
    writeNumbers(out, static_cast<u32>(polygons.size()), [&](u32 i) { return static_cast<u32>(polygons[i].count); });
    writeNumbers(out, static_cast<u32>(polygons.size()), [&](u32 i) { return static_cast<u32>(polygons[i].area); });
    writeNumbers(out, static_cast<u32>(mesh.corners().size()), [&](u32 i) { return mesh.corners()[i]; });
    out.writeVarU64(mesh.areas().size());
    for (const NavArea& area : mesh.areas()) {
        out.writeString(area.name.view());
        out.write(area.cost);
    }
    out.writeVarU64(mesh.links().size());
    for (const NavLink& link : mesh.links()) {
        out.write(link.from);
        out.write(link.to);
        out.write(link.radius);
        out.write(link.area);
        out.write(static_cast<u8>(link.twoWay));
    }
    writeVersionedFile(kNavMeshFile, out.bytes(), file);
}

} // namespace nt::navigation
