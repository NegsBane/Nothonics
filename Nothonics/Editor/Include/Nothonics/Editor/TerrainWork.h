#pragma once

// Land that is being edited, with undo: made from noise, worn down by water, sculpted and painted with brushes, with plants,
// roads and rivers. It needs no window.
//
// What one sculpts is the land without its roads and rivers. `ground` is what the game gets, with them laid; it follows after
// each change.

#include <Nothonics/Editor/History.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Terrain/Generation.h>
#include <Nothonics/Terrain/HeightmapIO.h>

namespace nt::editor {

// How land is made before anyone sculpts it. It is kept in the file, so that one can go on with it later.
struct TerrainRecipe {
    Array<terrain::NoiseLayer> layers;
    bool island = false;    // falls into the sea on all sides
    f32 islandSize = 0.55f; // the share of the land, from its middle, that stays as it is
    f32 shore = 0.35f;      // the share over which it falls
    f32 sea = -6.0f;        // meters, of the ground around
    bool rain = false;
    f32 rainfall = 1.0f; // drops for each sample
    terrain::HydraulicErosion water; // (without its number of droplets)
    bool slides = false;
    terrain::ThermalErosion loose;

    bool empty() const { return layers.empty() && !island && !rain && !slides; }
};
void makeLand(terrain::Heightfield& field, const TerrainRecipe& recipe);

struct LandPreset {
    const char* name;
    TerrainRecipe (*make)(f32 size); // of land with sides this long, in meters
};
Span<const LandPreset> landPresets();

// A picture with some bytes for each sample, in squares that many states share.
class TilePlane {
public:
    static constexpr u32 kTile = 64;
    TilePlane() = default;
    TilePlane(const TilePlane& other);
    TilePlane(TilePlane&& other) noexcept;
    TilePlane& operator=(TilePlane other) noexcept;
    ~TilePlane();

    // Squares that are the same as in `before` are shared with it. Outside of `only` they are, if `before` has the same size:
    // nothing at all has changed if that is empty. Returns the bytes added.
    u64 take(const void* data, u32 columns, u32 rows, u32 size, const TilePlane* before = nullptr, terrain::Rect only = {});
    // Writes the squares that are others than in `there`; those within `only`, if given, in any case. Returns where.
    terrain::Rect give(void* data, const TilePlane* there, terrain::Rect only = {}) const;
    bool fits(const TilePlane& other) const { return m_columns == other.m_columns && m_rows == other.m_rows && m_size == other.m_size; }
    bool same(const TilePlane& other) const; // the very same squares
    bool empty() const { return m_tiles.empty(); }

private:
    struct Tile {
        u32 uses = 1;
        Array<u8> bytes;
    };
    terrain::Rect rectOf(u32 tile) const;
    u32 m_columns = 0, m_rows = 0, m_size = 0;
    Array<Tile*> m_tiles;
};

struct TerrainState {
    terrain::TerrainData look; // without anything that is there for each sample
    TerrainRecipe recipe;
    u32 columns = 0, rows = 0;
    f32 spacing = 1.0f;
    Vec3 origin;
    TilePlane heights, holes, weights;
    Array<TilePlane> growth;
    u64 added = 0;
    u64 bytes() const { return added + 4096; }
};

enum class TerrainTool : u8 { Raise, Smooth, Flatten, Noise, Weather, Stamp, Hole, Paint, Grow };
enum class StampShape : u8 { Hill, Crater, Mesa, Ridge, Picture };

struct TerrainBrush {
    TerrainTool tool = TerrainTool::Raise;
    f32 radius = 12.0f;   // meters
    f32 strength = 0.4f;  // 0 to 1: how fast
    terrain::Falloff falloff = terrain::Falloff::Smooth;
    f32 noiseSize = 10.0f; // meters
    f32 steepest = 32.0f;  // degrees: Weather lets steeper ground slide
    bool flattenHere = true; // to the height where the stroke begins
    f32 flattenTo = 0.0f;
    StampShape stamp = StampShape::Hill;
    f32 stampHeight = 10.0f; // meters
    f32 stampTurn = 0.0f;    // degrees
    terrain::StampBlend blend = terrain::StampBlend::Add;
    u32 layer = 0; // Paint
    u32 plant = 0; // Grow
};

class TerrainWork {
public:
    static constexpr u32 kMostLayers = 4;     // that can be drawn, and painted
    static constexpr u32 kSmallest = 33, kLargest = 4097; // samples a side

    TerrainWork() = default;
    ~TerrainWork();
    TerrainWork(const TerrainWork&) = delete;
    TerrainWork& operator=(const TerrainWork&) = delete;

    // --- Files. Paths are from `folder`, that of the assets. What is there for each sample is in files beside the text, whose
    // names begin with "_": the cooker packs them into the terrain. ---
    bool read(Span<const u8> file, StringView path, StringView folder, String* error = nullptr);
    void write(Array<u8>& file) const;       // the text
    bool writeOthers(String* error = nullptr); // before it: the files that have changed
    String assetOf(StringView reference) const; // the path of "@Textures/Grass.png", or of one beside this file

