#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Geometry/EditableModel.h>
#include <Nothonics/Geometry/Subdivision.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::geometry {

bool isEditableModel(Span<const u8> file) {
    if (!isAssetText(file)) return false;
    // glTF files are texts as well, but always say so
    return StringView(reinterpret_cast<const char*>(file.data()), file.size()).contains("\"corners\"");
}

String writeEditableModel(const EditableModel& model) {
    const EditableMesh& mesh = model.mesh;
    String text;
    JsonWriter json(text, true);
    json.beginObject();
    json.key("smoothing").number(model.smoothing);
    if (model.subdivisions > 0) json.key("subdivisions").integer(model.subdivisions);
    if (!model.materials.empty()) {
        json.key("materials").beginArray();
        for (const EditableModel::Material& m : model.materials) {
            json.beginObject().key("name").string(m.name);
            if (!m.file.empty()) json.key("file").string(String("@") + m.file.view());
            json.key("color").beginArray(true).number(m.color.r).number(m.color.g).number(m.color.b).number(m.color.a).endArray();
            json.key("metallic").number(m.metallic).key("roughness").number(m.roughness).endObject();
        }
        json.endArray();
    }
    json.key("points").beginArray(true);
    for (const Vec3& p : mesh.positions()) json.number(p.x).number(p.y).number(p.z);
    json.endArray().key("faces").beginArray(true);
    const u32 faces = mesh.faceCount();
    bool oneMaterial = true, oneSmooth = true, uvs = false;
    for (u32 f = 0; f < faces; ++f) {
        json.integer(mesh.faceSize(f));
        oneMaterial = oneMaterial && mesh.faceMaterial(f) == mesh.faceMaterial(0);
        oneSmooth = oneSmooth && mesh.faceSmooth(f) == mesh.faceSmooth(0);
    }
    json.endArray().key("corners").beginArray(true);
    for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) {
        json.integer(mesh.origin(h));
        uvs = uvs || !(mesh.uv(h) == Vec2{});
    }
    json.endArray();
    if (uvs) {
        json.key("uvs").beginArray(true);
        for (u32 h = 0; h < mesh.halfEdgeCount(); ++h) json.number(mesh.uv(h).x).number(mesh.uv(h).y);
        json.endArray();
    }
    if (faces > 0) {
        json.key("faceMaterials").beginArray(true);
        for (u32 f = 0; f < (oneMaterial ? 1 : faces); ++f) json.integer(mesh.faceMaterial(f));
        json.endArray().key("smooth").beginArray(true);
        for (u32 f = 0; f < (oneSmooth ? 1 : faces); ++f) json.boolean(mesh.faceSmooth(f));
        json.endArray();
    }
    json.endObject();
    text.append('\n');
    return text;
}

