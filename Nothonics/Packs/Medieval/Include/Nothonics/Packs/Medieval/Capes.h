#pragma once

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Characters/Cape.h>

// Capes and cloaks: how they are cut, what is painted on them, and the collars and chains that hold them.
namespace nt::packs::medieval {

enum class Hem : u32 { Straight, Round, Scallops, Points, Tails, Tattered };
enum class Collar : u32 { None, Rolled, Fur };

struct CapeStyle {
    const char* name;
    characters::CapeCut cut;
    Hem hem = Hem::Round;
    Collar collar = Collar::Rolled;
    bool chain = true; // from shoulder to shoulder; otherwise only clasps
};
Span<const CapeStyle> capeStyles();

enum class Motif : u32 { Plain, Bordered, Halves, Sun, Eagle, Stars, Flames, Scales, Tartan, Dusk, Picture };

// Colors are sRGB.
struct CapeDesign {
    const char* name;
    Motif motif = Motif::Plain;
    u32 cloth = 0x8C1D24, second = 0xD8A640; // the ground and what is on it
    u32 trim = 0xC79A3A;                     // of the edge; 0: none
    u32 lining = 0x2A2A30;
};
Span<const CapeDesign> capeDesigns(); // all but Picture, which needs one

// The cloth laid flat, `size` pixels high; what is cut away is transparent. picture: for Motif::Picture, RGB or RGBA, as large
// as fits on the back.
asset::Image paintCape(const CapeStyle& style, const CapeDesign& design, u32 size = 768, const asset::Image* picture = nullptr);
asset::Image paintLining(const CapeStyle& style, const CapeDesign& design, u32 size = 256);

// The wool roll or the fur around the neck, along the line where a cape is fastened, and the clasps with their chain.
void buildCollar(Collar collar, Span<const Vec3> line, geometry::Mesh& mesh);
void buildClasps(Span<const Vec3> line, bool chain, Span<const physics::RoundedCone> body, geometry::Mesh& mesh);

// A whole one, on somebody's shoulders. Not to be moved in memory; goes before the wearer does.
class WornCape {
public:
    ~WornCape() { takeOff(); }
    void putOn(runtime::Engine& engine, characters::Person& wearer, const CapeStyle& style, const CapeDesign& design, const asset::Image* picture = nullptr);
    // Another design on the same cape, while it goes on moving.
    void paint(const CapeDesign& design, const asset::Image* picture = nullptr);
    void takeOff();
    bool worn() const { return cape.exists(); }

    characters::Cape cape;

private:
    runtime::Engine* m_engine = nullptr;
    CapeStyle m_style;
    render::MaterialId m_outside = render::kInvalidId, m_inside = render::kInvalidId, m_wool = render::kInvalidId, m_gold = render::kInvalidId;
    render::TextureId m_pictures[2] = {render::kNoTexture, render::kNoTexture};
    render::MeshId m_meshes[2] = {render::kInvalidMesh, render::kInvalidMesh};
    ecs::Entity m_parts[2];
};

} // namespace nt::packs::medieval
