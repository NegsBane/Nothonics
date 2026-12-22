#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::geometry {

namespace {

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }

// Splits a line into whitespace-separated tokens.
void tokenize(StringView line, Array<StringView>& tokens) {
    tokens.clear();
    usize i = 0;
    while (i < line.size()) {
        while (i < line.size() && isSpace(line[i])) ++i;
        const usize start = i;
        while (i < line.size() && !isSpace(line[i])) ++i;
        if (i > start) tokens.push(line.substr(start, i - start));
    }
}

f32 toF32(StringView s, f32 fallback = 0.0f) {
    f32 v;
    return parseF32(s, v) ? v : fallback;
}

bool toInt(StringView s, i64& value) {
    if (s.empty()) return false;
    bool negative = false;
    usize i = 0;
    if (s[0] == '-' || s[0] == '+') {
        negative = s[0] == '-';
        i = 1;
    }
    if (i >= s.size()) return false;
    i64 v = 0;
    for (; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
    }
    value = negative ? -v : v;
    return true;
}

// Calls `line` for each line (without the newline), joining backslash continuations.
template <typename F>
void forEachLine(StringView text, F&& line) {
    usize start = 0;
    String joined;
    for (usize i = 0; i <= text.size(); ++i) {
        if (i < text.size() && text[i] != '\n') continue;
        StringView l = text.substr(start, i - start);
        start = i + 1;
        if (!l.empty() && l.back() == '\r') l = l.removeSuffix(1);
        if (!l.empty() && l.back() == '\\') {
            joined.append(l.removeSuffix(1));
            joined.append(' ');
            continue;
        }
        if (!joined.empty()) {
            joined.append(l);
            line(joined.view());
            joined.clear();
        } else {
            line(l);
        }
    }
}

StringView restOfLine(StringView line, StringView keyword) {
    StringView rest = line.substr(keyword.size());
    while (!rest.empty() && isSpace(rest.front())) rest = rest.removePrefix(1);
    while (!rest.empty() && isSpace(rest.back())) rest = rest.removeSuffix(1);
    return rest;
}

void parseMtl(StringView text, ModelData& out, HashMap<u64, u32>& materialByName) {
    Array<StringView> tokens;
    MaterialInfo* current = nullptr;
    auto texture = [&](StringView uri) {
        TextureInfo t;
        t.uri = String(uri);
        t.name = String(uri);
        out.textures.push(static_cast<TextureInfo&&>(t));
        return static_cast<i32>(out.textures.size() - 1);
    };
    forEachLine(text, [&](StringView line) {
        tokenize(line, tokens);
        if (tokens.empty() || tokens[0][0] == '#') return;
        const StringView key = tokens[0];
        if (key == StringView("newmtl") && tokens.size() >= 2) {
            const StringView name = restOfLine(line, key);
            const u64 h = hash64(name.data(), name.size());
            u32* existing = materialByName.find(h);
            if (!existing) {
                MaterialInfo m;
                m.name = String(name);
                m.metallic = 0.0f;
                m.roughness = 0.5f;
                out.materials.push(static_cast<MaterialInfo&&>(m));
                existing = &materialByName.set(h, out.materials.size() - 1);
            }
            current = &out.materials[*existing];
            return;
        }
        if (!current) return;
        if (key == StringView("Kd") && tokens.size() >= 4) {
            current->baseColor = LinearColor{toF32(tokens[1]), toF32(tokens[2]), toF32(tokens[3]), current->baseColor.a};
        } else if (key == StringView("Ke") && tokens.size() >= 4) {
            current->emissive = LinearColor{toF32(tokens[1]), toF32(tokens[2]), toF32(tokens[3]), 1};
        } else if (key == StringView("d") && tokens.size() >= 2) {
            current->baseColor.a = toF32(tokens[1], 1.0f);
            if (current->baseColor.a < 1.0f) current->alphaMode = AlphaMode::Blend;
        } else if (key == StringView("Tr") && tokens.size() >= 2) {
            current->baseColor.a = 1.0f - toF32(tokens[1], 0.0f);
            if (current->baseColor.a < 1.0f) current->alphaMode = AlphaMode::Blend;
        } else if (key == StringView("Ns") && tokens.size() >= 2) {
            // Phong exponent to roughness (Blinn-Phong to GGX approximation).
            current->roughness = clamp(sqrt(2.0f / (toF32(tokens[1]) + 2.0f)), 0.02f, 1.0f);
        } else if (key == StringView("Pr") && tokens.size() >= 2) {
            current->roughness = toF32(tokens[1], current->roughness);
        } else if (key == StringView("Pm") && tokens.size() >= 2) {
            current->metallic = toF32(tokens[1], current->metallic);
        } else if (key == StringView("map_Kd") && tokens.size() >= 2) {
            current->baseColorTexture = texture(tokens.back());
        } else if ((key == StringView("map_Bump") || key == StringView("bump") || key == StringView("norm")) && tokens.size() >= 2) {
            current->normalTexture = texture(tokens.back());
        } else if (key == StringView("map_Ke") && tokens.size() >= 2) {
            current->emissiveTexture = texture(tokens.back());
        }
    });
}

} // namespace

