#include <Nothonics/Core/NumberStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/EditableModel.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Optimize.h>
#include <Nothonics/Math/Packing.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::geometry {
namespace {

f32 powerOfTwo(i32 exponent) { return __builtin_bit_cast(f32, static_cast<u32>(clamp(exponent, -126, 127) + 127) << 23); }

// Version 2: the files of materials, at the end
bool addMaterialFiles(Span<const u8> older, Array<u8>& newer) {
    newer.resize(static_cast<u32>(older.size()) + 1);
    __builtin_memcpy(newer.data(), older.data(), older.size());
    newer.back() = 0; // none
    return true;
}
constexpr FileUpgrade kUpgrades[] = {&addMaterialFiles};
constexpr FileFormat kModelFile{fileType("MODL"), 2, 1, kUpgrades};

// --- Streams of vectors ---------------------------------------------------------------------------------------------

void writeFloats(BinaryWriter& out, Span<const f32> values, u32 components) {
    const u32 count = static_cast<u32>(values.size()) / components;
    for (u32 c = 0; c < components; ++c) writeNumbers(out, count, [&](u32 i) { return __builtin_bit_cast(u32, values[i * components + c]); });
}
bool readFloats(BinaryReader& in, Span<f32> values, u32 components) {
    const u32 count = static_cast<u32>(values.size()) / components;
    for (u32 c = 0; c < components; ++c) {
        if (!readNumbers(in, count, [&](u32 i, u32 v) { values[i * components + c] = __builtin_bit_cast(f32, v); })) return false;
    }
    return true;
}

template <typename T>
Span<const f32> floatsOf(const Array<T>& values) { return {reinterpret_cast<const f32*>(values.data()), values.size() * sizeof(T) / sizeof(f32)}; }
template <typename T>
Span<f32> floatsOf(Array<T>& values) { return {reinterpret_cast<f32*>(values.data()), values.size() * sizeof(T) / sizeof(f32)}; }

enum class Packing : u8 { None, Plain, Grid, Octahedral, Unit16, Octahedral10, Unit8 };
constexpr f32 kOctahedral10 = 511.0f;

// Rounded to multiples of a power of two, 2^exponent, if that is possible.
bool gridOf(Span<const f32> values, i32 coarsest, i32& exponent) {
    f32 largest = 0.0f;
    for (const f32 v : values) {
        if (!(abs(v) < 1e6f)) return false; // also for NaN
        largest = max(largest, abs(v));
    }
    exponent = coarsest;
    // Small things get a finer grid, of at least 4096 steps; and none has more than a float can hold.
    while (exponent > -40 && largest < 4096.0f * powerOfTwo(exponent)) --exponent;
    return largest * powerOfTwo(-exponent) < 8388608.0f;
}

void writeStream(BinaryWriter& out, Span<const f32> values, u32 components, Packing wanted, i32 coarsest) {
    i32 exponent = 0;
    if (values.empty()) wanted = Packing::None;
    if (wanted == Packing::Grid && !gridOf(values, coarsest, exponent)) wanted = Packing::Plain;
    if (wanted == Packing::Unit16 || wanted == Packing::Unit8) {
        for (const f32 v : values) {
            if (!(v >= 0.0f && v <= 1.0f)) wanted = Packing::Plain;
        }
    }
    out.write(wanted);
    const u32 count = static_cast<u32>(values.size()) / components;
    switch (wanted) {
    case Packing::None: break;
    case Packing::Plain: writeFloats(out, values, components); break;
    case Packing::Grid: {
        out.write(static_cast<i8>(exponent));
        const f32 scale = powerOfTwo(-exponent);
        for (u32 c = 0; c < components; ++c) writeNumbers(out, count, [&](u32 i) { return static_cast<u32>(static_cast<i32>(floor(values[i * components + c] * scale + 0.5f))); });
        break;
    }
    case Packing::Unit16:
        for (u32 c = 0; c < components; ++c) writeNumbers(out, count, [&](u32 i) { return static_cast<u32>(values[i * components + c] * 65535.0f + 0.5f); });
        break;
    case Packing::Unit8:
        for (u32 c = 0; c < components; ++c) writeNumbers(out, count, [&](u32 i) { return static_cast<u32>(values[i * components + c] * 255.0f + 0.5f); });
        break;
    case Packing::Octahedral10:
        for (u32 half = 0; half < 2; ++half) {
            writeNumbers(out, count, [&](u32 i) {
                const f32* v = &values[i * components];
                const Vec3 n{v[0], v[1], v[2]};
                const Vec2 flat = encodeOctahedral(lengthSquared(n) > 0.0f ? normalize(n) : Vec3{0, 0, 1});
                return static_cast<u32>(static_cast<i32>(floor((half ? flat.y : flat.x) * kOctahedral10 + 0.5f)));
            });
        }
        if (components == 4) writeNumbers(out, count, [&](u32 i) { return values[i * 4 + 3] < 0.0f ? 1u : 0u; });
        break;
    case Packing::Octahedral: // the fourth component is a sign
        for (u32 half = 0; half < 2; ++half) {
            writeNumbers(out, count, [&](u32 i) {
                const f32* v = &values[i * components];
                const Vec3 n{v[0], v[1], v[2]};
                return packOctahedral32(lengthSquared(n) > 0.0f ? normalize(n) : Vec3{0, 0, 1}) >> (half * 16) & 0xFFFF;
            });
        }
        if (components == 4) writeNumbers(out, count, [&](u32 i) { return values[i * 4 + 3] < 0.0f ? 1u : 0u; });
        break;
    }
}

bool readStream(BinaryReader& in, Span<f32> values, u32 components, bool& there) {
    const Packing packing = in.read<Packing>();
    const u32 count = static_cast<u32>(values.size()) / components;
    there = packing != Packing::None;
    switch (packing) {
    case Packing::None: return !in.failed();
    case Packing::Plain: return readFloats(in, values, components);
    case Packing::Grid: {
        const f32 scale = powerOfTwo(static_cast<i32>(in.read<i8>()));
        for (u32 c = 0; c < components; ++c) {
            if (!readNumbers(in, count, [&](u32 i, u32 v) { values[i * components + c] = static_cast<f32>(static_cast<i32>(v)) * scale; })) return false;
        }
        return true;
    }
    case Packing::Unit16:
        for (u32 c = 0; c < components; ++c) {
            if (!readNumbers(in, count, [&](u32 i, u32 v) { values[i * components + c] = static_cast<f32>(v & 0xFFFF) / 65535.0f; })) return false;
        }
        return true;
    case Packing::Unit8:
        for (u32 c = 0; c < components; ++c) {
            if (!readNumbers(in, count, [&](u32 i, u32 v) { values[i * components + c] = static_cast<f32>(v & 0xFF) / 255.0f; })) return false;
        }
        return true;
    case Packing::Octahedral10: {
        if (components < 3) return false;
        const auto flat = [](u32 v) { return clamp(static_cast<f32>(static_cast<i32>(v)) / kOctahedral10, -1.0f, 1.0f); };
        if (!readNumbers(in, count, [&](u32 i, u32 v) { values[i * components] = flat(v); })) return false;
        if (!readNumbers(in, count, [&](u32 i, u32 v) { values[i * components + 1] = flat(v); })) return false;
        for (u32 i = 0; i < count; ++i) {
            const Vec3 n = decodeOctahedral({values[i * components], values[i * components + 1]});
            for (u32 k = 0; k < 3; ++k) values[i * components + k] = n[k];
        }
        return components != 4 || readNumbers(in, count, [&](u32 i, u32 v) { values[i * 4 + 3] = v ? -1.0f : 1.0f; });
    }
    case Packing::Octahedral: {
        if (components < 3) return false; // damaged: no direction
        Array<u32> packed;
        packed.resize(count);
        if (!readNumbers(in, count, [&](u32 i, u32 v) { packed[i] = v & 0xFFFF; })) return false;
        if (!readNumbers(in, count, [&](u32 i, u32 v) { packed[i] |= v << 16; })) return false;
        for (u32 i = 0; i < count; ++i) {
            const Vec3 n = unpackOctahedral32(packed[i]);
            for (u32 k = 0; k < 3; ++k) values[i * components + k] = n[k];
        }
        return components != 4 || readNumbers(in, count, [&](u32 i, u32 v) { values[i * 4 + 3] = v ? -1.0f : 1.0f; });
    }
    }
    return false;
}

template <typename T>
void put(BinaryWriter& out, const Array<T>& stream, Packing packing, i32 coarsest = 0) {
    writeStream(out, floatsOf(stream), sizeof(T) / sizeof(f32), packing, coarsest);
}
template <typename T>
bool get(BinaryReader& in, Array<T>& stream, u32 count) {
    // Every stream that is there takes at least this byte, but an empty one can claim any number: only then is memory taken.
    if (in.remaining() == 0) return false;
    stream.resize(count);
    bool there = false;
    const bool ok = readStream(in, floatsOf(stream), sizeof(T) / sizeof(f32), there);
    if (!there || !ok) stream.clear();
    return ok;
}

// --- Parts of a model -----------------------------------------------------------------------------------------------

u32 readCount(BinaryReader& in, u32 bytesEach = 1) {
    const u64 count = in.readVarU64();
    if (count <= in.remaining() / bytesEach) return static_cast<u32>(count);
    in.fail();
    return 0;
}

void writeSubmeshes(BinaryWriter& out, const Array<Submesh>& submeshes) {
    out.writeVarU64(submeshes.size());
    for (const Submesh& s : submeshes) out.writeVarU64(s.firstIndex), out.writeVarU64(s.indexCount), out.writeVarU64(s.material);
}
void readSubmeshes(BinaryReader& in, Array<Submesh>& submeshes) {
    const u32 count = readCount(in, 3);
    for (u32 i = 0; i < count && !in.failed(); ++i) {
        Submesh s;
        s.firstIndex = static_cast<u32>(in.readVarU64());
        s.indexCount = static_cast<u32>(in.readVarU64());
        s.material = static_cast<u32>(in.readVarU64());
        submeshes.push(s);
    }
}

void writeIndices(BinaryWriter& out, const Array<u32>& indices) {
    out.writeVarU64(indices.size());
    writeNumbers(out, indices.size(), [&](u32 i) { return indices[i]; });
}
// How many numbers a stream may have: it takes no bytes if all are the same, so the file's size says nothing. Not more than
// a mesh of this many vertices, or this many bytes, can reasonably need.
bool readIndices(BinaryReader& in, Array<u32>& indices, u32 limit) {
    const u64 count = in.readVarU64();
    if (in.failed() || count > max(static_cast<u64>(limit), static_cast<u64>(in.remaining()) + 3)) return false;
    indices.resize(static_cast<u32>(count));
    return readNumbers(in, indices.size(), [&](u32 i, u32 v) { indices[i] = v; });
}

// The grid for the places of a mesh. Rounded, two corners that lie close together may fall into one, and a body that was closed
// is open then: it can no longer be broken, or swim. Such a mesh gets a finer grid, until it is as closed as it was
i32 gridFor(const Mesh& mesh, i32 coarsest) {
    i32 exponent = 0;
    if (!gridOf(floatsOf(mesh.positions), coarsest, exponent) || mesh.indices.empty() || !EditableMesh::fromMesh(mesh).isClosed()) return coarsest;
    Mesh rounded;
    rounded.indices = mesh.indices;
    for (const i32 finest = exponent - 6; exponent > finest; --exponent) {
        const f32 scale = powerOfTwo(-exponent);
        rounded.positions = mesh.positions;
        for (Vec3& p : rounded.positions) p = {floor(p.x * scale + 0.5f), floor(p.y * scale + 0.5f), floor(p.z * scale + 0.5f)};
        if (EditableMesh::fromMesh(rounded).isClosed()) break;
    }
    return exponent;
}

void writeMesh(BinaryWriter& out, const Mesh& mesh, const ModelFileSettings& settings) {
    const bool rounded = settings.rounded, small = settings.small;
    const u32 vertices = mesh.vertexCount();
    out.writeVarU64(vertices);
    const Packing grid = rounded ? Packing::Grid : Packing::Plain, unit = small ? Packing::Unit8 : rounded ? Packing::Unit16 : Packing::Plain;
    const Packing direction = small ? Packing::Octahedral10 : rounded ? Packing::Octahedral : Packing::Plain;
    const i32 coarsest = small ? -11 : -13;
    put(out, mesh.positions, grid, rounded ? gridFor(mesh, coarsest) : coarsest);
    put(out, mesh.normals, direction);
    put(out, mesh.tangents, direction);
    put(out, mesh.uvs, grid, small ? -12 : -14);
    put(out, mesh.uvs2, grid, small ? -12 : -14);
    put(out, mesh.colors, unit);
    put(out, mesh.weights, unit);
    out.write(static_cast<u8>(!mesh.joints.empty()));
    for (u32 k = 0; k < 4 && !mesh.joints.empty(); ++k) writeNumbers(out, vertices, [&](u32 i) { return mesh.joints[i].index[k]; });
    writeIndices(out, mesh.indices);
    writeSubmeshes(out, mesh.submeshes);
}

bool readMesh(BinaryReader& in, Mesh& mesh) {
    const u64 claimed = in.readVarU64();
    if (in.failed() || claimed > in.remaining() * 64ull) return false; // even flat and empty ones have some bytes
    const u32 vertices = static_cast<u32>(claimed);
    if (!get(in, mesh.positions, vertices) || !get(in, mesh.normals, vertices) || !get(in, mesh.tangents, vertices) || !get(in, mesh.uvs, vertices) ||
        !get(in, mesh.uvs2, vertices) || !get(in, mesh.colors, vertices) || !get(in, mesh.weights, vertices)) {
        return false;
    }
    if (in.read<u8>()) {
        mesh.joints.resize(vertices);
        for (u32 k = 0; k < 4; ++k) {
            if (!readNumbers(in, vertices, [&](u32 i, u32 v) { mesh.joints[i].index[k] = static_cast<u16>(v); })) return false;
        }
        for (Vec4& w : mesh.weights) { // rounding must not make a vertex shrink
            const f32 sum = w.x + w.y + w.z + w.w;
            if (sum > 0.5f && sum < 1.5f) w = w * (1.0f / sum);
        }
    }
    if (!readIndices(in, mesh.indices, vertices * 8)) return false;
    readSubmeshes(in, mesh.submeshes);
    return !in.failed() && mesh.validate();
}

void writeColor(BinaryWriter& out, const LinearColor& c) { out.write(c); }

void writeInts(BinaryWriter& out, const Array<i32>& values) {
    out.writeVarU64(values.size());
    for (const i32 v : values) out.writeVarI64(v);
}
void readInts(BinaryReader& in, Array<i32>& values) {
    const u32 count = readCount(in);
    for (u32 i = 0; i < count && !in.failed(); ++i) values.push(static_cast<i32>(in.readVarI64()));
}

void writeArray(BinaryWriter& out, const Array<f32>& values, u32 components) {
    if (components == 0 || values.size() % components != 0) components = 1;
    out.writeVarU64(values.size());
    out.write(static_cast<u8>(min(components, 255u)));
    if (components > 255) components = 1;
    writeFloats(out, values.span(), components);
}
bool readArray(BinaryReader& in, Array<f32>& values) {
    const u64 count = in.readVarU64();
    const u32 components = in.read<u8>();
    if (in.failed() || components == 0 || count % components != 0 || count > in.remaining() * 1024ull) return false;
    values.resize(static_cast<u32>(count));
    return readFloats(in, values.span(), components);
}

void readName(BinaryReader& in, String& out) { out = String(in.readString()); }

} // namespace

