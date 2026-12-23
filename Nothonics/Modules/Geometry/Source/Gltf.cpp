#include <Nothonics/Core/Json.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Transform.h>

namespace nt::geometry {

// --- ModelData ---------------------------------------------------------------------------------------------

bool noResources(StringView, Array<u8>&) { return false; }

Mat4 ModelData::worldMatrix(i32 node) const {
    Mat4 m = Mat4::identity();
    for (u32 guard = 0; node >= 0 && guard < nodes.size(); ++guard) {
        m = nodes[static_cast<u32>(node)].local * m;
        node = nodes[static_cast<u32>(node)].parent;
    }
    return m;
}

Mesh ModelData::flatten() const {
    Mesh out;
    bool any = false;
    for (u32 n = 0; n < nodes.size(); ++n) {
        if (nodes[n].mesh < 0 || static_cast<u32>(nodes[n].mesh) >= meshes.size()) continue;
        out.append(meshes[static_cast<u32>(nodes[n].mesh)], worldMatrix(static_cast<i32>(n)));
        any = true;
    }
    if (!any) {
        for (const Mesh& m : meshes) out.append(m);
    }
    return out;
}

// --- Base64 ----------------------------------------------------------------------------------------------------

namespace {
constexpr char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
i32 base64Value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}
} // namespace

void encodeBase64(Span<const u8> data, String& out) {
    u32 i = 0;
    for (; i + 2 < data.size(); i += 3) {
        const u32 v = (static_cast<u32>(data[i]) << 16) | (static_cast<u32>(data[i + 1]) << 8) | data[i + 2];
        out.append(kBase64[(v >> 18) & 63]).append(kBase64[(v >> 12) & 63]).append(kBase64[(v >> 6) & 63]).append(kBase64[v & 63]);
    }
    if (i < data.size()) {
        u32 v = static_cast<u32>(data[i]) << 16;
        if (i + 1 < data.size()) v |= static_cast<u32>(data[i + 1]) << 8;
        out.append(kBase64[(v >> 18) & 63]).append(kBase64[(v >> 12) & 63]);
        out.append(i + 1 < data.size() ? kBase64[(v >> 6) & 63] : '=');
        out.append('=');
    }
}

bool decodeBase64(StringView text, Array<u8>& out) {
    u32 buffer = 0;
    u32 bits = 0;
    for (char c : text) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue;
        const i32 v = base64Value(c);
        if (v < 0) return false;
        buffer = (buffer << 6) | static_cast<u32>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push(static_cast<u8>((buffer >> bits) & 0xFF));
        }
    }
    return true;
}

// --- glTF import ----------------------------------------------------------------------------------------------

namespace {

constexpr u32 kGlbMagic = 0x46546C67;     // "glTF"
constexpr u32 kChunkJson = 0x4E4F534A;    // "JSON"
constexpr u32 kChunkBinary = 0x004E4942;  // "BIN\0"

u32 readU32(const u8* p) { return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) | (static_cast<u32>(p[2]) << 16) | (static_cast<u32>(p[3]) << 24); }

u32 componentCount(StringView type) {
    if (type == StringView("SCALAR")) return 1;
    if (type == StringView("VEC2")) return 2;
    if (type == StringView("VEC3")) return 3;
    if (type == StringView("VEC4")) return 4;
    if (type == StringView("MAT2")) return 4;
    if (type == StringView("MAT3")) return 9;
    if (type == StringView("MAT4")) return 16;
    return 0;
}
u32 componentSize(u32 type) {
    switch (type) {
    case 5120:
    case 5121: return 1;
    case 5122:
    case 5123: return 2;
    case 5125:
    case 5126: return 4;
    default: return 0;
    }
}

class GltfReader {
public:
    GltfReader(const JsonValue& root, Array<Array<u8>>& buffers) : m_root(root), m_buffers(buffers) {}

    // Reads accessor `index` as floats (normalized integers mapped to [0, 1] or [-1, 1]).
    bool floats(i64 index, Array<f32>& out, u32& components, u32& count) const {
        Accessor a;
        if (!accessor(index, a)) return false;
        components = a.components;
        count = a.count;
        out.clear();
        out.resize(count * components);
        for (u32 i = 0; a.elements.data && i < count; ++i) decode(a, a.elements.data + static_cast<u64>(a.elements.stride) * i, &out[i * components]);
        for (u32 i = 0; i < a.sparseCount; ++i) {
            const u32 target = readIndex(a.sparseIndices.data + static_cast<u64>(a.sparseIndices.stride) * i, a.sparseIndexType);
            if (target >= count) return false;
            decode(a, a.sparseValues.data + static_cast<u64>(a.sparseValues.stride) * i, &out[target * components]);
        }
        return true;
    }

    bool indices(i64 index, Array<u32>& out) const {
        Accessor a;
        if (!accessor(index, a) || a.components != 1 || !a.elements.data || a.sparseCount > 0) return false;
        if (a.type != 5121 && a.type != 5123 && a.type != 5125) return false;
        out.resize(a.count);
        for (u32 i = 0; i < a.count; ++i) out[i] = readIndex(a.elements.data + static_cast<u64>(a.elements.stride) * i, a.type);
        return true;
    }

    bool viewBytes(i64 viewIndex, Array<u8>& out) const {
        View view;
        if (!bufferView(viewIndex, view)) return false;
        out.resize(static_cast<u32>(view.size));
        if (view.size > 0) __builtin_memcpy(out.data(), view.data, view.size);
        return true;
    }

private:
    // Files come from anywhere: every offset, size and count is checked before it is used.
    struct View {
        const u8* data = nullptr;
        u64 size = 0;
        u32 stride = 0; // 0: tightly packed
    };
    struct Elements {
        const u8* data = nullptr; // null: all zeros
        u32 stride = 0;
    };
    struct Accessor {
        Elements elements, sparseIndices, sparseValues;
        u32 count = 0, components = 0, type = 0, sparseCount = 0, sparseIndexType = 0;
        bool normalized = false;
    };
    static constexpr u64 kMaxValues = 1u << 30;
    static constexpr u64 kMaxZeroValues = 1u << 24; // without data, the file's size sets no limit