bool importObj(StringView text, ResourceLoader load, ModelData& out, String* error) {
    out = ModelData{};
    Array<Vec3> positions;
    Array<Vec4> vertexColors;
    Array<Vec2> uvs;
    Array<Vec3> normals;
    HashMap<u64, u32> materialByName;
    // Corners: (position, uv, normal) triples, deduplicated into mesh vertices.
    struct Corner {
        i64 p, t, n;
    };
    HashMap<u64, Array<u32>> vertexOf; // hash -> candidate vertices
    Array<Corner> vertexKey;
    Mesh mesh;
    bool anyUv = false, anyNormal = false, anyColor = false;
    // Triangles per material: indices into the mesh, grouped at the end.
    Array<Array<u32>> trianglesOfMaterial;
    u32 material = 0;
    bool usedDefault = false;
    Array<StringView> tokens, parts;
    Array<u32> polygon;
    Array<Vec3> points;
    Array<u32> local;
    String failure;

    auto vertexFor = [&](const Corner& c) -> u32 {
        const u64 h = hash64(&c, sizeof(c));
        Array<u32>* list = vertexOf.find(h);
        if (list) {
            for (u32 v : *list) {
                if (vertexKey[v].p == c.p && vertexKey[v].t == c.t && vertexKey[v].n == c.n) return v;
            }
        } else {
            list = &vertexOf.set(h, Array<u32>());
        }
        const u32 v = mesh.positions.size();
        mesh.positions.push(positions[static_cast<u32>(c.p)]);
        mesh.uvs.push(c.t >= 0 ? uvs[static_cast<u32>(c.t)] : Vec2{});
        mesh.normals.push(c.n >= 0 ? normals[static_cast<u32>(c.n)] : Vec3{});
        mesh.colors.push(static_cast<u32>(c.p) < vertexColors.size() ? vertexColors[static_cast<u32>(c.p)] : Vec4{1, 1, 1, 1});
        vertexKey.push(c);
        list->push(v);
        return v;
    };
    auto resolve = [](i64 index, u32 count) -> i64 {
        // 1-based; negative counts back from the latest element.
        if (index > 0) return index - 1 < static_cast<i64>(count) ? index - 1 : -1;
        if (index < 0) return static_cast<i64>(count) + index >= 0 ? static_cast<i64>(count) + index : -1;
        return -1;
    };

    forEachLine(text, [&](StringView line) {
        if (!failure.empty()) return;
        tokenize(line, tokens);
        if (tokens.empty() || tokens[0][0] == '#') return;
        const StringView key = tokens[0];
        if (key == StringView("v") && tokens.size() >= 4) {
            positions.push(Vec3{toF32(tokens[1]), toF32(tokens[2]), toF32(tokens[3])});
            if (tokens.size() >= 7) {
                while (vertexColors.size() + 1 < positions.size()) vertexColors.push(Vec4{1, 1, 1, 1});
                vertexColors.push(Vec4{toF32(tokens[4]), toF32(tokens[5]), toF32(tokens[6]), 1});
                anyColor = true;
            }
        } else if (key == StringView("vt") && tokens.size() >= 3) {
            uvs.push(Vec2{toF32(tokens[1]), toF32(tokens[2])});
        } else if (key == StringView("vn") && tokens.size() >= 4) {
            normals.push(Vec3{toF32(tokens[1]), toF32(tokens[2]), toF32(tokens[3])});
        } else if (key == StringView("f") && tokens.size() >= 4) {
            polygon.clear();
            points.clear();
            for (u32 i = 1; i < tokens.size(); ++i) {
                // v, v/vt, v//vn, v/vt/vn
                Corner c{-1, -1, -1};
                StringView field = tokens[i];
                i64 values[3] = {0, 0, 0};
                bool present[3] = {false, false, false};
                for (u32 k = 0; k < 3 && !field.empty(); ++k) {
                    const usize slash = field.find('/');
                    const StringView part = slash == StringView::kNotFound ? field : field.substr(0, slash);
                    present[k] = toInt(part, values[k]);
                    field = slash == StringView::kNotFound ? StringView() : field.substr(slash + 1);
                }
                c.p = present[0] ? resolve(values[0], positions.size()) : -1;
                if (c.p < 0) {
                    failure = String::format("obj: bad vertex reference '%.*s'", static_cast<int>(tokens[i].size()), tokens[i].data());
                    return;
                }
                if (present[1]) {
                    c.t = resolve(values[1], uvs.size());
                    anyUv = anyUv || c.t >= 0;
                }
                if (present[2]) {
                    c.n = resolve(values[2], normals.size());
                    anyNormal = anyNormal || c.n >= 0;
                }
                polygon.push(vertexFor(c));
                points.push(positions[static_cast<u32>(c.p)]);
            }
            local.clear();
            triangulatePolygon(points.span(), local);
            while (trianglesOfMaterial.size() <= material) trianglesOfMaterial.push(Array<u32>());
            for (u32 i : local) trianglesOfMaterial[material].push(polygon[i]);
            if (material == 0 && out.materials.empty()) usedDefault = true;
        } else if (key == StringView("usemtl") && tokens.size() >= 2) {
            const StringView name = restOfLine(line, key);
            const u64 h = hash64(name.data(), name.size());
            u32* existing = materialByName.find(h);
            if (!existing) {
                MaterialInfo m;
                m.name = String(name);
                m.metallic = 0.0f;
                m.roughness = 0.5f;
                out.materials.push(static_cast<MaterialInfo&&>(m));
                existing = &materialByName.set(h, out.materials.size() - 1);
            }
            material = *existing;
        } else if (key == StringView("mtllib") && tokens.size() >= 2) {
            for (u32 i = 1; i < tokens.size(); ++i) {
                Array<u8> bytes;
                if (load(tokens[i], bytes)) parseMtl(StringView(reinterpret_cast<const char*>(bytes.data()), bytes.size()), out, materialByName);
            }
        }
    });
    if (!failure.empty()) {
        if (error) *error = static_cast<String&&>(failure);
        return false;
    }
    if (mesh.positions.empty()) {
        if (error) *error = String("obj: no faces");
        return false;
    }
    (void)usedDefault;
    for (u32 m = 0; m < trianglesOfMaterial.size(); ++m) {
        if (trianglesOfMaterial[m].empty()) continue;
        const u32 first = mesh.indices.size();
        for (u32 i : trianglesOfMaterial[m]) mesh.indices.push(i);
        mesh.submeshes.push(Submesh{first, mesh.indices.size() - first, m});
    }
    if (!anyUv) mesh.uvs.clear();
    if (!anyColor) mesh.colors.clear();
    if (!anyNormal) {
        mesh.normals.clear();
        generateNormals(mesh, 1.05f);
    }
    if (out.materials.empty()) {
        MaterialInfo m;
        m.name = String("default");
        m.metallic = 0.0f;
        m.roughness = 0.5f;
        out.materials.push(static_cast<MaterialInfo&&>(m));
    }
    out.meshes.push(static_cast<Mesh&&>(mesh));
    NodeInfo node;
    node.name = String("obj");
    node.mesh = 0;
    out.nodes.push(static_cast<NodeInfo&&>(node));
    out.roots.push(0);
    return true;
}

} // namespace nt::geometry
