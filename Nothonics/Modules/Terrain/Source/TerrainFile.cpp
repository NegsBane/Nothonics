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
    NT_REFLECT_FIELD(colorTexture)
    NT_REFLECT_FIELD(normalTexture)
    NT_REFLECT_FIELD(tiling)
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::ScatterRule)
    NT_REFLECT_FIELD(density)
    NT_REFLECT_FIELD(minSpacing)
    NT_REFLECT_FIELD(minHeight)
    NT_REFLECT_FIELD(maxHeight)
    NT_REFLECT_FIELD(minSlope)
    NT_REFLECT_FIELD(maxSlope)
    NT_REFLECT_FIELD(layer)
    NT_REFLECT_FIELD(minLayerWeight)
    NT_REFLECT_FIELD(minScale)
    NT_REFLECT_FIELD(maxScale)
    NT_REFLECT_FIELD(alignToNormal)
    NT_REFLECT_FIELD(sink)
    NT_REFLECT_FIELD(seed)
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::GrassLook)
    NT_REFLECT_FIELD(height)
    NT_REFLECT_FIELD(width)
    NT_REFLECT_FIELD(bend)
    NT_REFLECT_FIELD(baseColor)
    NT_REFLECT_FIELD(tipColor)
    NT_REFLECT_FIELD(wind)
NT_REFLECT_STRUCT_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::TerrainPlant)
    NT_REFLECT_FIELD(name)
    NT_REFLECT_FIELD(model)
    NT_REFLECT_FIELD(collider)
    NT_REFLECT_FIELD(rule)
    NT_REFLECT_FIELD(distance)
    NT_REFLECT_FIELD(castShadows)
    NT_REFLECT_FIELD(grass)
NT_REFLECT_STRUCT_END()

NT_REFLECT_ENUM_BEGIN(nt::terrain::TerrainPath::Kind)
    NT_REFLECT_ENUM_VALUE(Road)
    NT_REFLECT_ENUM_VALUE(River)
NT_REFLECT_ENUM_END()

NT_REFLECT_STRUCT_BEGIN(nt::terrain::TerrainPath)
    NT_REFLECT_FIELD(kind)
    NT_REFLECT_FIELD(name)
    NT_REFLECT_FIELD(closed)
    NT_REFLECT_FIELD(width)
    NT_REFLECT_FIELD(side)
    NT_REFLECT_FIELD(depth)
    NT_REFLECT_FIELD(level)
    NT_REFLECT_FIELD(smoothing)
    NT_REFLECT_FIELD(layer)
    NT_REFLECT_FIELD(material)
    NT_REFLECT_FIELD(repeat)
NT_REFLECT_STRUCT_END()