    bool bufferView(i64 index, View& out) const {
        const JsonValue& views = m_root["bufferViews"];
        if (index < 0 || static_cast<u64>(index) >= views.size()) return false;
        const JsonValue& view = views[static_cast<u32>(index)];
        const i64 buffer = view["buffer"].asInt(-1), offset = view["byteOffset"].asInt(0), length = view["byteLength"].asInt(-1), stride = view["byteStride"].asInt(0);
        if (buffer < 0 || static_cast<u64>(buffer) >= m_buffers.size() || offset < 0 || length < 0 || stride < 0 || stride > 0xFFFF) return false;
        const Array<u8>& bytes = m_buffers[static_cast<u32>(buffer)];
        if (static_cast<u64>(offset) > bytes.size() || static_cast<u64>(length) > bytes.size() - static_cast<u64>(offset)) return false;
        out = View{bytes.data() + offset, static_cast<u64>(length), static_cast<u32>(stride)};
        return true;
    }
    bool elementsOf(const JsonValue& source, u32 count, u32 elementSize, Elements& out) const {
        View view;
        const i64 offset = source["byteOffset"].asInt(0);
        if (!bufferView(source["bufferView"].asInt(-1), view) || offset < 0 || static_cast<u64>(offset) > view.size) return false;
        const u32 stride = view.stride ? view.stride : elementSize;
        if (stride < elementSize) return false;
        if (count > 0 && static_cast<u64>(stride) * (count - 1) + elementSize > view.size - static_cast<u64>(offset)) return false;
        out = Elements{view.data + offset, stride};
        return true;
    }
    bool accessor(i64 index, Accessor& out) const {
        const JsonValue& accessors = m_root["accessors"];
        if (index < 0 || static_cast<u64>(index) >= accessors.size()) return false;
        const JsonValue& a = accessors[static_cast<u32>(index)];
        out.components = componentCount(a["type"].asString());
        out.type = static_cast<u32>(a["componentType"].asInt());
        out.normalized = a["normalized"].asBool(false);
        const u32 size = componentSize(out.type) * out.components;
        const i64 count = a["count"].asInt(-1);
        if (size == 0 || count < 0 || static_cast<u64>(count) > kMaxValues / out.components) return false;
        out.count = static_cast<u32>(count);
        if (a.find("bufferView")) {
            if (!elementsOf(a, out.count, size, out.elements)) return false;
        } else if (static_cast<u64>(count) * out.components > kMaxZeroValues) {
            return false;
        }
        if (const JsonValue* sparse = a.find("sparse")) {
            const i64 changed = (*sparse)["count"].asInt(-1);
            if (changed < 0 || changed > count) return false;
            const JsonValue& indexSource = (*sparse)["indices"];
            out.sparseCount = static_cast<u32>(changed);
            out.sparseIndexType = static_cast<u32>(indexSource["componentType"].asInt());
            if (out.sparseIndexType != 5121 && out.sparseIndexType != 5123 && out.sparseIndexType != 5125) return false;
            if (!elementsOf(indexSource, out.sparseCount, componentSize(out.sparseIndexType), out.sparseIndices)) return false;
            if (!elementsOf((*sparse)["values"], out.sparseCount, size, out.sparseValues)) return false;
        }
        return true;
    }

    static u32 readIndex(const u8* p, u32 type) {
        if (type == 5121) return p[0];
        if (type == 5123) return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8);
        return readU32(p);
    }
    static void decode(const Accessor& a, const u8* element, f32* out) {
        const u32 size = componentSize(a.type);
        for (u32 c = 0; c < a.components; ++c) {
            const u8* p = element + c * size;
            f32 v = 0.0f;
            switch (a.type) {
            case 5120: v = a.normalized ? max(static_cast<f32>(static_cast<i8>(p[0])) / 127.0f, -1.0f) : static_cast<f32>(static_cast<i8>(p[0])); break;
            case 5121: v = a.normalized ? static_cast<f32>(p[0]) / 255.0f : static_cast<f32>(p[0]); break;
            case 5122: {
                i16 s;
                __builtin_memcpy(&s, p, 2);
                v = a.normalized ? max(static_cast<f32>(s) / 32767.0f, -1.0f) : static_cast<f32>(s);
                break;
            }
            case 5123: {
                u16 s;
                __builtin_memcpy(&s, p, 2);
                v = a.normalized ? static_cast<f32>(s) / 65535.0f : static_cast<f32>(s);
                break;
            }
            case 5125: v = static_cast<f32>(readU32(p)); break;
            case 5126: __builtin_memcpy(&v, p, 4); break;
            default: break;
            }
            out[c] = v;
        }
    }

    const JsonValue& m_root;
    Array<Array<u8>>& m_buffers;
};

Vec4 readVec4(const JsonValue& v, Vec4 fallback) {
    if (!v.isArray() || v.size() < 4) return fallback;
    return Vec4{static_cast<f32>(v[0u].asNumber()), static_cast<f32>(v[1u].asNumber()), static_cast<f32>(v[2u].asNumber()), static_cast<f32>(v[3u].asNumber())};
}

bool loadUri(StringView uri, ResourceLoader load, Array<u8>& out) {
    if (uri.startsWith("data:")) {
        const usize comma = uri.find(',');
        if (comma == StringView::kNotFound) return false;
        if (uri.substr(0, comma).find(StringView(";base64")) == StringView::kNotFound) return false;
        return decodeBase64(uri.substr(comma + 1), out);
    }
    // Percent-decode (spaces in file names are written %20).
    String decoded;
    for (usize i = 0; i < uri.size(); ++i) {
        if (uri[i] == '%' && i + 2 < uri.size()) {
            auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) - 'a' + 10; };
            decoded.append(static_cast<char>(hex(uri[i + 1]) * 16 + hex(uri[i + 2])));
            i += 2;
        } else {
            decoded.append(uri[i]);
        }
    }
    return load(decoded.view(), out);
}

// The index in `value`, or -1 when it is missing or not below `count`.
i32 checkedIndex(const JsonValue& value, u32 count) {
    const i64 index = value.asInt(-1);
    return index >= 0 && index < static_cast<i64>(count) ? static_cast<i32>(index) : -1;
}

// Triangle list from a primitive's mode (4 triangles, 5 strip, 6 fan).
bool triangleList(u32 mode, Array<u32>& indices) {
    if (mode == 4) return true;
    Array<u32> list;
    if (mode == 5) {
        for (u32 i = 0; i + 2 < indices.size(); ++i) {
            if (i % 2 == 0) list.pushAll(indices[i], indices[i + 1], indices[i + 2]);
            else list.pushAll(indices[i + 1], indices[i], indices[i + 2]);
        }
    } else if (mode == 6) {
        for (u32 i = 1; i + 1 < indices.size(); ++i) list.pushAll(indices[0], indices[i], indices[i + 1]);
    } else {
        return false; // points and lines are not meshes
    }
    indices = static_cast<Array<u32>&&>(list);
    return true;
}

} // namespace