    // --- What is there ---
    const terrain::TerrainData& land() const { return m_base; } // as sculpted
    runtime::GroundAsset ground;                                // with roads and rivers; its handles are the caller's
    const TerrainRecipe& recipe() const { return working() && !m_wears ? m_wanted : m_recipe; } // what it is, or soon will be
    f32 size() const { return m_base.field.extent().x; }
    // Go up when these change
    u32 lookVersion() const { return m_lookVersion; }     // layers, heights that are possible, samples
    u32 detailVersion() const { return m_detailVersion; } // what stands on the ground, or the ground below it
    String message; // for the user; to be taken

    History<TerrainState>& history() { return m_history; }
    const History<TerrainState>& history() const { return m_history; }
    void undo();
    void redo();

    // --- The land as a whole. Each is a step to undo. ---
    // Sides with `samples` and of `size` meters. Without `stretch` the middle stays, and land is cut off or added around it.
    void resize(u32 samples, f32 size, bool stretch);
    void setHeights(f32 lowest, f32 highest); // that are possible
    // The land keeps its size, and gets the samples that suit the picture.
    bool importHeights(Span<const u8> file, StringView name, f32 lowest, f32 highest, String* error = nullptr);
    bool exportHeights(terrain::HeightmapFormat format, bool withPaths, Array<u8>& file) const; // from lowest to highest
    // In the background: update() takes over what is ready. `keep` what was sculpted.
    void make(const TerrainRecipe& recipe, bool keep = true);
    void wear(const TerrainRecipe& how); // the land as it is, by `rain` and `slides`
    bool working() const; // on something
    void update();
    void finish(); // waits for it

    // --- Layers, plants and paths. The same `merge` one after the other is one step. ---
    void addLayer(terrain::MaterialLayer layer);
    void setLayer(u32 index, const terrain::MaterialLayer& layer, u64 merge = 0);
    void removeLayer(u32 index);
    void paintByRules(); // forgets what was painted
    void addPlant(terrain::TerrainPlant plant);
    void setPlant(u32 index, const terrain::TerrainPlant& plant, u64 merge = 0); // without its growth
    void removePlant(u32 index);
    void growEverywhere(u32 plant); // by its rules
    void growNowhere(u32 plant);    // until it is painted
    static terrain::TerrainPlant settingsOf(const terrain::TerrainPlant& plant); // without its growth
    void addPath(terrain::TerrainPath path);
    void setPath(u32 index, const terrain::TerrainPath& path, StringView label, u64 merge = 0);
    void removePath(u32 index);

    // --- Brushes. A stroke is one step. ---
    // False: message says why. `other`: the opposite, such as lower instead of raise
    bool beginStroke(const TerrainBrush& brush, Vec2 at, bool other);
    void stroke(Vec2 to, f32 seconds);
    void endStroke();
    void cancelStroke();
    bool stroking() const { return m_stroking; }
    void setStampPicture(Array<f32> values, u32 width, u32 height); // 0 to 1
    bool hasStampPicture() const { return !m_picture.empty(); }

    bool raycast(const Ray& ray, Vec3& hit) const; // of `ground`

private:
    struct Job;
    struct Files {
        String heights, weights, holes;
        Array<String> growth;
        TilePlane heightsIn, weightsIn, holesIn; // what those files hold
        Array<TilePlane> growthIn;
        f32 lowest = 0.0f, highest = 0.0f; // that the picture of the heights is for
    };
    terrain::Rect all() const { return {0, 0, m_base.field.columns(), m_base.field.rows()}; }
    void takePlanes(TerrainState& state, const TerrainState* before);
    void commit(StringView label, u64 merge = 0);
    void restore(const TerrainState* from);
    // What was changed there
    enum : u32 { kHeights = 1, kWeights = 2, kGrowth = 4, kPaths = 8 };
    void lay(terrain::Rect changed, u32 what = kHeights | kWeights | kGrowth | kPaths);
    void startOver(); // `ground` anew from the base
    void widen();     // so that all heights are possible
    void changeSize(u32 samples, f32 size, bool stretch);
    void startJob();
    void dropJob(); // what it makes is not wanted anymore
    void dab(Vec2 at, f32 seconds);
    void stampAt(Vec2 at);
    String nameOf(StringView kind, StringView ending) const;
    bool isFlat() const;
    void nameFiles(Files& files, bool write, bool& ok) const;

    terrain::TerrainData m_base;
    TerrainRecipe m_recipe, m_wanted;
    History<TerrainState> m_history;
    Array<terrain::Rect> m_laid; // squares with paths, in `ground`
    bool m_weightsNew = false;
    u32 m_frames = 0;
    u32 m_lookVersion = 0, m_detailVersion = 0;
    // What has changed since the last step
    terrain::Rect m_heightsTouched, m_holesTouched, m_weightsTouched, m_growthTouched;

    Job* m_job = nullptr;
    bool m_waits = false, m_keep = true, m_wears = false; // m_waits: m_wanted is to be made after the job

    TerrainBrush m_brush;
    bool m_stroking = false, m_other = false;
    Vec2 m_at;
    f32 m_owed = 0.0f;
    Array<f32> m_picture, m_stamp;
    u32 m_pictureWidth = 0, m_pictureHeight = 0;

    String m_path, m_folder;
    Files m_files;
};

} // namespace nt::editor