// --- Optimizing -----------------------------------------------------------------------------------------------------

namespace {

// Removes keys that lie on the line between the ones that stay.
void reduceKeys(AnimationChannel& channel, f32 tolerance) {
    const u32 keys = channel.times.size();
    if (channel.interpolation != AnimationChannel::Interpolation::Linear || keys < 3 || channel.values.size() % keys != 0) return;
    const u32 n = channel.values.size() / keys;
    const auto between = [&](u32 from, u32 to) {
        for (u32 k = from + 1; k < to; ++k) {
            const f32 span = channel.times[to] - channel.times[from], t = span > 0.0f ? (channel.times[k] - channel.times[from]) / span : 0.0f;
            f32 cosine = 0.0f;
            for (u32 c = 0; c < n; ++c) cosine += channel.values[from * n + c] * channel.values[to * n + c];
            const bool rotation = channel.path == AnimationChannel::Path::Rotation;
            // Over more than some degrees the shorter way around is no longer this line.
            if (rotation && cosine < 0.995f) return false;
            for (u32 c = 0; c < n; ++c) {
                const f32 expected = lerp(channel.values[from * n + c], channel.values[to * n + c], t);
                if (!(abs(expected - channel.values[k * n + c]) <= tolerance)) return false;
            }
        }
        return true;
    };
    u32 kept = 1, last = 0;
    const auto keep = [&](u32 k) {
        channel.times[kept] = channel.times[k];
        for (u32 c = 0; c < n; ++c) channel.values[kept * n + c] = channel.values[k * n + c];
        ++kept;
    };
    // `last` is where the last key that stays was. Keys only move down, so it can still be read there.
    for (u32 k = 2; k < keys; ++k) {
        if (k - last < 64 && between(last, k)) continue;
        last = k - 1;
        keep(last);
    }
    keep(keys - 1);
    channel.times.resize(kept);
    channel.values.resize(kept * n);
}

} // namespace