bool importGltf(Span<const u8> data, ResourceLoader load, ModelData& out, String* error) {
    out = ModelData{};
    auto fail = [&](const char* message) {
        if (error) *error = String(message);
        return false;
    };
    StringView json;
    Array<Array<u8>> buffers;
    Array<u8> glbBinary;
    bool hasGlbBinary = false;
    if (data.size() >= 12 && readU32(data.data()) == kGlbMagic) {
        const u32 length = min(readU32(data.data() + 8), static_cast<u32>(data.size()));
        u32 offset = 12;
        while (offset <= length && length - offset >= 8) {
            const u32 chunkLength = readU32(data.data() + offset);
            const u32 chunkType = readU32(data.data() + offset + 4);
            if (chunkLength > length - offset - 8) return fail("glb: truncated chunk");
            if (chunkType == kChunkJson) json = StringView(reinterpret_cast<const char*>(data.data() + offset + 8), chunkLength);
            if (chunkType == kChunkBinary && !hasGlbBinary) {
                glbBinary.resize(chunkLength);
                if (chunkLength > 0) __builtin_memcpy(glbBinary.data(), data.data() + offset + 8, chunkLength);
                hasGlbBinary = true;
            }
            offset += 8 + min((chunkLength + 3) & ~3u, length - offset - 8);
        }
        if (json.empty()) return fail("glb: no JSON chunk");
    } else {
        json = StringView(reinterpret_cast<const char*>(data.data()), data.size());
    }
    JsonDocument doc;
    if (!doc.parse(json)) return fail("gltf: invalid JSON");
    const JsonValue& root = doc.root();
    if (root["asset"]["version"].asString().empty()) return fail("gltf: missing asset.version");

    // Buffers.
    const JsonValue& bufferList = root["buffers"];
    for (u32 b = 0; b < bufferList.size(); ++b) {
        Array<u8> bytes;
        const JsonValue* uri = bufferList[b].find("uri");
        if (!uri) {
            if (!hasGlbBinary) return fail("gltf: buffer without uri outside a glb");
            bytes = glbBinary;
        } else if (!loadUri(uri->asString(), load, bytes)) {
            return fail("gltf: a buffer could not be loaded");
        }
        buffers.push(static_cast<Array<u8>&&>(bytes));
    }
    GltfReader reader(root, buffers);

    // Textures (each with its image).
    const JsonValue& textures = root["textures"];
    const JsonValue& images = root["images"];
    for (u32 t = 0; t < textures.size(); ++t) {
        TextureInfo info;
        info.name = String(textures[t]["name"].asString());
        const JsonValue* source = textures[t].find("source");
        if (source && checkedIndex(*source, images.size()) >= 0) {
            const JsonValue& image = images[static_cast<u32>(source->asInt())];
            info.mimeType = String(image["mimeType"].asString());
            if (image.find("bufferView")) {
                reader.viewBytes(image["bufferView"].asInt(-1), info.data);
            } else if (const JsonValue* uri = image.find("uri")) {
                if (uri->asString().startsWith("data:")) loadUri(uri->asString(), load, info.data);
                else info.uri = String(uri->asString());
            }
            if (info.name.empty()) info.name = String(image["name"].asString());
        }
        out.textures.push(static_cast<TextureInfo&&>(info));
    }

    // Materials.
    const JsonValue& materials = root["materials"];
    for (u32 m = 0; m < materials.size(); ++m) {
        const JsonValue& src = materials[m];
        MaterialInfo info;
        info.name = String(src["name"].asString());
        const JsonValue& pbr = src["pbrMetallicRoughness"];
        const Vec4 base = readVec4(pbr["baseColorFactor"], Vec4{1, 1, 1, 1});
        info.baseColor = LinearColor{base.x, base.y, base.z, base.w};
        info.metallic = static_cast<f32>(pbr["metallicFactor"].asNumber(1.0));
        info.roughness = static_cast<f32>(pbr["roughnessFactor"].asNumber(1.0));
        info.baseColorTexture = checkedIndex(pbr["baseColorTexture"]["index"], out.textures.size());
        info.metallicRoughnessTexture = checkedIndex(pbr["metallicRoughnessTexture"]["index"], out.textures.size());
        info.normalTexture = checkedIndex(src["normalTexture"]["index"], out.textures.size());
        info.normalScale = static_cast<f32>(src["normalTexture"]["scale"].asNumber(1.0));
        info.occlusionTexture = checkedIndex(src["occlusionTexture"]["index"], out.textures.size());
        info.occlusionStrength = static_cast<f32>(src["occlusionTexture"]["strength"].asNumber(1.0));
        info.emissiveTexture = checkedIndex(src["emissiveTexture"]["index"], out.textures.size());
        const JsonValue& emissive = src["emissiveFactor"];
        if (emissive.isArray() && emissive.size() >= 3) {
            info.emissive = LinearColor{static_cast<f32>(emissive[0u].asNumber()), static_cast<f32>(emissive[1u].asNumber()),
                                        static_cast<f32>(emissive[2u].asNumber()), 1};
        }
        const StringView alpha = src["alphaMode"].asString("OPAQUE");
        info.alphaMode = alpha == StringView("MASK") ? AlphaMode::Mask : alpha == StringView("BLEND") ? AlphaMode::Blend : AlphaMode::Opaque;
        info.alphaCutoff = static_cast<f32>(src["alphaCutoff"].asNumber(0.5));
        info.doubleSided = src["doubleSided"].asBool(false);
        out.materials.push(static_cast<MaterialInfo&&>(info));
    }

    // Meshes: a submesh per primitive.
    const JsonValue& meshes = root["meshes"];
    Array<f32> values;
    bool anyMorphs = false;
    for (u32 m = 0; m < meshes.size(); ++m) {
        Mesh mesh;
        MeshMorphs morphs;
        const JsonValue& primitives = meshes[m]["primitives"];
        // Primitives often share their vertices, one for each material: these are read once
        struct Shared {
            Array<i64> streams;
            u32 first = 0, count = 0;
        };
        Array<Shared> read;
        for (u32 p = 0; p < primitives.size(); ++p) {
            const JsonValue& prim = primitives[p];
            const JsonValue& attributes = prim["attributes"];
            const auto readIndices = [&](Array<u32>& indices, u32 vertices) {
                if (prim.find("indices")) {
                    if (!reader.indices(prim["indices"].asInt(), indices)) return false;
                } else {
                    indices.resize(vertices);
                    for (u32 i = 0; i < vertices; ++i) indices[i] = i;
                }
                for (const u32 i : indices) {
                    if (i >= vertices) return false;
                }
                return true;
            };
            const i64 material = prim["material"].asInt(-1);
            const u32 materialIndex = material >= 0 && static_cast<u64>(material) < out.materials.size() ? static_cast<u32>(material) : 0;
            Shared source;
            static constexpr const char* kStreams[] = {"POSITION", "NORMAL", "TANGENT", "TEXCOORD_0", "TEXCOORD_1", "COLOR_0", "JOINTS_0", "WEIGHTS_0"};
            for (const char* const name : kStreams) source.streams.push(attributes[name].asInt(-1));
            const JsonValue& targets = prim["targets"];
            for (u32 t = 0; t < targets.size(); ++t) {
                for (u32 s = 0; s < 3; ++s) source.streams.push(targets[t][kStreams[s]].asInt(-1));
            }
            const Shared* same = nullptr;
            for (const Shared& other : read) {
                bool equal = other.streams.size() == source.streams.size();
                for (u32 i = 0; equal && i < other.streams.size(); ++i) equal = other.streams[i] == source.streams[i];
                if (equal) same = &other;
            }
            if (same) {
                Array<u32> indices;
                if (!readIndices(indices, same->count)) return fail("gltf: unreadable indices");
                if (!triangleList(static_cast<u32>(prim["mode"].asInt(4)), indices)) continue;
                mesh.submeshes.push(Submesh{mesh.indices.size(), indices.size(), materialIndex});
                for (const u32 v : indices) mesh.indices.push(same->first + v);
                continue;
            }
            Mesh part;
            u32 components = 0, count = 0;
            if (!attributes.find("POSITION") || !reader.floats(attributes["POSITION"].asInt(), values, components, count) || components != 3) {
                return fail("gltf: a primitive has no readable POSITION");
            }
            part.positions.resize(count);
            for (u32 i = 0; i < count; ++i) part.positions[i] = Vec3{values[i * 3], values[i * 3 + 1], values[i * 3 + 2]};
            u32 n = 0;
            if (attributes.find("NORMAL") && reader.floats(attributes["NORMAL"].asInt(), values, components, n) && components == 3 && n == count) {
                part.normals.resize(count);
                for (u32 i = 0; i < count; ++i) part.normals[i] = Vec3{values[i * 3], values[i * 3 + 1], values[i * 3 + 2]};
            }
            if (attributes.find("TANGENT") && reader.floats(attributes["TANGENT"].asInt(), values, components, n) && components == 4 && n == count) {
                part.tangents.resize(count);
                for (u32 i = 0; i < count; ++i) part.tangents[i] = Vec4{values[i * 4], values[i * 4 + 1], values[i * 4 + 2], values[i * 4 + 3]};
            }
            const char* uvNames[2] = {"TEXCOORD_0", "TEXCOORD_1"};
            Array<Vec2>* uvStreams[2] = {&part.uvs, &part.uvs2};
            for (u32 s = 0; s < 2; ++s) {
                if (attributes.find(uvNames[s]) && reader.floats(attributes[uvNames[s]].asInt(), values, components, n) && components == 2 && n == count) {
                    uvStreams[s]->resize(count);
                    for (u32 i = 0; i < count; ++i) (*uvStreams[s])[i] = Vec2{values[i * 2], values[i * 2 + 1]};
                }
            }
            if (attributes.find("COLOR_0") && reader.floats(attributes["COLOR_0"].asInt(), values, components, n) && n == count && components >= 3) {
                part.colors.resize(count);
                for (u32 i = 0; i < count; ++i) {
                    part.colors[i] = Vec4{values[i * components], values[i * components + 1], values[i * components + 2], components == 4 ? values[i * 4 + 3] : 1.0f};
                }
            }
            if (attributes.find("JOINTS_0") && reader.floats(attributes["JOINTS_0"].asInt(), values, components, n) && components == 4 && n == count) {
                part.joints.resize(count);
                for (u32 i = 0; i < count; ++i) {
                    for (u32 k = 0; k < 4; ++k) part.joints[i].index[k] = static_cast<u16>(clamp(values[i * 4 + k], 0.0f, 65535.0f));
                }
            }
            if (attributes.find("WEIGHTS_0") && reader.floats(attributes["WEIGHTS_0"].asInt(), values, components, n) && components == 4 && n == count) {
                part.weights.resize(count);
                for (u32 i = 0; i < count; ++i) part.weights[i] = Vec4{values[i * 4], values[i * 4 + 1], values[i * 4 + 2], values[i * 4 + 3]};
            }
            if (!readIndices(part.indices, count)) return fail("gltf: unreadable indices");
            if (!triangleList(static_cast<u32>(prim["mode"].asInt(4)), part.indices)) continue;
            part.submeshes.push(Submesh{0, part.indices.size(), materialIndex});
            // Morph targets: vertices of primitives without them do not move.
            const u32 before = mesh.vertexCount();
            source.first = before, source.count = count;
            read.push(static_cast<Shared&&>(source));
            while (morphs.shapes.size() < targets.size()) {
                MorphShape shape;
                shape.name = String(meshes[m]["extras"]["targetNames"][morphs.shapes.size()].asString());
                shape.positions.resize(before);
                morphs.shapes.push(static_cast<MorphShape&&>(shape));
            }
            for (u32 t = 0; t < morphs.shapes.size(); ++t) {
                MorphShape& shape = morphs.shapes[t];
                const char* names[3] = {"POSITION", "NORMAL", "TANGENT"};
                Array<Vec3>* streams[3] = {&shape.positions, &shape.normals, &shape.tangents};
                for (u32 s = 0; s < 3; ++s) {
                    const bool has = t < targets.size() && targets[t].find(names[s]) && reader.floats(targets[t][names[s]].asInt(), values, components, n) &&
                                     components == 3 && n == count;
                    if (!has && streams[s]->empty() && s > 0) continue;
                    streams[s]->resize(before + count); // zeros
                    for (u32 i = 0; has && i < count; ++i) (*streams[s])[before + i] = Vec3{values[i * 3], values[i * 3 + 1], values[i * 3 + 2]};
                }
            }
            mesh.append(part);
        }
        for (u32 t = 0; t < morphs.shapes.size(); ++t) {
            morphs.weights.push(static_cast<f32>(meshes[m]["weights"][t].asNumber(0.0)));
            // Later primitives may have added normals: complete what came before.
            if (!morphs.shapes[t].normals.empty()) morphs.shapes[t].normals.resize(mesh.vertexCount());
            if (!morphs.shapes[t].tangents.empty()) morphs.shapes[t].tangents.resize(mesh.vertexCount());
        }
        anyMorphs = anyMorphs || !morphs.shapes.empty();
        out.meshes.push(static_cast<Mesh&&>(mesh));
        out.morphs.push(static_cast<MeshMorphs&&>(morphs));
    }
    if (!anyMorphs) out.morphs.clear();

    // Nodes.
    const JsonValue& nodes = root["nodes"];
    out.nodes.resize(nodes.size());
    for (u32 i = 0; i < nodes.size(); ++i) {
        const JsonValue& src = nodes[i];
        NodeInfo& node = out.nodes[i];
        node.name = String(src["name"].asString());
        node.mesh = checkedIndex(src["mesh"], out.meshes.size());
        node.skin = checkedIndex(src["skin"], root["skins"].size());
        const JsonValue& matrix = src["matrix"];
        if (matrix.isArray() && matrix.size() == 16) {
            for (u32 c = 0; c < 4; ++c) {
                node.local.columns[c] = Vec4{static_cast<f32>(matrix[c * 4].asNumber()), static_cast<f32>(matrix[c * 4 + 1].asNumber()),
                                             static_cast<f32>(matrix[c * 4 + 2].asNumber()), static_cast<f32>(matrix[c * 4 + 3].asNumber())};
            }
        } else {
            Transform t;
            const JsonValue& tr = src["translation"];
            if (tr.isArray() && tr.size() == 3) t.translation = Vec3{static_cast<f32>(tr[0u].asNumber()), static_cast<f32>(tr[1u].asNumber()), static_cast<f32>(tr[2u].asNumber())};
            const Vec4 r = readVec4(src["rotation"], Vec4{0, 0, 0, 1});
            t.rotation = Quat{r.x, r.y, r.z, r.w};
            const JsonValue& sc = src["scale"];
            if (sc.isArray() && sc.size() == 3) t.scale = Vec3{static_cast<f32>(sc[0u].asNumber()), static_cast<f32>(sc[1u].asNumber()), static_cast<f32>(sc[2u].asNumber())};
            node.local = t.toMat4();
        }
        const JsonValue& children = src["children"];
        for (u32 c = 0; c < children.size(); ++c) {
            const i32 child = checkedIndex(children[c], nodes.size());
            if (child < 0) return fail("gltf: a node has a child that does not exist");
            node.children.push(child);
        }
    }
    for (u32 i = 0; i < out.nodes.size(); ++i) {
        for (i32 c : out.nodes[i].children) {
            NodeInfo& child = out.nodes[static_cast<u32>(c)];
            if (child.parent >= 0) return fail("gltf: a node has two parents");
            child.parent = static_cast<i32>(i);
        }
    }
    // With one parent each, a node that no root reaches is part of a loop.
    Array<i32> reached;
    for (u32 i = 0; i < out.nodes.size(); ++i) {
        if (out.nodes[i].parent < 0) reached.push(static_cast<i32>(i));
    }
    for (u32 i = 0; i < reached.size(); ++i) {
        for (i32 c : out.nodes[static_cast<u32>(reached[i])].children) reached.push(c);
    }
    if (reached.size() != out.nodes.size()) return fail("gltf: the node hierarchy has a loop");
    const JsonValue& scenes = root["scenes"];
    const i64 scene = root["scene"].asInt(0);
    if (scenes.size() > 0 && static_cast<u64>(scene) < scenes.size()) {
        const JsonValue& rootNodes = scenes[static_cast<u32>(scene)]["nodes"];
        for (u32 r = 0; r < rootNodes.size(); ++r) {
            const i32 node = checkedIndex(rootNodes[r], out.nodes.size());
            if (node >= 0) out.roots.push(node);
        }
    } else {
        for (u32 i = 0; i < out.nodes.size(); ++i) {
            if (out.nodes[i].parent < 0) out.roots.push(static_cast<i32>(i));
        }
    }

    // Skins.
    const JsonValue& skins = root["skins"];
    for (u32 s = 0; s < skins.size(); ++s) {
        SkinInfo skin;
        skin.name = String(skins[s]["name"].asString());
        skin.skeleton = checkedIndex(skins[s]["skeleton"], out.nodes.size());
        const JsonValue& joints = skins[s]["joints"];
        for (u32 j = 0; j < joints.size(); ++j) {
            const i32 joint = checkedIndex(joints[j], out.nodes.size());
            if (joint < 0) return fail("gltf: a skin has a joint that does not exist");
            skin.joints.push(joint);
        }
        u32 components = 0, count = 0;
        if (skins[s].find("inverseBindMatrices") && reader.floats(skins[s]["inverseBindMatrices"].asInt(), values, components, count) && components == 16 && count >= skin.joints.size()) {
            for (u32 j = 0; j < count; ++j) {
                Mat4 m;
                for (u32 c = 0; c < 4; ++c) m.columns[c] = Vec4{values[j * 16 + c * 4], values[j * 16 + c * 4 + 1], values[j * 16 + c * 4 + 2], values[j * 16 + c * 4 + 3]};
                skin.inverseBindMatrices.push(m);
            }
        } else {
            for (u32 j = 0; j < skin.joints.size(); ++j) skin.inverseBindMatrices.push(Mat4::identity());
        }
        out.skins.push(static_cast<SkinInfo&&>(skin));
    }

    // Animations.
    const JsonValue& animations = root["animations"];
    for (u32 a = 0; a < animations.size(); ++a) {
        AnimationInfo animation;
        animation.name = String(animations[a]["name"].asString());
        const JsonValue& channels = animations[a]["channels"];
        const JsonValue& samplers = animations[a]["samplers"];
        for (u32 c = 0; c < channels.size(); ++c) {
            const JsonValue& target = channels[c]["target"];
            AnimationChannel channel;
            channel.node = static_cast<i32>(target["node"].asInt(-1));
            const StringView path = target["path"].asString();
            if (channel.node < 0 || static_cast<u32>(channel.node) >= out.nodes.size()) continue; // nothing to animate
            if (path == StringView("translation")) channel.path = AnimationChannel::Path::Translation;
            else if (path == StringView("rotation")) channel.path = AnimationChannel::Path::Rotation;
            else if (path == StringView("scale")) channel.path = AnimationChannel::Path::Scale;
            else if (path == StringView("weights")) channel.path = AnimationChannel::Path::Weights;
            else continue; // an extension's
            const i64 index = channels[c]["sampler"].asInt(-1);
            if (index < 0 || static_cast<u64>(index) >= samplers.size()) return fail("gltf: an animation channel has no sampler");
            const JsonValue& sampler = samplers[static_cast<u32>(index)];
            const StringView interpolation = sampler["interpolation"].asString("LINEAR");
            channel.interpolation = interpolation == StringView("STEP")          ? AnimationChannel::Interpolation::Step
                                    : interpolation == StringView("CUBICSPLINE") ? AnimationChannel::Interpolation::Cubic
                                                                                 : AnimationChannel::Interpolation::Linear;
            u32 components = 0, count = 0, keys = 0;
            if (!reader.floats(sampler["input"].asInt(-1), channel.times, components, keys) || components != 1 || keys == 0) return fail("gltf: unreadable animation times");
            if (!reader.floats(sampler["output"].asInt(-1), channel.values, components, count)) return fail("gltf: unreadable animation values");
            const u32 perKey = channel.interpolation == AnimationChannel::Interpolation::Cubic ? keys * 3 : keys;
            const u32 expected = channel.path == AnimationChannel::Path::Rotation ? 4u : channel.path == AnimationChannel::Path::Weights ? 1u : 3u;
            if (components != expected || count == 0 || (expected == 1 ? count % perKey != 0 : count != perKey)) return fail("gltf: animation values do not match their times");
            animation.channels.push(static_cast<AnimationChannel&&>(channel));
        }
        out.animations.push(static_cast<AnimationInfo&&>(animation));
    }
    return true;
}