namespace nt::terrain {
namespace {

// Version 1 ended with the weights.
bool addDetails(Span<const u8> older, Array<u8>& newer) {
    BinaryWriter out;
    out.writeString("{}");
    newer.clear();
    newer.resize(older.size() + out.bytes().size());
    if (!older.empty()) __builtin_memcpy(newer.data(), older.data(), older.size());
    __builtin_memcpy(newer.data() + older.size(), out.bytes().data(), out.bytes().size());
    return true;
}
constexpr FileUpgrade kUpgrades[] = {&addDetails};
constexpr FileFormat kTerrainFile{fileType("TERR"), 2, 1, kUpgrades};
constexpr u32 kMaxSamples = 1u << 28;

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

// Layers, plants and paths, without the painted growth
bool readDetails(const JsonValue& text, TerrainData& out, String* error) {
    out.layers.clear();
    for (const JsonValue& item : text["layers"].items()) {
        if (!readJson(item, out.layers.emplace())) return fail(error, String::format("layer %u has a value of the wrong kind", out.layers.size()));
    }
    if (out.layers.size() > SplatMap::kMaxLayers) return fail(error, "too many layers");
    for (const JsonValue& item : text["plants"].items()) {
        TerrainPlant& plant = out.plants.emplace();
        if (!readJson(item, plant)) return fail(error, String::format("plant %u has a value of the wrong kind", out.plants.size()));
    }
    if (out.plants.size() > TerrainData::kMaxPlants) return fail(error, "too many plants");
    const f32 step = max(out.field.spacing() * 0.5f, 0.25f);
    f32 steps = 0.0f;
    for (const JsonValue& item : text["paths"].items()) {
        TerrainPath& path = out.paths.emplace();
        bool ok = readJson(item, path);
        for (const JsonValue& point : item["points"].items()) {
            Vec3& p = path.points.emplace();
            ok = ok && readJson(point, p);
            if (path.points.size() > 1) steps += distance(p, path.points[path.points.size() - 2]) / step;
        }
        if (!ok) return fail(error, String::format("path %u has a value of the wrong kind", out.paths.size()));
        path.width = clamp(path.width, 0.0f, 500.0f);
        path.side = clamp(path.side, 0.0f, 500.0f);
        if (path.points.size() > TerrainData::kMaxPathPoints) return fail(error, "a path has too many points");
    }
    if (out.paths.size() > TerrainData::kMaxPaths || !(steps < 1e6f)) return fail(error, "too many paths, or too long ones");
    return true;
}

void writeDetails(JsonWriter& writer, const TerrainData& terrain, Span<const String> growth) {
    if (!terrain.layers.empty()) {
        writer.key("layers").beginArray();
        for (const MaterialLayer& layer : terrain.layers) writeJsonChanges(writer, layer);
        writer.endArray();
    }
    if (!terrain.plants.empty()) {
        writer.key("plants").beginArray();
        for (u32 i = 0; i < terrain.plants.size(); ++i) {
            writer.beginObject();
            writeJsonMembers(writer, terrain.plants[i]);
            if (i < growth.size() && !growth[i].empty()) writer.key("growth").string(growth[i].view());
            writer.endObject();
        }
        writer.endArray();
    }
    if (terrain.paths.empty()) return;
    writer.key("paths").beginArray();
    for (const TerrainPath& path : terrain.paths) {
        writer.beginObject();
        writeJsonMembers(writer, path);
        writer.key("points").beginArray();
        for (const Vec3& p : path.points) writeJsonChanges(writer, p);
        writer.endArray();
        writer.endObject();
    }
    writer.endArray();
}

// A picture with a value for each sample or square
bool readPicture(StringView path, FileLoader load, u32 width, u32 height, asset::Image& image, String* error) {
    Array<u8> data;
    if (!load(path, data)) return fail(error, String::format("'%.*s' cannot be read", static_cast<int>(path.size()), path.data()));
    if (!asset::decodeImage(data.span(), image, error)) return false;
    if (image.width == width && image.height == height) return true;
    asset::Image scaled;
    asset::convertImage(image, 4);
    asset::resizeImage(image, width, height, false, scaled);
    image = move(scaled);
    return true;
}

} // namespace

void writeTerrainText(JsonWriter& writer, const TerrainData& terrain, const TerrainFiles& files) {
    if (files.heights.empty()) writer.key("samples").integer(terrain.field.columns());
    else writer.key("heights").string(files.heights);
    writer.key("lowest").number(terrain.lowest);
    writer.key("highest").number(terrain.highest);
    writer.key("spacing").number(terrain.field.spacing());
    const Vec2 extent = terrain.field.extent();
    if (const Vec3 origin = terrain.field.origin(); length(origin - Vec3{-extent.x * 0.5f, 0.0f, -extent.y * 0.5f}) > 0.0f) {
        writer.key("origin");
        writeJsonChanges(writer, origin);
    }
    if (terrain.field.columns() != terrain.field.rows()) { // raw heights do not know
        writer.key("columns").integer(terrain.field.columns());
        writer.key("rows").integer(terrain.field.rows());
    }
    if (!files.weights.empty()) writer.key("weights").string(files.weights);
    if (!files.holes.empty()) writer.key("holes").string(files.holes);
    writeDetails(writer, terrain, files.growth);
}

bool readTerrainText(const JsonValue& text, FileLoader load, TerrainData& out, String* error) {
    out = TerrainData{};
    const StringView heights = text["heights"].asString();
    const i64 samples = text["samples"].asInt();
    const bool flat = heights.empty() && samples > 0;
    if (!flat && assetReference(text["heights"]).empty()) return fail(error, "\"heights\" must be the path of a file: \"@Terrain/Island.png\"");
    Array<u8> data;
    if (!flat && !load(heights, data)) return fail(error, String::format("'%.*s' cannot be read", static_cast<int>(heights.size()), heights.data()));
    const HeightmapFormat format = heights.endsWith(".r16") ? HeightmapFormat::Raw16 : heights.endsWith(".r32") ? HeightmapFormat::Raw32 : heights.endsWith(".pgm") ? HeightmapFormat::Pgm : HeightmapFormat::Png;
    const f32 spacing = static_cast<f32>(text["spacing"].asNumber(1.0));
    out.lowest = static_cast<f32>(text["lowest"].asNumber(0.0));
    out.highest = static_cast<f32>(text["highest"].asNumber(100.0));
    if (!(spacing > 0.0f) || !(out.highest > out.lowest)) return fail(error, "\"spacing\" must be above 0, and \"highest\" above \"lowest\"");
    const u32 columns = static_cast<u32>(clamp<i64>(text["columns"].asInt(), 0, 65536)), rows = static_cast<u32>(clamp<i64>(text["rows"].asInt(), 0, 65536));
    if (flat) {
        if (samples < 2 || samples > 8193) return fail(error, "\"samples\" must be from 2 to 8193");
        out.field.resize(static_cast<u32>(samples), static_cast<u32>(samples), spacing);
        out.field.fill(clamp(0.0f, out.lowest, out.highest));
    } else if (!importHeightmap(data.span(), format, {out.lowest, out.highest}, spacing, out.field, error, columns, rows)) return false;
    const Vec2 range = out.field.range();
    out.lowest = min(out.lowest, range.x);
    out.highest = max(out.highest, range.y);
    const Vec2 extent = out.field.extent();
    Vec3 origin{-extent.x * 0.5f, 0.0f, -extent.y * 0.5f};
    if (const JsonValue* given = text.find("origin"); given && !readJson(*given, origin)) return fail(error, "\"origin\" must be three numbers");
    out.field.setOrigin(origin);
    out.field.clearDirty();

    if (!readDetails(text, out, error)) return false;
    const u32 across = out.field.columns(), down = out.field.rows();
    asset::Image image;
    if (const StringView holes = text["holes"].asString(); !holes.empty()) {
        if (!readPicture(holes, load, across - 1, down - 1, image, error)) return false;
        for (u32 z = 0; z < down - 1; ++z) {
            for (u32 x = 0; x < across - 1; ++x) {
                if (image.sample(x, z, 0) > 0.5f) out.field.setHole(x, z, true);
            }
        }
        out.field.clearDirty();
    }
    for (u32 i = 0; i < out.plants.size(); ++i) {
        const StringView growth = text["plants"][i]["growth"].asString();
        if (growth.empty()) continue;
        if (!readPicture(growth, load, across, down, image, error)) return false;
        Array<u8>& grows = out.plants[i].growth;
        grows.resize(across * down);
        for (u32 s = 0; s < grows.size(); ++s) grows[s] = static_cast<u8>(clamp(image.sample(s % across, s / across, 0), 0.0f, 1.0f) * 255.0f + 0.5f);
    }
    const StringView weights = text["weights"].asString();
    if (weights.empty()) return true;
    out.painted = true;
    if (!readPicture(weights, load, across, down, image, error)) return false;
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

bool loadTerrain(Span<const u8> file, FileLoader load, TerrainData& out, String* error) {
    out = TerrainData{};
    if (isAssetText(file)) {
        JsonDocument text;
        if (!parseAssetText(file, text, error) || !readTerrainText(text.root(), load, out, error)) return false;
        if (const Rect laid = layPaths(out); !laid.empty()) { // rivers can be below all else
            const Vec2 range = out.field.range(laid);
            out.lowest = min(out.lowest, range.x);
            out.highest = max(out.highest, range.y);
        }
        out.field.clearDirty();
        return true;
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
    // Everything about layers, plants and paths, and which plants are painted
    JsonDocument details;
    if (!details.parse(in.readString())) return fail(error, "damaged");
    if (!details.root()["layers"].items().empty() || !details.root()["plants"].items().empty() || !details.root()["paths"].items().empty()) {
        if (!readDetails(details.root(), out, error)) return false;
        out.painted = details.root()["painted"].asBool();
        for (TerrainPlant& plant : out.plants) {
            if (!in.read<u8>()) continue;
            plant.growth.resize(static_cast<u32>(samples));
            if (!readNumbers(in, plant.growth.size(), [&](u32 i, u32 v) { plant.growth[i] = static_cast<u8>(v); })) return fail(error, "damaged");
        }
        markPaths(out);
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
    String details;
    JsonWriter writer(details);
    writer.beginObject();
    if (terrain.painted) writer.key("painted").boolean(true);
    writeDetails(writer, terrain, {});
    writer.endObject();
    out.writeString(details.view());
    for (const TerrainPlant& plant : terrain.plants) {
        const bool painted = plant.growth.size() == columns * rows;
        out.write(static_cast<u8>(painted));
        if (painted) writeNumbers(out, columns * rows, [&](u32 i) { return static_cast<u32>(plant.growth[i]); });
    }
    writeVersionedFile(kTerrainFile, out.bytes(), file);
}

} // namespace nt::terrain