void makeModelLods(const Mesh& mesh, Array<MeshLod>& out) {
    out.clear();
    if (mesh.triangleCount() > 256) generateLods(mesh, 4, 0.4f, 0.05f, out);
}

void optimizeModel(ModelData& model, const ModelOptimization& settings) {
    model.lods.clear();
    model.lods.resize(model.meshes.size());
    for (u32 m = 0; m < model.meshes.size(); ++m) {
        Mesh& mesh = model.meshes[m];
        optimizeVertexCache(mesh);
        const bool morphs = m < model.morphs.size() && !model.morphs[m].shapes.empty(); // these have data for each vertex too
        if (!morphs) optimizeVertexFetch(mesh);
        if (settings.levelsOfDetail && mesh.joints.empty() && !morphs) makeModelLods(mesh, model.lods[m]);
        for (MeshLod& lod : model.lods[m]) optimizeVertexCache(lod.indices.span(), mesh.vertexCount());
    }
    if (settings.keyTolerance <= 0.0f) return;
    for (AnimationInfo& animation : model.animations) {
        for (AnimationChannel& channel : animation.channels) reduceKeys(channel, settings.keyTolerance);
    }
}

// --- The file -------------------------------------------------------------------------------------------------------

void encodeModel(const ModelData& model, Array<u8>& file, const ModelFileSettings& settings) {
    BinaryWriter out;
    const bool rounded = settings.rounded;
    out.writeVarU64(model.meshes.size());
    for (const Mesh& mesh : model.meshes) writeMesh(out, mesh, settings);

    out.writeVarU64(model.lods.size());
    for (const Array<MeshLod>& lods : model.lods) {
        out.writeVarU64(lods.size());
        for (const MeshLod& lod : lods) {
            out.write(lod.error);
            writeIndices(out, lod.indices);
            writeSubmeshes(out, lod.submeshes);
        }
    }

    out.writeVarU64(model.morphs.size());
    for (const MeshMorphs& morphs : model.morphs) {
        out.writeVarU64(morphs.shapes.size());
        for (const MorphShape& shape : morphs.shapes) {
            out.writeString(shape.name.view());
            out.writeVarU64(shape.positions.size());
            put(out, shape.positions, rounded ? Packing::Grid : Packing::Plain, -13);
            put(out, shape.normals, rounded ? Packing::Grid : Packing::Plain, -10);
            put(out, shape.tangents, rounded ? Packing::Grid : Packing::Plain, -10);
        }
        writeArray(out, morphs.weights, 1);
    }

    out.writeVarU64(model.materials.size());
    for (const MaterialInfo& m : model.materials) {
        out.writeString(m.name.view());
        writeColor(out, m.baseColor);
        writeColor(out, m.emissive);
        const f32 numbers[] = {m.metallic, m.roughness, m.normalScale, m.occlusionStrength, m.alphaCutoff};
        for (const f32 v : numbers) out.write(v);
        const i32 textures[] = {m.baseColorTexture, m.metallicRoughnessTexture, m.normalTexture, m.occlusionTexture, m.emissiveTexture};
        for (const i32 v : textures) out.writeVarI64(v);
        out.write(static_cast<u8>(m.alphaMode));
        out.write(static_cast<u8>(m.doubleSided));
    }

    out.writeVarU64(model.textures.size());
    for (const TextureInfo& t : model.textures) {
        out.writeString(t.name.view());
        out.writeString(t.uri.view());
        out.writeString(t.mimeType.view());
        out.writeVarU64(t.data.size());
        out.writeBytes(t.data.data(), t.data.size());
    }

    out.writeVarU64(model.nodes.size());
    for (const NodeInfo& n : model.nodes) {
        out.writeString(n.name.view());
        out.write(n.local);
        out.writeVarI64(n.parent);
        out.writeVarI64(n.mesh);
        out.writeVarI64(n.skin);
        writeInts(out, n.children);
    }
    writeInts(out, model.roots);

    out.writeVarU64(model.skins.size());
    for (const SkinInfo& s : model.skins) {
        out.writeString(s.name.view());
        writeInts(out, s.joints);
        out.writeVarU64(s.inverseBindMatrices.size());
        for (const Mat4& matrix : s.inverseBindMatrices) out.write(matrix);
        out.writeVarI64(s.skeleton);
    }

    out.writeVarU64(model.animations.size());
    for (const AnimationInfo& a : model.animations) {
        out.writeString(a.name.view());
        out.writeVarU64(a.channels.size());
        for (const AnimationChannel& c : a.channels) {
            out.writeVarI64(c.node);
            out.write(static_cast<u8>(c.path));
            out.write(static_cast<u8>(c.interpolation));
            writeArray(out, c.times, 1);
            writeArray(out, c.values, c.times.empty() ? 1 : c.values.size() / c.times.size());
        }
    }
    u32 files = 0;
    for (const MaterialInfo& m : model.materials) files += m.file.empty() ? 0 : 1;
    out.writeVarU64(files);
    for (u32 i = 0; i < model.materials.size(); ++i) {
        if (model.materials[i].file.empty()) continue;
        out.writeVarU64(i);
        out.writeString(model.materials[i].file.view());
    }
    writeVersionedFile(kModelFile, out.bytes(), file);
}

