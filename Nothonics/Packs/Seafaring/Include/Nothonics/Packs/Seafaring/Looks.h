#pragma once

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Packs/Basics/Emblems.h>

// What ships can look like. Each list is for a player to choose from; a ShipLook has a place in every one of them. Colors are
// sRGB.
namespace nt::packs::seafaring {

struct WoodKind {
    const char* name;
    u32 hull, bottom, deck, timber, dark; // bottom: below the water; dark: rails and wales
    u32 patch;                            // new boards, that can be told from the old ones
};

// What is painted along the guns
enum class Stripe : u32 { Plain, Edged, Scrolls, Flames, Diamonds, Waves, Teeth, Checkers };
struct SidePaint {
    const char* name;
    Stripe pattern = Stripe::Plain;
    u32 ground = 0x7C211B, second = 0xD9A53A;
    u32 metal = 0xD9A53A; // of rails, windows and carvings
};

enum class Weave : u32 { Plain, Stripes, Bands, Halves, Cross, Chevrons };
struct SailDesign {
    const char* name;
    Weave pattern = Weave::Plain;
    u32 cloth = 0xFFF6E2, second = 0xA8322B;
    basics::Emblem emblem = basics::Emblem::None;
    u32 ink = 0x2B2A2E;
};

struct CannonFinish {
    const char* name;
    u32 barrel = 0x2B2D31;
    f32 roughness = 0.42f, metallic = 0.85f;
    u32 rings = 0xD9A53A;   // the ornaments
    u32 carriage = 0xA9773F; // 0: of the ship's timber
};

enum class Figure : u32 { Eagle, Dragon, Lion, Horse, Serpent, Swan, Skull, SeaKing, Spirit, None };
struct FigureFinish {
    const char* name;
    u32 color;
    f32 roughness, metallic;
};

Span<const WoodKind> woodKinds();
Span<const SidePaint> sidePaints();
Span<const SailDesign> sailDesigns();
Span<const SailDesign> flagDesigns();
Span<const CannonFinish> cannonFinishes();
Span<const FigureFinish> figureFinishes();
Span<const char* const> figureNames(); // by Figure

struct ShipLook { // numbers in those lists
    u32 wood = 0, paint = 0, sails = 0, flag = 0, cannons = 0, figure = 0, finish = 0;
    bool operator==(const ShipLook&) const = default;
};
ShipLook pirateLook();
ShipLook navyLook();
ShipLook randomLook(u32 seed);
enum class ShipKind : u8;
ShipLook vesselLook(ShipKind kind, u32 seed); // what suits one of that kind; of the great ship any of all

// The paint along the guns, over boards: `kStripeLength` meters by `kStripeHeight`, repeats along the ship. Row 0 is at the bottom.
inline constexpr f32 kStripeLength = 4.0f, kStripeHeight = 1.05f;
asset::Image paintStripe(const SidePaint& paint, const asset::Image& boards, u32 width = 1024);
// A sail or a flag, over sailcloth. aspect: how wide it is, compared with its height; whole: with the emblem.
asset::Image paintSail(const SailDesign& design, const asset::Image& canvas, u32 width, u32 height, f32 aspect, bool whole);

// At the bow, around the place where it is fixed: -z is ahead, and it is about 1.3 m high. Empty for None.
geometry::Mesh sculptFigure(Figure figure);

} // namespace nt::packs::seafaring