// --- glTF export ------------------------------------------------------------------------------------------------

namespace {

struct BinaryBuilder {
    Array<u8> bytes;
    struct View {
        u32 offset, length, stride, target;
    };
    Array<View> views;
    u32 add(const void* data, u32 length, u32 stride, u32 target) {
        while (bytes.size() % 4 != 0) bytes.push(0);
        const u32 offset = bytes.size();
        bytes.resize(offset + length);
        __builtin_memcpy(bytes.data() + offset, data, length);
        views.push(View{offset, length, stride, target});
        return views.size() - 1;
    }
};

struct AccessorInfo {
    u32 view;
    u32 componentType;
    u32 count;
    const char* type;
    u32 boundComponents; // 0: no bounds
    f32 lo[3], hi[3];
    bool normalized;
};

} // namespace

bool exportGltf(const ModelData& model, GltfFormat format, Array<u8>& out) {
    out.clear();
    BinaryBuilder bin;
    Array<AccessorInfo> accessors;
    auto accessor = [&](const void* data, u32 count, u32 components, const char* type, u32 componentType, u32 target, bool bounds) {
        const u32 size = componentType == 5126 || componentType == 5125 ? 4 : componentType == 5123 ? 2 : 1;
        AccessorInfo a{};
        a.view = bin.add(data, count * components * size, 0, target);
        a.componentType = componentType;
        a.count = count;
        a.type = type;
        a.normalized = false;
        a.boundComponents = bounds ? components : 0;
        if (bounds) {
            const f32* f = static_cast<const f32*>(data);
            for (u32 c = 0; c < components; ++c) {
                a.lo[c] = 3.4e38f;
                a.hi[c] = -3.4e38f;
            }
            for (u32 i = 0; i < count; ++i) {
                for (u32 c = 0; c < components; ++c) {
                    a.lo[c] = min(a.lo[c], f[i * components + c]);
                    a.hi[c] = max(a.hi[c], f[i * components + c]);
                }
            }
        }
        accessors.push(a);
        return accessors.size() - 1;
    };

    String json;
    JsonWriter w(json);
    w.beginObject();
    w.key("asset").beginObject().key("version").string("2.0").key("generator").string("Nothonics").endObject();

    // Meshes.
    struct PrimitiveRefs {
        i32 position, normal, tangent, uv, uv2, color, joints, weights, indices;
        u32 material;
    };
    Array<Array<PrimitiveRefs>> meshPrimitives;
    struct MorphRefs {
        i32 position, normal, tangent;
    };
    Array<Array<MorphRefs>> meshMorphs;
    for (const Mesh& mesh : model.meshes) {
        Array<MorphRefs> targets;
        if (meshPrimitives.size() < model.morphs.size()) {
            for (const MorphShape& shape : model.morphs[meshPrimitives.size()].shapes) {
                MorphRefs refs;
                refs.position = static_cast<i32>(accessor(shape.positions.data(), shape.positions.size(), 3, "VEC3", 5126, 34962, true));
                refs.normal = shape.normals.empty() ? -1 : static_cast<i32>(accessor(shape.normals.data(), shape.normals.size(), 3, "VEC3", 5126, 34962, false));
                refs.tangent = shape.tangents.empty() ? -1 : static_cast<i32>(accessor(shape.tangents.data(), shape.tangents.size(), 3, "VEC3", 5126, 34962, false));
                targets.push(refs);
            }
        }
        meshMorphs.push(static_cast<Array<MorphRefs>&&>(targets));
        Array<PrimitiveRefs> prims;
        const u32 n = mesh.positions.size();
        PrimitiveRefs base{};
        base.position = static_cast<i32>(accessor(mesh.positions.data(), n, 3, "VEC3", 5126, 34962, true));
        base.normal = mesh.normals.empty() ? -1 : static_cast<i32>(accessor(mesh.normals.data(), n, 3, "VEC3", 5126, 34962, false));
        base.tangent = mesh.tangents.empty() ? -1 : static_cast<i32>(accessor(mesh.tangents.data(), n, 4, "VEC4", 5126, 34962, false));
        base.uv = mesh.uvs.empty() ? -1 : static_cast<i32>(accessor(mesh.uvs.data(), n, 2, "VEC2", 5126, 34962, false));
        base.uv2 = mesh.uvs2.empty() ? -1 : static_cast<i32>(accessor(mesh.uvs2.data(), n, 2, "VEC2", 5126, 34962, false));
        base.color = mesh.colors.empty() ? -1 : static_cast<i32>(accessor(mesh.colors.data(), n, 4, "VEC4", 5126, 34962, false));
        base.joints = base.weights = -1;
        if (!mesh.joints.empty()) {
            // A byte for each joint is enough for most skeletons
            u32 last = 0;
            for (const JointIndices& joints : mesh.joints) last = max(last, static_cast<u32>(max(max(joints.index[0], joints.index[1]), max(joints.index[2], joints.index[3]))));
            Array<u8> bytes;
            for (u32 i = 0; last < 256 && i < n * 4; ++i) bytes.push(static_cast<u8>(mesh.joints[i / 4].index[i % 4]));
            base.joints = static_cast<i32>(last < 256 ? accessor(bytes.data(), n, 4, "VEC4", 5121, 34962, false) : accessor(mesh.joints.data(), n, 4, "VEC4", 5123, 34962, false));
        }
        if (!mesh.weights.empty()) {
            // Whole parts of 65535, which must be their sum
            Array<u16> parts;
            for (const Vec4& weights : mesh.weights) {
                const f32 sum = weights.x + weights.y + weights.z + weights.w;
                i32 left = 65535;
                u32 most = 0;
                i32 part[4];
                for (u32 k = 0; k < 4; ++k) {
                    part[k] = sum > 0.0f ? static_cast<i32>(saturate(weights[k] / sum) * 65535.0f + 0.5f) : 0;
                    left -= part[k], most = part[k] > part[most] ? k : most;
                }
                part[most] += left;
                for (const i32 each : part) parts.push(static_cast<u16>(each));
            }
            base.weights = static_cast<i32>(accessor(parts.data(), n, 4, "VEC4", 5123, 34962, false));
            accessors.back().normalized = true;
        }
        for (const Submesh& s : mesh.resolvedSubmeshes()) {
            PrimitiveRefs p = base;
            p.indices = static_cast<i32>(accessor(mesh.indices.data() + s.firstIndex, s.indexCount, 1, "SCALAR", 5125, 34963, false));
            p.material = s.material;
            prims.push(p);
        }
        meshPrimitives.push(static_cast<Array<PrimitiveRefs>&&>(prims));
    }
    // Embedded images.
    Array<i32> imageView;
    for (const TextureInfo& t : model.textures) imageView.push(t.data.empty() ? -1 : static_cast<i32>(bin.add(t.data.data(), t.data.size(), 0, 0)));
    // Inverse bind matrices.
    Array<i32> skinAccessor;
    for (const SkinInfo& s : model.skins) {
        skinAccessor.push(s.inverseBindMatrices.empty() ? -1 : static_cast<i32>(accessor(s.inverseBindMatrices.data(), s.inverseBindMatrices.size(), 16, "MAT4", 5126, 0, false)));
    }

    // Animation samplers.
    struct SamplerRefs {
        u32 input, output;
    };
    Array<SamplerRefs> samplers;
    Array<u8> animated; // nodes that need separate translation, rotation and scale
    animated.resize(model.nodes.size());
    for (const AnimationInfo& animation : model.animations) {
        for (const AnimationChannel& c : animation.channels) {
            const bool cubic = c.interpolation == AnimationChannel::Interpolation::Cubic;
            const u32 components = c.path == AnimationChannel::Path::Rotation ? 4u : c.path == AnimationChannel::Path::Weights ? 1u : 3u;
            if (c.node < 0 || static_cast<u32>(c.node) >= model.nodes.size() || c.times.empty() || c.values.size() < c.times.size() * components * (cubic ? 3u : 1u)) return false;
            animated[static_cast<u32>(c.node)] = 1;
            SamplerRefs refs;
            refs.input = accessor(c.times.data(), c.times.size(), 1, "SCALAR", 5126, 0, true);
            refs.output = accessor(c.values.data(), c.values.size() / components, components, components == 4 ? "VEC4" : components == 3 ? "VEC3" : "SCALAR", 5126, 0, false);
            samplers.push(refs);
        }
    }

    w.key("meshes").beginArray();
    for (u32 m = 0; m < meshPrimitives.size(); ++m) {
        const Array<PrimitiveRefs>& prims = meshPrimitives[m];
        w.beginObject().key("primitives").beginArray();
        for (const PrimitiveRefs& p : prims) {
            w.beginObject().key("attributes").beginObject();
            w.key("POSITION").integer(p.position);
            if (p.normal >= 0) w.key("NORMAL").integer(p.normal);
            if (p.tangent >= 0) w.key("TANGENT").integer(p.tangent);
            if (p.uv >= 0) w.key("TEXCOORD_0").integer(p.uv);
            if (p.uv2 >= 0) w.key("TEXCOORD_1").integer(p.uv2);
            if (p.color >= 0) w.key("COLOR_0").integer(p.color);
            if (p.joints >= 0) w.key("JOINTS_0").integer(p.joints);
            if (p.weights >= 0) w.key("WEIGHTS_0").integer(p.weights);
            w.endObject();
            w.key("indices").integer(p.indices);
            if (p.material < model.materials.size()) w.key("material").integer(p.material);
            if (!meshMorphs[m].empty()) {
                w.key("targets").beginArray();
                for (const MorphRefs& t : meshMorphs[m]) {
                    w.beginObject().key("POSITION").integer(t.position);
                    if (t.normal >= 0) w.key("NORMAL").integer(t.normal);
                    if (t.tangent >= 0) w.key("TANGENT").integer(t.tangent);
                    w.endObject();
                }
                w.endArray();
            }
            w.endObject();
        }
        w.endArray();
        if (!meshMorphs[m].empty()) {
            const MeshMorphs& morphs = model.morphs[m];
            w.key("weights").beginArray();
            for (u32 t = 0; t < morphs.shapes.size(); ++t) w.number(t < morphs.weights.size() ? morphs.weights[t] : 0.0f);
            w.endArray().key("extras").beginObject().key("targetNames").beginArray();
            for (const MorphShape& shape : morphs.shapes) w.string(shape.name);
            w.endArray().endObject();
        }
        w.endObject();
    }
    w.endArray();

    if (!model.materials.empty()) {
        w.key("materials").beginArray();
        auto textureRef = [&](const char* name, i32 index) {
            if (index >= 0 && static_cast<u32>(index) < model.textures.size()) w.key(name).beginObject().key("index").integer(index).endObject();
        };
        for (const MaterialInfo& m : model.materials) {
            w.beginObject();
            if (!m.name.empty()) w.key("name").string(m.name);
            w.key("pbrMetallicRoughness").beginObject();
            w.key("baseColorFactor").beginArray().number(m.baseColor.r).number(m.baseColor.g).number(m.baseColor.b).number(m.baseColor.a).endArray();
            w.key("metallicFactor").number(m.metallic).key("roughnessFactor").number(m.roughness);
            textureRef("baseColorTexture", m.baseColorTexture);
            textureRef("metallicRoughnessTexture", m.metallicRoughnessTexture);
            w.endObject();
            textureRef("normalTexture", m.normalTexture);
            textureRef("occlusionTexture", m.occlusionTexture);
            textureRef("emissiveTexture", m.emissiveTexture);
            if (m.emissive.r > 0 || m.emissive.g > 0 || m.emissive.b > 0) {
                w.key("emissiveFactor").beginArray().number(m.emissive.r).number(m.emissive.g).number(m.emissive.b).endArray();
            }
            if (m.alphaMode != AlphaMode::Opaque) w.key("alphaMode").string(m.alphaMode == AlphaMode::Mask ? "MASK" : "BLEND");
            if (m.alphaMode == AlphaMode::Mask) w.key("alphaCutoff").number(m.alphaCutoff);
            if (m.doubleSided) w.key("doubleSided").boolean(true);
            w.endObject();
        }
        w.endArray();
    }
    if (!model.textures.empty()) {
        w.key("textures").beginArray();
        for (u32 t = 0; t < model.textures.size(); ++t) w.beginObject().key("source").integer(t).endObject();
        w.endArray();
        w.key("images").beginArray();
        for (u32 t = 0; t < model.textures.size(); ++t) {
            const TextureInfo& tex = model.textures[t];
            w.beginObject();
            if (!tex.name.empty()) w.key("name").string(tex.name);
            if (imageView[t] >= 0) w.key("bufferView").integer(imageView[t]).key("mimeType").string(tex.mimeType.empty() ? StringView("image/png") : tex.mimeType.view());
            else w.key("uri").string(tex.uri);
            w.endObject();
        }
        w.endArray();
    }
    // Nodes (one per mesh when the model has none).
    w.key("nodes").beginArray();
    if (model.nodes.empty()) {
        for (u32 m = 0; m < model.meshes.size(); ++m) w.beginObject().key("mesh").integer(m).endObject();
    } else {
        for (u32 i = 0; i < model.nodes.size(); ++i) {
            const NodeInfo& node = model.nodes[i];
            w.beginObject();
            if (!node.name.empty()) w.key("name").string(node.name);
            if (node.mesh >= 0) w.key("mesh").integer(node.mesh);
            if (node.skin >= 0) w.key("skin").integer(node.skin);
            if (animated[i]) {
                const Transform t = Transform::fromMat4(node.local);
                w.key("translation").beginArray().number(t.translation.x).number(t.translation.y).number(t.translation.z).endArray();
                w.key("rotation").beginArray().number(t.rotation.x).number(t.rotation.y).number(t.rotation.z).number(t.rotation.w).endArray();
                w.key("scale").beginArray().number(t.scale.x).number(t.scale.y).number(t.scale.z).endArray();
            } else {
                w.key("matrix").beginArray();
                for (u32 c = 0; c < 4; ++c) w.number(node.local.columns[c].x).number(node.local.columns[c].y).number(node.local.columns[c].z).number(node.local.columns[c].w);
                w.endArray();
            }
            if (!node.children.empty()) {
                w.key("children").beginArray();
                for (i32 c : node.children) w.integer(c);
                w.endArray();
            }
            w.endObject();
        }
    }
    w.endArray();
    w.key("scenes").beginArray().beginObject().key("nodes").beginArray();
    if (model.nodes.empty()) {
        for (u32 m = 0; m < model.meshes.size(); ++m) w.integer(m);
    } else if (!model.roots.empty()) {
        for (i32 r : model.roots) w.integer(r);
    } else {
        for (u32 i = 0; i < model.nodes.size(); ++i) {
            if (model.nodes[i].parent < 0) w.integer(i);
        }
    }
    w.endArray().endObject().endArray().key("scene").integer(0);
    if (!model.skins.empty()) {
        w.key("skins").beginArray();
        for (u32 s = 0; s < model.skins.size(); ++s) {
            const SkinInfo& skin = model.skins[s];
            w.beginObject();
            if (skinAccessor[s] >= 0) w.key("inverseBindMatrices").integer(skinAccessor[s]);
            if (skin.skeleton >= 0) w.key("skeleton").integer(skin.skeleton);
            w.key("joints").beginArray();
            for (i32 j : skin.joints) w.integer(j);
            w.endArray().endObject();
        }
        w.endArray();
    }
    if (!model.animations.empty()) {
        u32 next = 0;
        w.key("animations").beginArray();
        for (const AnimationInfo& animation : model.animations) {
            w.beginObject();
            if (!animation.name.empty()) w.key("name").string(animation.name);
            w.key("channels").beginArray();
            const char* paths[4] = {"translation", "rotation", "scale", "weights"};
            for (u32 c = 0; c < animation.channels.size(); ++c) {
                const AnimationChannel& channel = animation.channels[c];
                w.beginObject().key("sampler").integer(c).key("target").beginObject().key("node").integer(channel.node);
                w.key("path").string(paths[static_cast<u32>(channel.path)]).endObject().endObject();
            }
            w.endArray().key("samplers").beginArray();
            const char* interpolations[3] = {"STEP", "LINEAR", "CUBICSPLINE"};
            for (const AnimationChannel& channel : animation.channels) {
                w.beginObject().key("input").integer(samplers[next].input).key("output").integer(samplers[next].output);
                w.key("interpolation").string(interpolations[static_cast<u32>(channel.interpolation)]).endObject();
                ++next;
            }
            w.endArray().endObject();
        }
        w.endArray();
    }
    // Buffer, views and accessors.
    while (bin.bytes.size() % 4 != 0) bin.bytes.push(0);
    w.key("buffers").beginArray().beginObject().key("byteLength").integer(bin.bytes.size());
    if (format == GltfFormat::Embedded) {
        String uri("data:application/octet-stream;base64,");
        encodeBase64(bin.bytes.span(), uri);
        w.key("uri").string(uri);
    }
    w.endObject().endArray();
    w.key("bufferViews").beginArray();
    for (const BinaryBuilder::View& v : bin.views) {
        w.beginObject().key("buffer").integer(0).key("byteOffset").integer(v.offset).key("byteLength").integer(v.length);
        if (v.target) w.key("target").integer(v.target);
        w.endObject();
    }
    w.endArray();
    w.key("accessors").beginArray();
    for (const AccessorInfo& a : accessors) {
        w.beginObject().key("bufferView").integer(a.view).key("componentType").integer(a.componentType).key("count").integer(a.count).key("type").string(a.type);
        if (a.boundComponents > 0) {
            w.key("min").beginArray();
            for (u32 c = 0; c < a.boundComponents; ++c) w.number(a.lo[c]);
            w.endArray().key("max").beginArray();
            for (u32 c = 0; c < a.boundComponents; ++c) w.number(a.hi[c]);
            w.endArray();
        }
        w.endObject();
    }
    w.endArray();
    w.endObject();

    if (format == GltfFormat::Embedded) {
        out.resize(json.size());
        __builtin_memcpy(out.data(), json.cStr(), json.size());
        return true;
    }
    // GLB: header, JSON chunk (space padded), BIN chunk (zero padded).
    const u32 jsonLength = (json.size() + 3) & ~3u;
    const u32 binLength = bin.bytes.size();
    const u32 total = 12 + 8 + jsonLength + 8 + binLength;
    out.resize(total);
    auto put = [&](u32 offset, u32 value) { __builtin_memcpy(out.data() + offset, &value, 4); };
    put(0, kGlbMagic);
    put(4, 2);
    put(8, total);
    put(12, jsonLength);
    put(16, kChunkJson);
    __builtin_memcpy(out.data() + 20, json.cStr(), json.size());
    for (u32 i = json.size(); i < jsonLength; ++i) out[20 + i] = ' ';
    put(20 + jsonLength, binLength);
    put(24 + jsonLength, kChunkBinary);
    if (binLength) __builtin_memcpy(out.data() + 28 + jsonLength, bin.bytes.data(), binLength);
    return true;
}

} // namespace nt::geometry