bool isModelFile(Span<const u8> file) { return isVersionedFile(kModelFile, file); }

bool decodeModel(Span<const u8> file, ModelData& result, String* error) {
    VersionedFile opened;
    if (!opened.open(kModelFile, file, error)) return false;
    BinaryReader in(opened.content());
    ModelData model;
    const auto damaged = [&] {
        if (error) *error = "damaged";
        return false;
    };
    for (u32 count = readCount(in), i = 0; i < count; ++i) {
        if (!readMesh(in, model.meshes.emplace())) return damaged();
    }
    for (u32 count = readCount(in), i = 0; i < count; ++i) {
        Array<MeshLod>& lods = model.lods.emplace();
        if (i >= model.meshes.size()) return damaged();
        const Mesh& mesh = model.meshes[i];
        for (u32 levels = readCount(in), l = 0; l < levels; ++l) {
            MeshLod& lod = lods.emplace();
            lod.error = in.read<f32>();
            if (!readIndices(in, lod.indices, mesh.indices.size())) return damaged();
            readSubmeshes(in, lod.submeshes);
            for (const u32 index : lod.indices) {
                if (index >= mesh.vertexCount()) return damaged();
            }
            for (const Submesh& s : lod.submeshes) {
                if (static_cast<u64>(s.firstIndex) + s.indexCount > lod.indices.size()) return damaged();
            }
        }
    }
    if (!model.lods.empty() && model.lods.size() != model.meshes.size()) return damaged();
    for (u32 count = readCount(in), i = 0; i < count; ++i) {
        MeshMorphs& morphs = model.morphs.emplace();
        for (u32 shapes = readCount(in), s = 0; s < shapes; ++s) {
            MorphShape& shape = morphs.shapes.emplace();
            readName(in, shape.name);
            const u64 vertices = in.readVarU64();
            if (in.failed() || i >= model.meshes.size() || vertices != model.meshes[i].vertexCount()) return damaged();
            const u32 n = static_cast<u32>(vertices);
            if (!get(in, shape.positions, n) || !get(in, shape.normals, n) || !get(in, shape.tangents, n)) return damaged();
        }
        if (!readArray(in, morphs.weights)) return damaged();
    }
    for (u32 count = readCount(in), i = 0; i < count && !in.failed(); ++i) {
        MaterialInfo& m = model.materials.emplace();
        readName(in, m.name);
        m.baseColor = in.read<LinearColor>();
        m.emissive = in.read<LinearColor>();
        f32* const numbers[] = {&m.metallic, &m.roughness, &m.normalScale, &m.occlusionStrength, &m.alphaCutoff};
        for (f32* v : numbers) *v = in.read<f32>();
        i32* const textures[] = {&m.baseColorTexture, &m.metallicRoughnessTexture, &m.normalTexture, &m.occlusionTexture, &m.emissiveTexture};
        for (i32* v : textures) *v = static_cast<i32>(in.readVarI64());
        const u8 mode = in.read<u8>();
        if (mode > static_cast<u8>(AlphaMode::Blend)) return damaged();
        m.alphaMode = static_cast<AlphaMode>(mode);
        m.doubleSided = in.read<u8>() != 0;
    }
    for (u32 count = readCount(in), i = 0; i < count && !in.failed(); ++i) {
        TextureInfo& t = model.textures.emplace();
        readName(in, t.name);
        readName(in, t.uri);
        readName(in, t.mimeType);
        t.data.resize(readCount(in));
        in.readBytes(t.data.data(), t.data.size());
    }
    for (u32 count = readCount(in, sizeof(Mat4)), i = 0; i < count && !in.failed(); ++i) {
        NodeInfo& n = model.nodes.emplace();
        readName(in, n.name);
        n.local = in.read<Mat4>();
        n.parent = static_cast<i32>(in.readVarI64());
        n.mesh = static_cast<i32>(in.readVarI64());
        n.skin = static_cast<i32>(in.readVarI64());
        readInts(in, n.children);
    }
    readInts(in, model.roots);
    for (u32 count = readCount(in), i = 0; i < count && !in.failed(); ++i) {
        SkinInfo& s = model.skins.emplace();
        readName(in, s.name);
        readInts(in, s.joints);
        for (u32 matrices = readCount(in, sizeof(Mat4)), k = 0; k < matrices; ++k) s.inverseBindMatrices.push(in.read<Mat4>());
        s.skeleton = static_cast<i32>(in.readVarI64());
    }
    for (u32 count = readCount(in), i = 0; i < count && !in.failed(); ++i) {
        AnimationInfo& a = model.animations.emplace();
        readName(in, a.name);
        for (u32 channels = readCount(in), k = 0; k < channels; ++k) {
            AnimationChannel& c = a.channels.emplace();
            c.node = static_cast<i32>(in.readVarI64());
            const u8 path = in.read<u8>(), interpolation = in.read<u8>();
            if (path > static_cast<u8>(AnimationChannel::Path::Weights) || interpolation > static_cast<u8>(AnimationChannel::Interpolation::Cubic)) return damaged();
            c.path = static_cast<AnimationChannel::Path>(path);
            c.interpolation = static_cast<AnimationChannel::Interpolation>(interpolation);
            if (!readArray(in, c.times) || !readArray(in, c.values)) return damaged();
        }
    }
    for (u32 count = readCount(in), i = 0; i < count && !in.failed(); ++i) {
        const u64 material = in.readVarU64();
        if (in.failed() || material >= model.materials.size()) return damaged();
        readName(in, model.materials[static_cast<u32>(material)].file);
    }
    if (in.failed() || !in.atEnd()) return damaged();
    // What the parts say about each other
    const i32 nodes = static_cast<i32>(model.nodes.size()), meshes = static_cast<i32>(model.meshes.size()), skins = static_cast<i32>(model.skins.size());
    const auto within = [](i32 index, i32 count) { return index >= -1 && index < count; };
    for (const NodeInfo& n : model.nodes) {
        if (!within(n.parent, nodes) || !within(n.mesh, meshes) || !within(n.skin, skins)) return damaged();
        for (const i32 child : n.children) {
            if (child < 0 || child >= nodes) return damaged();
        }
    }
    for (const i32 root : model.roots) {
        if (root < 0 || root >= nodes) return damaged();
    }
    for (const SkinInfo& s : model.skins) {
        if (!within(s.skeleton, nodes)) return damaged();
        for (const i32 joint : s.joints) {
            if (joint < 0 || joint >= nodes) return damaged();
        }
    }
    for (const AnimationInfo& a : model.animations) {
        for (const AnimationChannel& c : a.channels) {
            if (!within(c.node, nodes)) return damaged();
        }
    }
    result = move(model);
    return true;
}

