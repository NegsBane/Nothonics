#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/NumberStream.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/HeightmapIO.h>
#include <Nothonics/Terrain/TerrainFile.h>

NT_REFLECT_STRUCT_BEGIN(nt::terrain::MaterialLayer)
    NT_REFLECT_FIELD(name)
    NT_REFLECT_FIELD(color)
    NT_REFLECT_FIELD(roughness)
    NT_REFLECT_FIELD(minHeight)
    NT_REFLECT_FIELD(maxHeight)
    NT_REFLECT_FIELD(heightTransition)
    NT_REFLECT_FIELD(minSlope)
    NT_REFLECT_FIELD(maxSlope)
    NT_REFLECT_FIELD(slopeTransition)
    NT_REFLECT_FIELD(strength)
NT_REFLECT_STRUCT_END()

namespace nt::terrain {
namespace {

constexpr FileFormat kTerrainFile{fileType("TERR"), 1, 1, {}};
constexpr u32 kMaxSamples = 1u << 28;

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

bool fromText(const JsonValue& text, FileLoader load, TerrainData& out, String* error) {
    const StringView heights = text["heights"].asString();
    if (assetReference(text["heights"]).empty()) return fail(error, "\"heights\" must be the path of a file: \"@Terrain/Island.png\"");
    Array<u8> data;
    if (!load(heights, data)) return fail(error, String::format("'%.*s' cannot be read", static_cast<int>(heights.size()), heights.data()));
    const HeightmapFormat format = heights.endsWith(".r16") ? HeightmapFormat::Raw16 : heights.endsWith(".r32") ? HeightmapFormat::Raw32 : heights.endsWith(".pgm") ? HeightmapFormat::Pgm : HeightmapFormat::Png;
    const f32 spacing = static_cast<f32>(text["spacing"].asNumber(1.0));
    out.lowest = static_cast<f32>(text["lowest"].asNumber(0.0));
    out.highest = static_cast<f32>(text["highest"].asNumber(100.0));
    if (!(spacing > 0.0f) || !(out.highest > out.lowest)) return fail(error, "\"spacing\" must be above 0, and \"highest\" above \"lowest\"");
    const u32 columns = static_cast<u32>(clamp<i64>(text["columns"].asInt(), 0, 65536)), rows = static_cast<u32>(clamp<i64>(text["rows"].asInt(), 0, 65536));
    if (!importHeightmap(data.span(), format, {out.lowest, out.highest}, spacing, out.field, error, columns, rows)) return false;
    const Vec2 range = out.field.range();
    out.lowest = min(out.lowest, range.x);
    out.highest = max(out.highest, range.y);
    const Vec2 extent = out.field.extent();
    Vec3 origin{-extent.x * 0.5f, 0.0f, -extent.y * 0.5f};
    if (const JsonValue* given = text.find("origin"); given && !readJson(*given, origin)) return fail(error, "\"origin\" must be three numbers");
    out.field.setOrigin(origin);
    out.field.clearDirty();

    for (const JsonValue& item : text["layers"].items()) {
        if (!readJson(item, out.layers.emplace())) return fail(error, String::format("layer %u has a value of the wrong kind", out.layers.size()));
    }
    if (out.layers.size() > SplatMap::kMaxLayers) return fail(error, "too many layers");
    const StringView weights = text["weights"].asString();
    if (weights.empty()) {
        if (!out.layers.empty()) computeAutoMaterial(out.field, out.layers.span(), out.splat);
        return true;
    }
    asset::Image image;
    if (!load(weights, data)) return fail(error, String::format("'%.*s' cannot be read", static_cast<int>(weights.size()), weights.data()));
    if (!asset::decodeImage(data.span(), image, error)) return false;
    if (image.width != out.field.columns() || image.height != out.field.rows()) {
        asset::Image scaled;
        asset::convertImage(image, 4);
        asset::resizeImage(image, out.field.columns(), out.field.rows(), false, scaled);
        image = move(scaled);
    }
    const u32 layers = clamp(out.layers.size(), 1u, 4u);
    out.splat.resize(image.width, image.height, layers);
    for (u32 z = 0; z < image.height; ++z) {
        for (u32 x = 0; x < image.width; ++x) {
            f32 values[4] = {}, sum = 0.0f;
            for (u32 l = 0; l < layers; ++l) sum += values[l] = l < image.channels ? image.sample(x, z, l) : 0.0f;
            if (sum <= 0.0f) values[0] = 1.0f;
            out.splat.setWeights(x, z, {values, layers});
        }
    }
    return true;
}

} // namespace

bool loadTerrain(Span<const u8> file, FileLoader load, TerrainData& out, String* error) {
    out = TerrainData{};
    if (isAssetText(file)) {
        JsonDocument text;
        return parseAssetText(file, text, error) && fromText(text.root(), load, out, error);
    }
    VersionedFile opened;
    if (!opened.open(kTerrainFile, file, error)) return false;
    BinaryReader in(opened.content());
    const u32 columns = in.read<u32>(), rows = in.read<u32>();
    const f32 spacing = in.read<f32>();
    const Vec3 origin = in.read<Vec3>();
    out.lowest = in.read<f32>();
    out.highest = in.read<f32>();
    const f32 step = in.read<f32>();
    const u64 samples = static_cast<u64>(columns) * rows;
    // Flat ground takes almost no space, but still a byte for a thousand samples: more would not be believable.
    if (in.failed() || columns < 2 || rows < 2 || samples > kMaxSamples || samples / 1024 > file.size() || !(spacing > 0.0f)) return fail(error, "damaged");
    out.field.resize(columns, rows, spacing, origin);
    f32* const heights = out.field.data();
    Array<u32> line;
    line.resize(columns);
    for (u32& v : line) v = 0;
    for (u32 z = 0; z < rows; ++z) { // each row is the difference to the one above it
        const bool ok = readNumbers(in, columns, [&](u32 x, u32 v) {
            line[x] += v;
            heights[z * columns + x] = step > 0.0f ? out.lowest + static_cast<f32>(line[x]) * step : __builtin_bit_cast(f32, line[x]);
        });
        if (!ok) return fail(error, "damaged");
    }
    if (in.read<u8>()) {
        Array<u8> holes;
        holes.resize((columns - 1) * (rows - 1));
        if (!readNumbers(in, holes.size(), [&](u32 i, u32 v) { holes[i] = v != 0; })) return fail(error, "damaged");
        for (u32 i = 0; i < holes.size(); ++i) {
            if (holes[i]) out.field.setHole(i % (columns - 1), i / (columns - 1), true);
        }
    }
    out.field.clearDirty();
    const u64 layers = in.readVarU64();
    if (layers > SplatMap::kMaxLayers) return fail(error, "damaged");
    for (u64 i = 0; i < layers; ++i) {
        MaterialLayer& layer = out.layers.emplace();
        layer.name = String(in.readString());
        layer.color = in.read<LinearColor>();
        layer.roughness = in.read<f32>();
    }
    if (const u32 painted = in.read<u8>(); painted > 0) {
        if (painted > SplatMap::kMaxLayers) return fail(error, "damaged");
        Array<u8> weights;
        weights.resize(static_cast<u32>(samples) * painted);
        for (u32 l = 0; l < painted; ++l) {
            if (!readNumbers(in, static_cast<u32>(samples), [&](u32 i, u32 v) { weights[i * painted + l] = static_cast<u8>(v); })) return fail(error, "damaged");
        }
        if (!out.splat.restore(columns, rows, painted, move(weights))) return fail(error, "damaged");
    }
    return (!in.failed() && in.atEnd()) || fail(error, "damaged");
}

void encodeTerrain(const TerrainData& terrain, Array<u8>& file) {
    const Heightfield& field = terrain.field;
    const u32 columns = field.columns(), rows = field.rows();
    const f32* const heights = field.heights().data();
    const Vec2 range = field.range();
    const f32 lowest = min(terrain.lowest, range.x), highest = max(terrain.highest, range.y);
    // Up to 65 m in millimeters; more height in up to four times as much. Beyond that, floats.
    f32 step = max(0.001f, (highest - lowest) / 65535.0f);
    if (step > 0.004f || !(highest > lowest)) step = 0.0f;
    BinaryWriter out;
    out.write(columns);
    out.write(rows);
    out.write(field.spacing());
    out.write(field.origin());
    out.write(lowest);
    out.write(highest);
    out.write(step);
    const auto number = [&](u32 x, u32 z) {
        const f32 h = heights[z * columns + x];
        return step > 0.0f ? static_cast<u32>((h - lowest) / step + 0.5f) : __builtin_bit_cast(u32, h);
    };
    for (u32 z = 0; z < rows; ++z) writeNumbers(out, columns, [&](u32 x) { return number(x, z) - (z ? number(x, z - 1) : 0u); });
    out.write(static_cast<u8>(field.hasHoles()));
    if (field.hasHoles()) writeNumbers(out, (columns - 1) * (rows - 1), [&](u32 i) { return field.holes()[i] ? 1u : 0u; });
    out.writeVarU64(terrain.layers.size());
    for (const MaterialLayer& layer : terrain.layers) {
        out.writeString(layer.name.view());
        out.write(layer.color);
        out.write(layer.roughness);
    }
    const SplatMap& splat = terrain.splat;
    out.write(static_cast<u8>(splat.data().empty() ? 0 : splat.layers()));
    for (u32 l = 0; l < splat.layers() && !splat.data().empty(); ++l) {
        writeNumbers(out, columns * rows, [&](u32 i) { return static_cast<u32>(splat.data()[i * splat.layers() + l]); });
    }
    writeVersionedFile(kTerrainFile, out.bytes(), file);
}

} // namespace nt::terrain
