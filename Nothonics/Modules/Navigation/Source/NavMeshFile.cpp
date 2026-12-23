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

bool fromText(Span<const u8> file, FileLoader load, NavMesh& out, String* error) {
    NavMeshSource source;
    return readNavMeshSource(file, source, error) && buildNavGround(source, load, out, error) && setNavLinks(source, out, error);
}

// Its number; the first one for an empty name; 0xFFFF: there is none
u16 areaIndex(const NavMeshSource& source, StringView name) {
    for (u32 a = 0; a < source.areas.size(); ++a) {
        if (source.areas[a].name == name) return static_cast<u16>(a);
    }
    return name.empty() ? static_cast<u16>(0) : static_cast<u16>(0xFFFF);
}

} // namespace

u8 NavMeshSource::areaNamed(StringView name) const {
    const u16 index = areaIndex(*this, name);
    if (index >= areas.size()) return 0;
    return areas[index].blocked ? NavGeometry::kBlocked : static_cast<u8>(index);
}

void NavMeshSource::addZones(NavGeometry& level) const {
    for (const Zone& zone : zones) level.zones.push({zone.center, zone.size, zone.turn * kDegreesToRadians, areaNamed(zone.area)});
}

bool readNavMeshSource(Span<const u8> file, NavMeshSource& source, String* error) {
    JsonDocument document;
    if (!parseAssetText(file, document, error)) return false;
    const JsonValue& text = document.root();
    source = NavMeshSource{};
    source.model = text["model"].asString();
    source.node = text["node"].asString();
    source.scene = text["scene"].asString();
    source.mesh = text["mesh"].asString();
    source.maxSlope = static_cast<f32>(text["maxSlope"].asNumber(45.0));
    for (const JsonValue& item : text["areas"].items()) {
        source.areas.push({String(item["name"].asString()), static_cast<f32>(item["cost"].asNumber(1.0)), item["blocked"].asBool(false)});
        if (source.areas.back().name.empty() || !(source.areas.back().cost >= 1.0f)) return fail(error, "an area needs a \"name\", and its \"cost\" must be 1 or more");
    }
    if (source.areas.size() > NavMesh::kMaxAreas) return fail(error, "too many areas");
    const JsonValue& generate = text["generate"];
    source.generate = generate.isObject();
    if (generate.isObject()) {
        NavMeshSettings& settings = source.settings;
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
    for (const JsonValue& item : text["zones"].items()) {
        NavMeshSource::Zone& zone = source.zones.emplace();
        if (!readJson(item["center"], zone.center) || !readJson(item["size"], zone.size)) return fail(error, "a zone needs \"center\" and \"size\", three numbers each");
        zone.turn = static_cast<f32>(item["turn"].asNumber(0.0));
        zone.area = item["area"].asString();
        if (areaIndex(source, zone.area) == 0xFFFF) return fail(error, String::format("a zone has the unknown area '%s'", zone.area.cStr()));
    }
    for (const JsonValue& item : text["links"].items()) {
        NavMeshSource::Link& link = source.links.emplace();
        if (!readJson(item["from"], link.from) || !readJson(item["to"], link.to)) return fail(error, "a link needs \"from\" and \"to\", three numbers each");
        link.radius = static_cast<f32>(item["radius"].asNumber(0.5));
        link.twoWay = item["twoWay"].asBool(true);
        link.area = item["area"].asString();
        if (areaIndex(source, link.area) == 0xFFFF) return fail(error, String::format("a link has the unknown area '%s'", link.area.cStr()));
    }
    return true;
}

void writeNavMeshSource(const NavMeshSource& source, String& text) {
    JsonWriter w(text, true);
    const auto string = [&](const char* name, const String& value) {
        if (!value.empty()) w.key(name).string(value);
    };
    const auto number = [&](const char* name, f32 value, f32 usual) {
        if (value != usual) w.key(name).number(value);
    };
    w.beginObject();
    string("model", source.model);
    string("node", source.node);
    string("scene", source.scene);
    string("mesh", source.mesh);
    number("maxSlope", source.maxSlope, 45.0f);
    if (!source.areas.empty()) {
        w.key("areas").beginArray();
        for (const NavMeshSource::Area& a : source.areas) {
            w.beginObject().key("name").string(a.name);
            number("cost", a.cost, 1.0f);
            if (a.blocked) w.key("blocked").boolean(true);
            w.endObject();
        }
        w.endArray();
    }
    if (source.generate) {
        const NavMeshSettings &s = source.settings, usual;
        w.key("generate").beginObject();
        number("cellSize", s.cellSize, usual.cellSize);
        number("agentRadius", s.agentRadius, usual.agentRadius);
        number("agentHeight", s.agentHeight, usual.agentHeight);
        number("climb", s.climb, usual.climb);
        number("maxSlope", s.maxSlope, usual.maxSlope);
        number("borderError", s.borderError, usual.borderError);
        number("heightError", s.heightError, usual.heightError);
        number("smallestArea", s.smallestArea, usual.smallestArea);
        if (s.solid != usual.solid) w.key("solid").boolean(s.solid);
        w.endObject();
    }
    const auto point = [&](const char* name, Vec3 p) { w.key(name).beginArray(true).number(p.x).number(p.y).number(p.z).endArray(); };
    if (!source.zones.empty()) {
        w.key("zones").beginArray();
        for (const NavMeshSource::Zone& z : source.zones) {
            w.beginObject();
            point("center", z.center);
            point("size", z.size);
            number("turn", z.turn, 0.0f);
            string("area", z.area);
            w.endObject();
        }
        w.endArray();
    }
    if (!source.links.empty()) {
        w.key("links").beginArray();
        for (const NavMeshSource::Link& l : source.links) {
            w.beginObject();
            point("from", l.from);
            point("to", l.to);
            number("radius", l.radius, 0.5f);
            string("area", l.area);
            if (!l.twoWay) w.key("twoWay").boolean(false);
            w.endObject();
        }
        w.endArray();
    }
    w.endObject();
    text += "\n";
}

void NavMeshSource::nameAreas(NavMesh& out) const {
    Array<NavArea> named;
    for (const Area& a : areas) named.push({a.name, a.cost});
    out.setAreas(move(named));
}

bool buildNavGround(const NavMeshSource& source, FileLoader load, NavMesh& out, String* error) {
    out.clear();
    if (!source.mesh.empty()) {
        Array<u8> file;
        if (!load(source.mesh, file)) return fail(error, String::format("'%s' cannot be read", source.mesh.cStr()));
        if (isAssetText(file.span())) return fail(error, "\"mesh\" is the ground that the editor has found, not another text");
        if (!loadNavMesh(file.span(), load, out, error)) return false;
        source.nameAreas(out);
        return true;
    }
    geometry::ModelData model;
    if (!source.model.view().startsWith("@")) return fail(error, source.scene.empty() ? "\"model\" must be the path of a model: \"@Levels/Harbor.glb\"" : "the ground of this scene has not been found yet: save it in the editor");
    if (!geometry::loadModel(source.model, load, model, error)) return false;
    i32 root = -1;
    for (u32 n = 0; n < model.nodes.size() && !source.node.empty(); ++n) {
        if (model.nodes[n].name == source.node) root = static_cast<i32>(n);
    }
    if (!source.node.empty() && root < 0) return fail(error, String::format("the model has no part '%s'", source.node.cStr()));
    const f32 flattest = cos(clamp(source.maxSlope, 0.0f, 89.0f) * kDegreesToRadians);

    NavGeometry level;
    Welder welder;
    Array<u32> corners;
    Array<u16> counts, polygonAreas;
    const auto add = [&](const geometry::Mesh& mesh, const Mat4& place) {
        const auto addRange = [&](u32 first, u32 count, u8 area) {
            if (source.generate) {
                const u32 last = min(first + count, mesh.indices.size());
                if (first < last) level.add(mesh.positions.span(), mesh.indices.span().subspan(first, last - first), place, area);
                return;
            }
            if (area == NavGeometry::kBlocked) return;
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
        const u8 usual = source.areas.empty() ? static_cast<u8>(0) : source.areaNamed(source.areas[0].name);
        if (mesh.submeshes.empty()) addRange(0, mesh.indices.size(), usual);
        for (const geometry::Submesh& part : mesh.submeshes) {
            const bool known = static_cast<u32>(part.material) < model.materials.size() && areaIndex(source, model.materials[static_cast<u32>(part.material)].name) != 0xFFFF;
            addRange(part.firstIndex, part.indexCount, known ? source.areaNamed(model.materials[static_cast<u32>(part.material)].name) : usual);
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
    if (source.generate) {
        source.addZones(level);
        if (!NavMeshBuilder(source.settings, level).build(out)) return fail(error, "there is no ground in the model with enough room to walk on");
    } else if (counts.empty()) {
        return fail(error, "nothing in the model is flat enough to walk on");
    } else if (!out.build(move(welder.positions), move(corners), counts.span(), polygonAreas.span())) {
        return fail(error, "the model is too large");
    }
    source.nameAreas(out);
    return true;
}

bool setNavLinks(const NavMeshSource& source, NavMesh& out, String* error) {
    Array<NavLink> links;
    for (const NavMeshSource::Link& l : source.links) {
        NavLink& link = links.emplace();
        link.from = l.from;
        link.to = l.to;
        link.radius = l.radius;
        link.twoWay = l.twoWay;
        link.area = areaIndex(source, l.area);
        if (link.area == 0xFFFF) link.area = 0;
    }
    out.setLinks(move(links));
    for (u32 i = 0; i < out.links().size(); ++i) {
        const NavLink& link = out.links()[i];
        if (link.fromPolygon == NavMesh::kNone || link.toPolygon == NavMesh::kNone) return fail(error, String::format("link %u does not begin and end on walkable ground", i + 1));
    }
    return true;
}

bool loadNavMesh(Span<const u8> file, FileLoader load, NavMesh& out, String* error) {
    out.clear();
    if (isAssetText(file)) return fromText(file, load, out, error);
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