bool readEditableModel(Span<const u8> file, EditableModel& out, String* error) {
    out = EditableModel();
    const auto fail = [&](const char* message) {
        if (error) *error = message;
        return false;
    };
    JsonDocument json;
    if (!parseAssetText(file, json, error)) return false;
    const JsonValue& root = json.root();
    out.smoothing = clamp(static_cast<f32>(root["smoothing"].asNumber(40.0)), 0.0f, 180.0f);
    const i64 subdivisions = root["subdivisions"].asInt();
    if (subdivisions < 0 || subdivisions > EditableModel::kMaxSubdivisions) return fail("\"subdivisions\" goes from 0 to 5");
    out.subdivisions = static_cast<u32>(subdivisions);
    for (const JsonValue& item : root["materials"].items()) {
        EditableModel::Material& m = out.materials.emplace();
        m.name = item["name"].asString();
        m.file = assetReference(item["file"]);
        const JsonValue& color = item["color"];
        if (color.size() >= 3) m.color = {static_cast<f32>(color[0u].asNumber()), static_cast<f32>(color[1u].asNumber()), static_cast<f32>(color[2u].asNumber()), static_cast<f32>(color[3u].asNumber(1.0))};
        m.metallic = saturate(static_cast<f32>(item["metallic"].asNumber(0.0)));
        m.roughness = saturate(static_cast<f32>(item["roughness"].asNumber(0.6)));
    }
    const JsonValue &points = root["points"], &faces = root["faces"], &corners = root["corners"], &uvs = root["uvs"], &materials = root["faceMaterials"], &smooth = root["smooth"];
    if (!points.isArray() || !faces.isArray() || !corners.isArray()) return fail("\"points\", \"faces\" and \"corners\" must be lists of numbers");
    if (points.size() % 3 != 0) return fail("\"points\" needs three numbers for each point");
    if (faces.size() > EditableModel::kMaxFaces) return fail("there are too many faces");
    if (uvs.size() != 0 && uvs.size() != corners.size() * 2) return fail("\"uvs\" needs two numbers for each corner");
    if (materials.size() > 1 && materials.size() != faces.size()) return fail("\"faceMaterials\" needs one number, or one for each face");
    if (smooth.size() > 1 && smooth.size() != faces.size()) return fail("\"smooth\" needs one value, or one for each face");
    const u32 vertices = points.size() / 3;
    const Span<const JsonValue> p = points.items(), c = corners.items(), t = uvs.items();
    for (u32 i = 0; i < vertices; ++i) {
        const Vec3 position{static_cast<f32>(p[i * 3].asNumber()), static_cast<f32>(p[i * 3 + 1].asNumber()), static_cast<f32>(p[i * 3 + 2].asNumber())};
        if (!(abs(position.x) < 1e7f && abs(position.y) < 1e7f && abs(position.z) < 1e7f)) return fail("a point is too far away");
        out.mesh.addVertex(position);
    }
    Array<u32> face;
    Array<Vec2> faceUvs;
    u32 at = 0;
    for (u32 f = 0; f < faces.size(); ++f) {
        const i64 size = faces[f].asInt();
        if (size < 3 || size > static_cast<i64>(corners.size() - at)) return fail("a face has a wrong number of corners");
        face.clear();
        faceUvs.clear();
        for (u32 k = 0; k < static_cast<u32>(size); ++k, ++at) {
            const i64 vertex = c[at].asInt(-1);
            if (vertex < 0 || vertex >= static_cast<i64>(vertices)) return fail("a corner names a point that is not there");
            face.push(static_cast<u32>(vertex));
            if (!t.empty()) faceUvs.push({static_cast<f32>(t[at * 2].asNumber()), static_cast<f32>(t[at * 2 + 1].asNumber())});
        }
        const i64 material = materials[materials.size() > 1 ? f : 0u].asInt();
        if (material < 0 || material > 0xFFFF) return fail("a face has a wrong material");
        if (out.mesh.addFace(face, faceUvs, static_cast<u32>(material), smooth[smooth.size() > 1 ? f : 0u].asBool(true)) == kNone) return fail("a face has the same point twice");
    }
    if (at != corners.size()) return fail("there are more corners than the faces have");
    return true;
}

void makeModelData(const EditableModel& model, ModelData& out) {
    out = ModelData();
    const f32 angle = model.smoothing * kDegreesToRadians;
    u32 levels = min(model.subdivisions, EditableModel::kMaxSubdivisions);
    // Each level makes four faces of one
    while (levels > 0 && (static_cast<u64>(model.mesh.halfEdgeCount()) << (2 * (levels - 1))) > EditableModel::kMaxFaces) --levels;
    out.meshes.push(levels > 0 ? subdivideCatmullClark(model.mesh, levels).toMesh(angle) : model.mesh.toMesh(angle));
    u32 used = 0;
    for (const Submesh& part : out.meshes[0].submeshes) used = max(used, part.material + 1);
    for (u32 i = 0; i < max(used, model.materials.size()); ++i) {
        MaterialInfo& info = out.materials.emplace();
        const EditableModel::Material given = i < model.materials.size() ? model.materials[i] : EditableModel::Material();
        info.name = given.name;
        info.file = given.file;
        info.baseColor = given.color;
        info.metallic = given.metallic;
        info.roughness = given.roughness;
    }
    NodeInfo& node = out.nodes.emplace();
    node.mesh = 0;
    out.roots.push(0);
}

} // namespace nt::geometry