bool readModel(StringView path, Span<const u8> file, ResourceLoader load, ModelData& out, String* error) {
    if (isModelFile(file)) return decodeModel(file, out, error);
    if (path.endsWith(".model") || isEditableModel(file)) {
        EditableModel made;
        if (!readEditableModel(file, made, error)) return false;
        makeModelData(made, out);
        return true;
    }
    if (path.endsWith(".obj") || path.endsWith(".OBJ")) return importObj({reinterpret_cast<const char*>(file.data()), file.size()}, load, out, error);
    if (path.endsWith(".3mf") || path.endsWith(".3MF")) return import3mf(file, out, error);
    return importGltf(file, load, out, error);
}

bool loadModel(StringView path, ResourceLoader load, ModelData& out, String* error) {
    Array<u8> file;
    if (!load(path, file)) {
        if (error) *error = String::format("'%.*s' cannot be read", static_cast<int>(path.size()), path.data());
        return false;
    }
    const usize slash = path.findLast('/');
    // "@Rock.glb" lies in the asset folder itself.
    const String folder(slash != StringView::kNotFound ? path.substr(0, slash + 1) : path.startsWith("@") ? StringView("@") : StringView());
    return readModel(path, file.span(), [&](StringView uri, Array<u8>& data) { return load((folder + uri).view(), data); }, out, error);
}

} // namespace nt::geometry
