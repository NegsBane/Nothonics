#pragma once

#include <Nothonics/Packs/Models/Wardrobe.h>

#include "Making.h"
#include "SkinPaint.h"

// The skin of people with a configuration: its materials (Shaders/PersonSkin.slang, PersonEye.slang) and the pictures that are
// painted for them. For others who make parts of a body:
//
//   skin::paintStrokes(making, {.area = skin::Strokes::Area::Beard, .density = 0.6f, .color = 0x3A2414});   // stubble; before finish()
//   grown.materials.push(skin::body(making));      // something that is made of the same skin or scales: a tail, a stump
//   const Vec3 tone = skin::toneOf(making.traits); // the color of the skin after all that was chosen, linear
//
// What is made of that skin has its texture coordinates in meters, with y down the limb, and none of the second set, or (0.002, 0.002)
// there: no mark is painted on it.
namespace nt::packs::models::skin {

Vec3 toneOf(const custom::Traits& traits); // linear; of a cinderscale the skin between the scales
void paintStrokes(const Making& making, const Strokes& strokes);
render::MaterialId body(const Making& making);

// What the configuration says, as painters want it
void planOf(const custom::Traits& traits, const Designs* designs, const Marks& face, Plan& plan);
void planOf(const custom::Traits& traits, ScalePlan& plan);
Marks marksOf(const Making& making, StringView head, u32 version);
// A data URL with a picture in it, made smaller if it is larger than 128 by 128. False: there is none
bool pictureIn(StringView url, asset::Image& image);
// What a vertex is multiplied with: cheeks that blush, a nose that the sun has burned
Vec3 complexion(const custom::Traits& traits, Vec3 place, Vec3 normal, Region region);

// All pictures and materials of all people: one for each Wardrobe
class Studio {
public:
    explicit Studio(runtime::Engine& engine);
    ~Studio();
    // Pictures that are ready are shown, and what nobody wears anymore goes
    void update(bool tailored); // tailored: somebody is being dressed in this frame, which takes its time, too
    void release(const characters::PersonKit* kit);
    void extend(StringView json); // designs of a game: Designs::add()

    struct Use {
        u32 pictures, painting; // so many there are, and so many are being painted
        u64 bytes;              // of graphics memory
        f64 seconds;            // the last one took so long to paint, on whichever thread
    };
    Use use() const;

private:
    friend class Sitting;
    friend void lay(const Making& making, const Part& part, FunctionRef<StringView(u32)> named, geometry::Mesh& mesh);
    friend void finish(const Making& making);
    friend bool prepare(const Making& making, StringView kind, u32 version, const runtime::Model& model);
    friend render::MaterialId material(const Making& making, const Part& part, StringView named);
    static constexpr f64 kPaintingTime = 0.0022, kRest = 0.35; // seconds: of each frame; and after which a change is there to stay
    struct Picture;
    struct Worn;
    struct Known;
    const Layout& layout(u64 key, const geometry::Mesh& mesh, Span<const Stuff> stuff, bool head, const Evened* evened);
    const Evened* evened(const Part& part) const;
    u32 picture(u64 key, Sheet sheet, u32 size, const Plan* plan, const ScalePlan* scales, Span<const Layout* const> parts);
    void drop(u32 picture);
    void give(Worn& worn);
    bool busy(const Worn& worn) const; // something is being painted for them
    Worn& worn(const characters::PersonKit* kit);
    void show(Worn& worn);

    runtime::Engine& m_engine;
    Designs m_designs;
    asset::AssetHandle<CatalogText> m_shapes;
    bool m_drawable = false; // the designs are there
    Array<String> m_additions;
    render::MaterialShaderId m_skin = render::kStandardShader, m_eye = render::kStandardShader;
    Array<UniquePtr<Known>> m_known; // layouts
    struct Whole {
        u64 body;
        Evened evened;
        Array<UniquePtr<Layout>> parts; // until it is done
        Array<Vec3> cloth;
        u32 covered = 0;
    };
    Array<UniquePtr<Whole>> m_wholes; // of each body that somebody has
    Array<UniquePtr<Picture>> m_pictures, m_leaving; // leaving: nobody wants them, and a thread is not done yet
    Array<UniquePtr<Worn>> m_worn;
    struct Gone {
        render::MaterialId material;
        render::TextureId texture;
        u32 frames;
    };
    Array<Gone> m_gone;
    f64 m_seconds = 0.0;
    u64 m_uses = 0;
};

// One person, from the first part to finish()
class Sitting {
public:
    Sitting(Studio& studio, const custom::Traits& traits, const characters::PersonKit* wearer = nullptr) : studio(studio), traits(traits), wearer(wearer) {}
    Studio& studio;
    const custom::Traits& traits;
    const characters::PersonKit* wearer; // whose skin it is: Making::kit is only there until all is sewn
    Array<const Layout*> body, head;
    Array<Strokes> strokes;
    Marks face;
    bool faced = false; // face is known
    Array<u32> hidden;  // triangles of the part that is made now which are well below underclothes
};

} // namespace nt::packs::models::skin
