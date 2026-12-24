#include <Nothonics/Packs/Places/Place.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Surfaces.h>
#include <Nothonics/Packs/Nature/Forest.h>
#include <Nothonics/Packs/Nature/Plants.h>

namespace nt::packs::places {

using namespace runtime;

namespace {
enum Paint : u8 { Wood, Dark, Stone, Iron, Gold, Red, Linen, Leaf, Bloom, Pond, Glow, Clay, Straw, Glass, Soil, Blue, Fire, Bone, Paints };
enum Form : u8 { Box, Can, Ball, Cone };
struct Piece {
    Form form;
    Paint paint;
    Vec3 at, size; // of the whole: boxes and balls; cans and cones: radius, height, radius at the top
    f32 turn = 0;  // about y
};
#define PIECES(name, ...) constexpr Piece name[] = {__VA_ARGS__}
PIECES(kTable, {Box, Wood, {0, 0.78f, 0}, {1.9f, 0.08f, 1.05f}}, {Box, Dark, {-0.8f, 0.37f, 0.38f}, {0.1f, 0.74f, 0.1f}}, {Box, Dark, {0.8f, 0.37f, 0.38f}, {0.1f, 0.74f, 0.1f}}, {Box, Dark, {-0.8f, 0.37f, -0.38f}, {0.1f, 0.74f, 0.1f}}, {Box, Dark, {0.8f, 0.37f, -0.38f}, {0.1f, 0.74f, 0.1f}}, {Can, Clay, {0.4f, 0.9f, 0.1f}, {0.07f, 0.16f, 0.09f}});
PIECES(kCounter, {Box, Dark, {0, 0.5f, 0}, {2.9f, 1.0f, 0.6f}}, {Box, Wood, {0, 1.03f, 0}, {3.0f, 0.07f, 0.8f}}, {Can, Clay, {-0.8f, 1.17f, 0}, {0.09f, 0.22f, 0.07f}}, {Can, Iron, {0.6f, 1.12f, 0.1f}, {0.06f, 0.12f, 0.06f}});
PIECES(kBed, {Box, Dark, {0, 0.24f, 0}, {1.3f, 0.3f, 2.1f}}, {Box, Linen, {0, 0.45f, 0.05f}, {1.2f, 0.16f, 1.95f}}, {Box, Red, {0, 0.5f, 0.35f}, {1.26f, 0.14f, 1.3f}}, {Ball, Linen, {0, 0.58f, -0.72f}, {0.8f, 0.2f, 0.4f}}, {Box, Dark, {0, 0.6f, -1.05f}, {1.3f, 1.1f, 0.08f}});
PIECES(kHearth, {Box, Stone, {0, 0.18f, 0}, {2.2f, 0.36f, 1.3f}}, {Box, Stone, {-0.95f, 0.8f, 0}, {0.35f, 1.3f, 1.2f}}, {Box, Stone, {0.95f, 0.8f, 0}, {0.35f, 1.3f, 1.2f}}, {Box, Stone, {0, 1.65f, 0}, {2.3f, 0.4f, 1.35f}}, {Box, Stone, {0, 2.6f, -0.1f}, {1.1f, 1.5f, 0.9f}}, {Can, Dark, {0.1f, 0.46f, 0}, {0.09f, 0.8f, 0.09f}, 0.4f}, {Ball, Fire, {0, 0.52f, 0}, {0.9f, 0.4f, 0.6f}});
PIECES(kMachine, {Box, Iron, {0, 0.6f, 0}, {1.6f, 1.2f, 1.2f}}, {Can, Iron, {0.3f, 1.7f, 0}, {0.25f, 1.2f, 0.2f}}, {Can, Gold, {-0.5f, 1.4f, 0}, {0.3f, 0.35f, 0.3f}}, {Box, Dark, {0, 0.1f, 0}, {1.9f, 0.2f, 1.5f}});
PIECES(kAltar, {Box, Stone, {0, 0.1f, 0}, {2.4f, 0.2f, 1.5f}}, {Box, Stone, {0, 0.6f, 0}, {1.7f, 0.9f, 0.85f}}, {Box, Red, {0, 1.07f, 0}, {0.7f, 0.05f, 0.95f}}, {Box, Stone, {0, 1.03f, 0}, {2.0f, 0.1f, 1.05f}}, {Can, Gold, {-0.75f, 1.25f, 0}, {0.05f, 0.35f, 0.03f}}, {Ball, Glow, {-0.75f, 1.46f, 0}, {0.07f, 0.12f, 0.07f}}, {Can, Gold, {0.75f, 1.25f, 0}, {0.05f, 0.35f, 0.03f}}, {Ball, Glow, {0.75f, 1.46f, 0}, {0.07f, 0.12f, 0.07f}});
PIECES(kBench, {Box, Wood, {0, 0.45f, 0}, {2.0f, 0.08f, 0.45f}}, {Box, Dark, {-0.8f, 0.22f, 0}, {0.1f, 0.44f, 0.4f}}, {Box, Dark, {0.8f, 0.22f, 0}, {0.1f, 0.44f, 0.4f}});
PIECES(kStatue, {Box, Stone, {0, 0.3f, 0}, {1.1f, 0.6f, 1.1f}}, {Can, Stone, {0, 1.2f, 0}, {0.34f, 1.2f, 0.26f}}, {Ball, Stone, {0, 1.95f, 0}, {0.72f, 0.5f, 0.42f}}, {Ball, Stone, {0, 2.36f, 0}, {0.27f, 0.34f, 0.28f}}, {Can, Stone, {0.42f, 1.55f, -0.12f}, {0.08f, 0.8f, 0.09f}}, {Can, Stone, {-0.42f, 1.55f, 0}, {0.08f, 0.8f, 0.09f}}, {Box, Stone, {0.42f, 1.3f, -0.3f}, {0.07f, 1.5f, 0.03f}});
PIECES(kGrave, {Box, Stone, {0, 0.45f, -0.7f}, {0.75f, 0.9f, 0.16f}}, {Can, Stone, {0, 0.9f, -0.7f}, {0.1f, 0.2f, 0.1f}}, {Ball, Soil, {0, 0.03f, 0.2f}, {0.9f, 0.3f, 1.8f}});
PIECES(kSign, {Can, Dark, {-0.55f, 0.8f, 0}, {0.06f, 1.6f, 0.05f}}, {Can, Dark, {0.55f, 0.8f, 0}, {0.06f, 1.6f, 0.05f}}, {Box, Wood, {0, 1.25f, 0}, {1.4f, 0.75f, 0.07f}}, {Box, Linen, {-0.25f, 1.3f, 0.045f}, {0.35f, 0.42f, 0.01f}}, {Box, Linen, {0.28f, 1.22f, 0.045f}, {0.3f, 0.35f, 0.01f}});
PIECES(kTent, {Cone, Linen, {0, 1.0f, 0}, {1.45f, 2.0f, 0.04f}}, {Can, Dark, {0, 1.1f, 0}, {0.035f, 2.4f, 0.03f}}, {Box, Dark, {0, 0.55f, 1.0f}, {0.5f, 1.1f, 0.06f}});
PIECES(kCampfire, {Can, Dark, {0, 0.12f, 0}, {0.07f, 0.9f, 0.06f}, 0.3f}, {Ball, Stone, {0.55f, 0.08f, 0}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {-0.55f, 0.08f, 0}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {0, 0.08f, 0.55f}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {0, 0.08f, -0.55f}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {0.4f, 0.08f, 0.4f}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {-0.4f, 0.08f, 0.4f}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {0.4f, 0.08f, -0.4f}, {0.3f, 0.24f, 0.3f}}, {Ball, Stone, {-0.4f, 0.08f, -0.4f}, {0.3f, 0.24f, 0.3f}}, {Ball, Fire, {0, 0.14f, 0}, {0.6f, 0.2f, 0.6f}});
PIECES(kBedroll, {Box, Blue, {0, 0.06f, 0}, {0.8f, 0.12f, 1.9f}}, {Ball, Linen, {0, 0.15f, -0.75f}, {0.6f, 0.2f, 0.35f}});
PIECES(kRack, {Box, Dark, {-1.0f, 0.75f, 0}, {0.1f, 1.5f, 0.6f}}, {Box, Dark, {1.0f, 0.75f, 0}, {0.1f, 1.5f, 0.6f}}, {Box, Wood, {0, 0.4f, 0}, {2.3f, 0.26f, 0.5f}}, {Box, Wood, {0, 0.95f, 0}, {2.2f, 0.26f, 0.5f}}, {Box, Wood, {0, 1.4f, 0}, {2.4f, 0.18f, 0.45f}});
PIECES(kBin, {Box, Dark, {0, 0.45f, 0}, {1.9f, 0.9f, 1.3f}}, {Ball, Stone, {-0.35f, 0.95f, 0}, {0.8f, 0.5f, 0.8f}}, {Ball, Stone, {0.4f, 0.92f, 0.1f}, {0.7f, 0.5f, 0.7f}}, {Ball, Gold, {0.05f, 1.1f, -0.1f}, {0.35f, 0.25f, 0.35f}});
PIECES(kGranary, {Can, Wood, {0, 1.2f, 0}, {1.2f, 2.0f, 1.2f}}, {Cone, Straw, {0, 2.75f, 0}, {1.45f, 1.1f, 0.05f}}, {Box, Dark, {0, 0.15f, 0}, {1.8f, 0.3f, 1.8f}});
PIECES(kWorkbench, {Box, Wood, {0, 0.85f, 0}, {2.2f, 0.12f, 0.9f}}, {Box, Dark, {-0.85f, 0.4f, 0}, {0.16f, 0.8f, 0.8f}}, {Box, Dark, {0.85f, 0.4f, 0}, {0.16f, 0.8f, 0.8f}}, {Box, Iron, {0.7f, 1.0f, 0.2f}, {0.2f, 0.2f, 0.3f}}, {Box, Iron, {-0.4f, 0.94f, 0.1f}, {0.45f, 0.05f, 0.1f}, 0.5f});
PIECES(kSawmill, {Box, Dark, {0, 0.45f, 0}, {2.6f, 0.9f, 1.1f}}, {Can, Wood, {0, 1.1f, 0.15f}, {0.2f, 0.4f, 0.2f}}, {Box, Iron, {0.2f, 1.2f, -0.1f}, {0.03f, 1.0f, 1.0f}}, {Box, Wood, {0, 0.95f, 0.3f}, {2.8f, 0.1f, 0.3f}});
PIECES(kForge, {Box, Stone, {-0.4f, 0.45f, 0}, {1.4f, 0.9f, 1.3f}}, {Ball, Fire, {-0.4f, 0.92f, 0}, {0.9f, 0.25f, 0.8f}}, {Box, Stone, {-0.4f, 2.1f, -0.35f}, {1.0f, 1.8f, 0.6f}}, {Can, Dark, {0.85f, 0.3f, 0.3f}, {0.25f, 0.6f, 0.25f}}, {Box, Iron, {0.85f, 0.72f, 0.3f}, {0.6f, 0.24f, 0.24f}}, {Cone, Iron, {1.2f, 0.74f, 0.3f}, {0.09f, 0.16f, 0.02f}});
PIECES(kKiln, {Ball, Clay, {0, 0.7f, 0}, {2.1f, 2.4f, 2.1f}}, {Can, Clay, {0, 2.0f, 0}, {0.28f, 0.9f, 0.24f}}, {Ball, Fire, {0, 0.5f, 0.95f}, {0.6f, 0.6f, 0.25f}});
PIECES(kLoom, {Box, Dark, {-0.8f, 0.95f, 0}, {0.12f, 1.9f, 0.12f}}, {Box, Dark, {0.8f, 0.95f, 0}, {0.12f, 1.9f, 0.12f}}, {Box, Dark, {0, 1.85f, 0}, {1.8f, 0.12f, 0.12f}}, {Box, Dark, {0, 0.35f, 0}, {1.8f, 0.12f, 0.12f}}, {Box, Red, {0, 1.0f, 0}, {1.4f, 1.2f, 0.02f}});
PIECES(kAlchemy, {Box, Dark, {0, 0.42f, 0}, {1.9f, 0.84f, 0.8f}}, {Box, Wood, {0, 0.88f, 0}, {2.1f, 0.08f, 1.0f}}, {Ball, Glow, {-0.5f, 1.06f, 0}, {0.26f, 0.26f, 0.26f}}, {Can, Glass, {-0.5f, 1.26f, 0}, {0.04f, 0.18f, 0.04f}}, {Can, Glass, {0.1f, 1.06f, 0.1f}, {0.08f, 0.28f, 0.05f}}, {Can, Bloom, {0.55f, 1.02f, 0}, {0.07f, 0.2f, 0.07f}});
PIECES(kQuarry, {Box, Stone, {-0.5f, 0.45f, 0.2f}, {1.3f, 0.9f, 1.1f}, 0.2f}, {Box, Stone, {0.6f, 0.35f, -0.4f}, {1.1f, 0.7f, 0.9f}, -0.3f}, {Box, Stone, {0.3f, 0.95f, 0.1f}, {0.9f, 0.5f, 0.8f}, 0.5f});
PIECES(kMine, {Box, Dark, {-0.9f, 1.1f, 0}, {0.25f, 2.2f, 0.25f}}, {Box, Dark, {0.9f, 1.1f, 0}, {0.25f, 2.2f, 0.25f}}, {Box, Dark, {0, 2.25f, 0}, {2.3f, 0.28f, 0.3f}}, {Ball, Stone, {0, 1.0f, -0.9f}, {3.0f, 3.2f, 1.6f}}, {Box, Iron, {0, 0.95f, -0.12f}, {1.5f, 1.9f, 0.05f}});
PIECES(kYard, {Can, Wood, {0, 0.25f, 0}, {0.25f, 0.5f, 0.25f}}, {Box, Wood, {0.7f, 0.3f, 0}, {0.5f, 0.6f, 2.2f}}, {Box, Wood, {-0.7f, 0.2f, 0}, {0.6f, 0.4f, 2.2f}});
PIECES(kClayPit, {Ball, Clay, {0, 0.05f, 0}, {2.6f, 0.5f, 2.4f}}, {Box, Dark, {0.8f, 0.6f, 0.4f}, {0.06f, 1.2f, 0.06f}, 0.3f});
PIECES(kWell, {Can, Stone, {0, 0.4f, 0}, {0.85f, 0.8f, 0.85f}}, {Can, Pond, {0, 0.78f, 0}, {0.68f, 0.06f, 0.68f}}, {Box, Dark, {-0.8f, 1.3f, 0}, {0.1f, 1.6f, 0.1f}}, {Box, Dark, {0.8f, 1.3f, 0}, {0.1f, 1.6f, 0.1f}}, {Can, Dark, {0, 1.75f, 0}, {0.05f, 0.2f, 0.05f}}, {Cone, Straw, {0, 2.4f, 0}, {1.25f, 0.7f, 0.05f}});
PIECES(kLantern, {Can, Dark, {0, 1.25f, 0}, {0.07f, 2.5f, 0.05f}}, {Box, Dark, {0.2f, 2.45f, 0}, {0.5f, 0.06f, 0.06f}}, {Box, Iron, {0.4f, 2.36f, 0}, {0.24f, 0.04f, 0.24f}}, {Box, Glow, {0.4f, 2.2f, 0}, {0.17f, 0.28f, 0.17f}});
PIECES(kGlowCrystal, {Cone, Glow, {0, 0.7f, 0}, {0.24f, 1.4f, 0.02f}}, {Cone, Glow, {0.3f, 0.4f, 0.15f}, {0.15f, 0.8f, 0.02f}}, {Cone, Glow, {-0.26f, 0.45f, -0.1f}, {0.16f, 0.9f, 0.02f}}, {Ball, Stone, {0, 0.05f, 0}, {1.2f, 0.3f, 1.1f}});
PIECES(kSupport, {Box, Dark, {-0.95f, 1.5f, 0}, {0.3f, 3.0f, 0.3f}}, {Box, Dark, {0.95f, 1.5f, 0}, {0.3f, 3.0f, 0.3f}}, {Box, Dark, {0, 3.1f, 0}, {2.6f, 0.3f, 0.35f}});
PIECES(kPump, {Can, Iron, {0, 0.6f, 0}, {0.13f, 1.2f, 0.11f}}, {Box, Iron, {0.25f, 0.95f, 0}, {0.4f, 0.09f, 0.09f}}, {Box, Iron, {-0.3f, 1.2f, 0}, {0.7f, 0.06f, 0.06f}}, {Box, Dark, {0.55f, 0.2f, 0}, {0.6f, 0.4f, 0.5f}});
PIECES(kVent, {Box, Dark, {0, 0.7f, 0}, {1.0f, 1.4f, 1.0f}}, {Box, Iron, {0, 1.42f, 0}, {1.1f, 0.06f, 1.1f}});
PIECES(kTower, {Box, Dark, {-1.3f, 1.6f, -1.3f}, {0.2f, 3.2f, 0.2f}}, {Box, Dark, {1.3f, 1.6f, -1.3f}, {0.2f, 3.2f, 0.2f}}, {Box, Dark, {-1.3f, 1.6f, 1.3f}, {0.2f, 3.2f, 0.2f}}, {Box, Dark, {1.3f, 1.6f, 1.3f}, {0.2f, 3.2f, 0.2f}}, {Box, Wood, {0, 3.2f, 0}, {2.9f, 0.14f, 2.9f}}, {Cone, Straw, {0, 5.2f, 0}, {2.2f, 1.3f, 0.05f}}, {Box, Wood, {0, 3.7f, 1.35f}, {2.9f, 0.8f, 0.08f}}, {Box, Wood, {0, 3.7f, -1.35f}, {2.9f, 0.8f, 0.08f}});
PIECES(kSpikes, {Box, Dark, {0, 0.012f, 0}, {2.3f, 0.02f, 2.3f}}, {Cone, Iron, {-0.7f, 0.2f, -0.7f}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {0, 0.2f, -0.7f}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {0.7f, 0.2f, -0.7f}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {-0.7f, 0.2f, 0}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {0, 0.2f, 0}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {0.7f, 0.2f, 0}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {-0.7f, 0.2f, 0.7f}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {0, 0.2f, 0.7f}, {0.07f, 0.4f, 0.005f}}, {Cone, Iron, {0.7f, 0.2f, 0.7f}, {0.07f, 0.4f, 0.005f}});
PIECES(kBell, {Box, Dark, {-0.6f, 1.1f, 0}, {0.12f, 2.2f, 0.12f}}, {Box, Dark, {0.6f, 1.1f, 0}, {0.12f, 2.2f, 0.12f}}, {Box, Dark, {0, 2.2f, 0}, {1.5f, 0.14f, 0.16f}}, {Cone, Gold, {0, 1.8f, 0}, {0.32f, 0.5f, 0.14f}});
PIECES(kFlag, {Can, Dark, {0, 1.5f, 0}, {0.05f, 3.0f, 0.04f}}, {Box, Red, {0.45f, 2.55f, 0}, {0.85f, 0.7f, 0.02f}}, {Ball, Gold, {0, 3.03f, 0}, {0.13f, 0.13f, 0.13f}});
PIECES(kWaystone, {Cone, Stone, {0, 1.1f, 0}, {0.45f, 2.2f, 0.24f}}, {Can, Stone, {0, 0.1f, 0}, {1.0f, 0.2f, 0.95f}}, {Ball, Glow, {0, 2.4f, 0}, {0.34f, 0.42f, 0.34f}}, {Can, Glow, {0, 0.215f, 0}, {0.72f, 0.03f, 0.72f}});
PIECES(kRail, {Box, Dark, {0, 0.03f, -1.0f}, {1.5f, 0.06f, 0.2f}}, {Box, Dark, {0, 0.03f, 0}, {1.5f, 0.06f, 0.2f}}, {Box, Dark, {0, 0.03f, 1.0f}, {1.5f, 0.06f, 0.2f}}, {Box, Iron, {-0.45f, 0.09f, 0}, {0.07f, 0.07f, 3.0f}}, {Box, Iron, {0.45f, 0.09f, 0}, {0.07f, 0.07f, 3.0f}});
PIECES(kShed, {Box, Wood, {0, 1.0f, -1.1f}, {2.7f, 2.0f, 0.12f}}, {Box, Wood, {-1.3f, 1.0f, 0}, {0.12f, 2.0f, 2.3f}}, {Box, Wood, {1.3f, 1.0f, 0}, {0.12f, 2.0f, 2.3f}}, {Box, Straw, {0, 2.15f, -0.1f}, {3.0f, 0.18f, 2.8f}}, {Ball, Straw, {0.4f, 0.2f, -0.4f}, {1.3f, 0.7f, 1.0f}});
PIECES(kPosts, {Can, Dark, {-1.35f, 0.3f, -1.35f}, {0.11f, 1.2f, 0.11f}}, {Can, Dark, {1.35f, 0.3f, 1.35f}, {0.11f, 1.2f, 0.11f}});
PIECES(kGrain, {Ball, Straw, {-0.8f, 0.45f, -0.8f}, {0.7f, 1.1f, 0.7f}}, {Ball, Straw, {0.1f, 0.45f, -0.7f}, {0.8f, 1.0f, 0.7f}}, {Ball, Straw, {0.9f, 0.45f, -0.8f}, {0.7f, 1.1f, 0.7f}}, {Ball, Straw, {-0.8f, 0.45f, 0.7f}, {0.8f, 1.0f, 0.7f}}, {Ball, Straw, {0.1f, 0.45f, 0.8f}, {0.7f, 1.1f, 0.7f}}, {Ball, Straw, {0.9f, 0.45f, 0.7f}, {0.8f, 1.0f, 0.7f}});
PIECES(kPlants, {Ball, Leaf, {-0.8f, 0.14f, -0.8f}, {0.5f, 0.4f, 0.5f}}, {Ball, Leaf, {0.1f, 0.14f, -0.8f}, {0.5f, 0.4f, 0.5f}}, {Ball, Leaf, {0.9f, 0.14f, -0.8f}, {0.5f, 0.4f, 0.5f}}, {Ball, Leaf, {-0.8f, 0.14f, 0.7f}, {0.5f, 0.4f, 0.5f}}, {Ball, Leaf, {0.1f, 0.14f, 0.7f}, {0.5f, 0.4f, 0.5f}}, {Ball, Leaf, {0.9f, 0.14f, 0.7f}, {0.5f, 0.4f, 0.5f}}, {Ball, Bloom, {-0.8f, 0.33f, -0.8f}, {0.14f, 0.12f, 0.14f}}, {Ball, Bloom, {0.9f, 0.33f, 0.7f}, {0.14f, 0.12f, 0.14f}});
PIECES(kFlowers, {Ball, Leaf, {-0.7f, 0.1f, -0.6f}, {0.7f, 0.3f, 0.7f}}, {Ball, Leaf, {0.6f, 0.1f, 0.5f}, {0.8f, 0.3f, 0.7f}}, {Ball, Bloom, {-0.8f, 0.3f, -0.6f}, {0.18f, 0.14f, 0.18f}}, {Ball, Gold, {-0.5f, 0.28f, -0.4f}, {0.16f, 0.13f, 0.16f}}, {Ball, Bloom, {0.6f, 0.3f, 0.6f}, {0.18f, 0.14f, 0.18f}}, {Ball, Linen, {0.8f, 0.28f, 0.3f}, {0.16f, 0.13f, 0.16f}});
PIECES(kFungus, {Can, Bone, {0, 0.4f, 0}, {0.12f, 0.8f, 0.09f}}, {Ball, Bloom, {0, 0.85f, 0}, {1.0f, 0.42f, 1.0f}}, {Can, Bone, {0.6f, 0.2f, 0.3f}, {0.07f, 0.4f, 0.05f}}, {Ball, Bloom, {0.6f, 0.42f, 0.3f}, {0.5f, 0.24f, 0.5f}}, {Can, Bone, {-0.5f, 0.25f, -0.3f}, {0.08f, 0.5f, 0.06f}}, {Ball, Bloom, {-0.5f, 0.52f, -0.3f}, {0.6f, 0.28f, 0.6f}});
PIECES(kRoots, {Can, Dark, {0, 0.7f, 0}, {0.3f, 1.4f, 0.12f}, 0.3f}, {Ball, Dark, {0.5f, 0.2f, 0.4f}, {1.6f, 0.5f, 0.6f}}, {Ball, Dark, {-0.5f, 0.2f, -0.4f}, {1.6f, 0.5f, 0.6f}}, {Ball, Dark, {-0.4f, 0.25f, 0.6f}, {0.6f, 0.6f, 1.5f}});
PIECES(kRubble, {Ball, Stone, {-0.7f, 0.06f, 0.4f}, {0.6f, 0.3f, 0.5f}}, {Ball, Stone, {0.6f, 0.06f, -0.5f}, {0.7f, 0.3f, 0.6f}}, {Box, Stone, {0.2f, 0.06f, 0.7f}, {0.4f, 0.2f, 0.3f}, 0.6f}, {Box, Stone, {-0.5f, 0.05f, -0.7f}, {0.35f, 0.18f, 0.35f}, 0.2f});
PIECES(kWeb, {Box, Linen, {-1.1f, 1.6f, -1.1f}, {0.9f, 1.2f, 0.01f}, 0.78f}, {Box, Linen, {1.1f, 2.0f, 1.1f}, {0.8f, 0.9f, 0.01f}, 0.78f});
PIECES(kWard, {Can, Glow, {0, 0.015f, 0}, {1.05f, 0.02f, 1.05f}}, {Can, Dark, {0, 0.02f, 0}, {0.92f, 0.025f, 0.92f}}, {Can, Glow, {0, 0.03f, 0}, {0.3f, 0.02f, 0.3f}});
PIECES(kHedge, {Box, Leaf, {0, 0.55f, 0}, {2.9f, 1.1f, 2.9f}});
PIECES(kFenceX, {Can, Dark, {-1.4f, 0.55f, 0}, {0.07f, 1.1f, 0.06f}}, {Can, Dark, {0, 0.55f, 0}, {0.07f, 1.1f, 0.06f}}, {Box, Wood, {0, 0.85f, 0}, {3.0f, 0.12f, 0.05f}}, {Box, Wood, {0, 0.45f, 0}, {3.0f, 0.12f, 0.05f}});
PIECES(kFountain, {Can, Stone, {0, 0.25f, 0}, {1.4f, 0.5f, 1.4f}}, {Can, Pond, {0, 0.47f, 0}, {1.22f, 0.08f, 1.22f}}, {Can, Stone, {0, 0.95f, 0}, {0.18f, 1.2f, 0.14f}}, {Can, Stone, {0, 1.55f, 0}, {0.55f, 0.14f, 0.62f}}, {Can, Pond, {0, 1.62f, 0}, {0.5f, 0.05f, 0.5f}}, {Ball, Stone, {0, 1.78f, 0}, {0.3f, 0.4f, 0.3f}});
PIECES(kPot, {Can, Clay, {0, 0.3f, 0}, {0.24f, 0.6f, 0.34f}}, {Ball, Leaf, {0, 0.95f, 0}, {0.9f, 1.0f, 0.9f}});
PIECES(kRug, {Box, Red, {0, 0.012f, 0}, {2.6f, 0.02f, 2.6f}}, {Box, Gold, {0, 0.016f, 0}, {2.2f, 0.02f, 2.2f}}, {Box, Red, {0, 0.02f, 0}, {2.05f, 0.02f, 2.05f}});
PIECES(kCandles, {Can, Gold, {0, 0.75f, 0}, {0.04f, 1.5f, 0.03f}}, {Can, Gold, {0, 0.03f, 0}, {0.25f, 0.06f, 0.2f}}, {Box, Gold, {0, 1.45f, 0}, {0.8f, 0.04f, 0.04f}}, {Can, Linen, {-0.38f, 1.55f, 0}, {0.03f, 0.18f, 0.03f}}, {Can, Linen, {0, 1.6f, 0}, {0.03f, 0.22f, 0.03f}}, {Can, Linen, {0.38f, 1.55f, 0}, {0.03f, 0.18f, 0.03f}}, {Ball, Glow, {-0.38f, 1.69f, 0}, {0.05f, 0.1f, 0.05f}}, {Ball, Glow, {0, 1.77f, 0}, {0.05f, 0.1f, 0.05f}}, {Ball, Glow, {0.38f, 1.69f, 0}, {0.05f, 0.1f, 0.05f}});
PIECES(kWeapons, {Box, Dark, {0, 1.0f, -0.2f}, {2.2f, 1.7f, 0.08f}}, {Box, Wood, {0, 0.1f, 0}, {2.2f, 0.2f, 0.5f}}, {Box, Iron, {-0.7f, 1.0f, -0.12f}, {0.07f, 1.3f, 0.03f}}, {Box, Iron, {-0.2f, 1.0f, -0.12f}, {0.07f, 1.3f, 0.03f}}, {Can, Wood, {0.3f, 1.0f, -0.12f}, {0.025f, 1.7f, 0.025f}}, {Can, Red, {0.8f, 1.1f, -0.13f}, {0.05f, 0.4f, 0.05f}});
PIECES(kTrophy, {Box, Dark, {0, 0.5f, 0}, {0.6f, 1.0f, 0.6f}}, {Ball, Bone, {0, 1.2f, 0}, {0.36f, 0.4f, 0.44f}}, {Cone, Bone, {-0.3f, 1.4f, 0}, {0.05f, 0.5f, 0.01f}}, {Cone, Bone, {0.3f, 1.4f, 0}, {0.05f, 0.5f, 0.01f}});
PIECES(kGarland, {Box, Bloom, {-1.0f, 2.7f, 0}, {0.16f, 0.22f, 0.03f}}, {Box, Gold, {-0.5f, 2.6f, 0}, {0.16f, 0.22f, 0.03f}}, {Box, Blue, {0, 2.56f, 0}, {0.16f, 0.22f, 0.03f}}, {Box, Bloom, {0.5f, 2.6f, 0}, {0.16f, 0.22f, 0.03f}}, {Box, Gold, {1.0f, 2.7f, 0}, {0.16f, 0.22f, 0.03f}}, {Box, Dark, {0, 2.74f, 0}, {3.0f, 0.02f, 0.02f}});
PIECES(kLights, {Ball, Glow, {-1.0f, 2.7f, 0}, {0.14f, 0.17f, 0.14f}}, {Ball, Glow, {-0.35f, 2.6f, 0}, {0.14f, 0.17f, 0.14f}}, {Ball, Glow, {0.35f, 2.6f, 0}, {0.14f, 0.17f, 0.14f}}, {Ball, Glow, {1.0f, 2.7f, 0}, {0.14f, 0.17f, 0.14f}}, {Box, Dark, {0, 2.78f, 0}, {3.0f, 0.02f, 0.02f}});
PIECES(kStairsUp, {Box, Stone, {0, 0.12f, 1.1f}, {2.4f, 0.24f, 0.5f}}, {Box, Stone, {0, 0.24f, 0.6f}, {2.4f, 0.48f, 0.5f}}, {Box, Stone, {0, 0.36f, 0.1f}, {2.4f, 0.72f, 0.5f}}, {Box, Stone, {0, 0.48f, -0.4f}, {2.4f, 0.96f, 0.5f}}, {Box, Stone, {0, 0.6f, -0.9f}, {2.4f, 1.2f, 0.5f}}, {Box, Glow, {0, 1.215f, -0.9f}, {1.6f, 0.02f, 0.3f}});
PIECES(kStairsDown, {Box, Dark, {0, 0.012f, 0}, {2.3f, 0.02f, 2.3f}}, {Box, Stone, {-1.25f, 0.25f, 0}, {0.2f, 0.5f, 2.6f}}, {Box, Stone, {1.25f, 0.25f, 0}, {0.2f, 0.5f, 2.6f}}, {Box, Stone, {0, 0.25f, -1.25f}, {2.6f, 0.5f, 0.2f}}, {Box, Stone, {0, 0.03f, 0.8f}, {2.2f, 0.03f, 0.35f}}, {Box, Iron, {0, 0.02f, 0.2f}, {2.2f, 0.025f, 0.35f}});
PIECES(kHatch, {Box, Wood, {0, 0.05f, 0}, {1.6f, 0.1f, 1.6f}}, {Box, Iron, {0, 0.11f, 0.5f}, {1.6f, 0.03f, 0.1f}}, {Box, Iron, {0, 0.11f, -0.5f}, {1.6f, 0.03f, 0.1f}}, {Can, Iron, {0.5f, 0.13f, 0}, {0.09f, 0.04f, 0.09f}});
PIECES(kLadder, {Box, Dark, {-0.3f, 2.0f, 0}, {0.09f, 4.0f, 0.09f}}, {Box, Dark, {0.3f, 2.0f, 0}, {0.09f, 4.0f, 0.09f}}, {Box, Wood, {0, 0.5f, 0}, {0.6f, 0.06f, 0.07f}}, {Box, Wood, {0, 1.0f, 0}, {0.6f, 0.06f, 0.07f}}, {Box, Wood, {0, 1.5f, 0}, {0.6f, 0.06f, 0.07f}}, {Box, Wood, {0, 2.0f, 0}, {0.6f, 0.06f, 0.07f}}, {Box, Wood, {0, 2.5f, 0}, {0.6f, 0.06f, 0.07f}}, {Box, Wood, {0, 3.0f, 0}, {0.6f, 0.06f, 0.07f}});
PIECES(kLift, {Box, Iron, {0, 0.05f, 0}, {2.4f, 0.1f, 2.4f}}, {Can, Iron, {-1.1f, 2.0f, -1.1f}, {0.05f, 4.0f, 0.05f}}, {Can, Iron, {1.1f, 2.0f, -1.1f}, {0.05f, 4.0f, 0.05f}}, {Can, Iron, {-1.1f, 2.0f, 1.1f}, {0.05f, 4.0f, 0.05f}}, {Can, Iron, {1.1f, 2.0f, 1.1f}, {0.05f, 4.0f, 0.05f}});
PIECES(kArch, {Box, Stone, {-1.25f, 1.4f, 0}, {0.4f, 2.8f, 0.5f}}, {Box, Stone, {1.25f, 1.4f, 0}, {0.4f, 2.8f, 0.5f}}, {Box, Stone, {0, 2.95f, 0}, {3.0f, 0.4f, 0.55f}}, {Box, Glow, {0, 0.012f, 0}, {1.8f, 0.02f, 0.5f}});
PIECES(kCart, {Box, Dark, {0, 0.6f, 0}, {1.0f, 0.6f, 1.5f}}, {Can, Iron, {-0.5f, 0.2f, 0.5f}, {0.18f, 0.1f, 0.18f}}, {Can, Iron, {0.5f, 0.2f, -0.5f}, {0.18f, 0.1f, 0.18f}}, {Ball, Stone, {0, 0.9f, 0}, {0.8f, 0.4f, 1.2f}});
PIECES(kCrystal, {Cone, Blue, {0, 1.1f, 0}, {0.5f, 2.2f, 0.02f}}, {Cone, Blue, {0.6f, 0.7f, 0.3f}, {0.34f, 1.4f, 0.02f}}, {Cone, Blue, {-0.55f, 0.75f, -0.3f}, {0.36f, 1.5f, 0.02f}});
// Landmarks of the open country, as one sees them from the road; +z is their front
PIECES(kCity, {Box, Stone, {-4.6f, 1.6f, 0}, {5.4f, 3.2f, 0.8f}}, {Box, Stone, {4.6f, 1.6f, 0}, {5.4f, 3.2f, 0.8f}}, {Can, Stone, {-2.2f, 2.6f, 0.1f}, {1.0f, 5.2f, 0.95f}}, {Can, Stone, {2.2f, 2.6f, 0.1f}, {1.0f, 5.2f, 0.95f}}, {Cone, Red, {-2.2f, 6.1f, 0.1f}, {1.3f, 1.9f, 0.05f}}, {Cone, Red, {2.2f, 6.1f, 0.1f}, {1.3f, 1.9f, 0.05f}}, {Box, Stone, {0, 3.6f, 0}, {2.8f, 1.2f, 0.9f}}, {Box, Dark, {0, 1.5f, -0.1f}, {2.6f, 3.0f, 0.3f}},
       {Can, Stone, {-7.2f, 2.2f, 0}, {0.9f, 4.4f, 0.9f}}, {Can, Stone, {7.2f, 2.2f, 0}, {0.9f, 4.4f, 0.9f}}, {Box, Linen, {-4.2f, 2.2f, -3.4f}, {3.4f, 4.4f, 3.0f}}, {Cone, Clay, {-4.2f, 5.3f, -3.4f}, {2.7f, 2.0f, 0.05f}}, {Box, Linen, {3.8f, 2.6f, -3.6f}, {3.0f, 5.2f, 3.2f}}, {Cone, Clay, {3.8f, 6.2f, -3.6f}, {2.6f, 2.2f, 0.05f}}, {Box, Wood, {0, 2.8f, -5.2f}, {3.2f, 5.6f, 3.0f}}, {Cone, Blue, {0, 7.2f, -5.2f}, {2.5f, 3.4f, 0.05f}}, {Can, Dark, {0, 9.3f, -5.2f}, {0.04f, 1.6f, 0.04f}}, {Box, Red, {0.5f, 9.8f, -5.2f}, {0.9f, 0.5f, 0.03f}});
PIECES(kCave, {Ball, Stone, {0, 0.8f, -3.2f}, {12.5f, 9.0f, 8.0f}}, {Ball, Stone, {-4.2f, 0.4f, -1.0f}, {5.0f, 4.4f, 4.5f}}, {Ball, Stone, {4.3f, 0.3f, -1.2f}, {5.4f, 5.2f, 4.6f}}, {Box, Stone, {-1.7f, 1.5f, 0.7f}, {0.7f, 3.0f, 1.0f}}, {Box, Stone, {1.7f, 1.5f, 0.7f}, {0.7f, 3.0f, 1.0f}}, {Box, Stone, {0, 3.2f, 0.7f}, {4.4f, 0.7f, 1.1f}}, {Box, Dark, {0, 1.45f, 0.72f}, {2.8f, 2.9f, 0.5f}}, {Can, Glow, {0, 0.03f, 1.6f}, {0.5f, 0.02f, 0.5f}});
PIECES(kStones, {Box, Stone, {3.4f, 1.3f, 0}, {0.7f, 2.6f, 1.2f}, 0.1f}, {Box, Stone, {-3.4f, 1.1f, 0.3f}, {0.7f, 2.2f, 1.2f}, -0.1f}, {Box, Stone, {0, 1.4f, -3.4f}, {1.3f, 2.8f, 0.7f}, 0.2f}, {Box, Stone, {2.4f, 0.9f, 2.4f}, {1.0f, 1.8f, 0.7f}, 0.8f}, {Box, Stone, {-2.4f, 1.2f, 2.3f}, {1.0f, 2.4f, 0.7f}, -0.7f}, {Box, Stone, {-2.3f, 1.2f, -2.5f}, {1.1f, 2.4f, 0.6f}, 0.7f}, {Box, Stone, {0, 0.35f, 0}, {1.6f, 0.7f, 1.0f}}, {Ball, Glow, {0, 0.95f, 0}, {0.3f, 0.3f, 0.3f}});
PIECES(kCamp, {Box, Dark, {-3.8f, 1.0f, -3.4f}, {5.0f, 2.0f, 0.25f}}, {Box, Dark, {3.8f, 1.0f, -3.4f}, {5.0f, 2.0f, 0.25f}}, {Box, Dark, {-6.2f, 1.0f, 0}, {0.25f, 2.0f, 6.8f}}, {Box, Dark, {6.2f, 1.0f, 0}, {0.25f, 2.0f, 6.8f}}, {Box, Dark, {-4.2f, 1.0f, 3.4f}, {4.0f, 2.0f, 0.25f}}, {Box, Dark, {4.2f, 1.0f, 3.4f}, {4.0f, 2.0f, 0.25f}}, {Cone, Linen, {-3.2f, 1.1f, -1.0f}, {1.5f, 2.2f, 0.04f}}, {Cone, Linen, {3.0f, 1.1f, -1.2f}, {1.5f, 2.2f, 0.04f}}, {Can, Dark, {0, 2.2f, -2.4f}, {0.07f, 4.4f, 0.05f}}, {Box, Blue, {0.65f, 3.9f, -2.4f}, {1.2f, 0.8f, 0.03f}});
PIECES(kBridge, {Box, Wood, {0, 0, 0}, {4.0f, 0.24f, 13.0f}}, {Box, Dark, {-1.95f, 0.95f, 0}, {0.12f, 0.12f, 13.0f}}, {Box, Dark, {1.95f, 0.95f, 0}, {0.12f, 0.12f, 13.0f}}, {Box, Dark, {-1.95f, 0.3f, -6.0f}, {0.2f, 1.6f, 0.2f}}, {Box, Dark, {1.95f, 0.3f, -6.0f}, {0.2f, 1.6f, 0.2f}}, {Box, Dark, {-1.95f, 0.3f, 0}, {0.2f, 1.6f, 0.2f}}, {Box, Dark, {1.95f, 0.3f, 0}, {0.2f, 1.6f, 0.2f}}, {Box, Dark, {-1.95f, 0.3f, 6.0f}, {0.2f, 1.6f, 0.2f}}, {Box, Dark, {1.95f, 0.3f, 6.0f}, {0.2f, 1.6f, 0.2f}});
PIECES(kOre, {Ball, Stone, {0, 0.5f, 0}, {2.6f, 2.0f, 2.2f}}, {Ball, Gold, {0.6f, 1.1f, 0.5f}, {0.5f, 0.4f, 0.4f}}, {Ball, Gold, {-0.5f, 0.9f, 0.8f}, {0.4f, 0.4f, 0.4f}}, {Ball, Gold, {0.1f, 1.4f, 0.1f}, {0.5f, 0.3f, 0.4f}});
PIECES(kHerbs, {Ball, Leaf, {0, 0.2f, 0}, {1.6f, 0.7f, 1.5f}}, {Ball, Bloom, {0.4f, 0.6f, 0.2f}, {0.22f, 0.2f, 0.22f}}, {Ball, Linen, {-0.3f, 0.6f, 0.3f}, {0.22f, 0.2f, 0.22f}}, {Ball, Bloom, {0, 0.62f, -0.4f}, {0.22f, 0.2f, 0.22f}}, {Ball, Gold, {-0.5f, 0.5f, -0.2f}, {0.2f, 0.18f, 0.2f}});
PIECES(kLogs, {Box, Wood, {0, 0.25f, 0.4f}, {3.0f, 0.5f, 0.5f}}, {Box, Wood, {0, 0.25f, -0.2f}, {3.0f, 0.5f, 0.5f}}, {Box, Wood, {0, 0.75f, 0.1f}, {3.0f, 0.5f, 0.5f}}, {Can, Dark, {2.0f, 0.3f, 0.6f}, {0.35f, 0.6f, 0.35f}});

struct Cell {
    const char* name;
    What what;
    Ground ground;       // Count: that of its neighbors
    Span<const Piece> model = {};
    i32 thing = -1;      // a medieval::Kind that breaks
};
using G = Ground;
constexpr auto kAsAround = Ground::Count;
i32 k(medieval::Kind kind) { return static_cast<i32>(kind); }
Span<const Cell> cells() {
    using enum What;
    using MK = medieval::Kind;
    static const Cell kCells[] = {
        {"void", Nothing, kAsAround}, {"floor", Floor, G::Flags}, {"wall", Wall, kAsAround}, {"door", Door, G::Flags}, {"secret_door", Door, G::Flags}, {"stairs_up", Ornament, G::Flags, kStairsUp}, {"stairs_down", Ornament, G::Flags, kStairsDown}, {"hatch_up", Ornament, G::Flags, kLadder}, {"hatch_down", Ornament, G::Flags, kHatch},
        {"elevator_up", Ornament, G::Flags, kLift}, {"elevator_down", Ornament, G::Flags, kLift}, {"tunnel", Ornament, G::Flags, kArch}, {"pit_down", Hazard, G::Pit}, {"entrance", Ornament, G::Flags, kArch}, {"exit", Ornament, G::Flags, kArch}, {"grass", Floor, G::Grass}, {"sand", Floor, G::Sand}, {"snow", Floor, G::Snow}, {"path", Floor, G::Paving},
        {"water", Hazard, G::Water}, {"rubble", Ornament, G::Cave, kRubble}, {"rock", Wall, kAsAround}, {"masonry", Wall, kAsAround}, {"warped", Wall, kAsAround}, {"silt", Floor, G::Cave}, {"mosaic", Floor, G::Mosaic}, {"lava", Hazard, G::Lava}, {"ice", Hazard, G::Ice}, {"crystal", Thing, kAsAround, kCrystal}, {"fungus", Thing, G::Cave, kFungus}, {"roots", Thing, G::Cave, kRoots},
        {"webbing", Ornament, kAsAround, kWeb}, {"warding", Ornament, kAsAround, kWard}, {"tree", Thing, G::Grass}, {"hedge", Thing, G::Grass, kHedge}, {"flowers", Ornament, G::Grass, kFlowers}, {"fence", Thing, G::Grass, kFenceX}, {"table", Thing, kAsAround, kTable, k(MK::Table)}, {"counter", Thing, kAsAround, kCounter}, {"bed", Thing, kAsAround, kBed}, {"hearth", Thing, kAsAround, kHearth}, {"machine", Thing, kAsAround, kMachine},
        {"altar", Thing, kAsAround, kAltar}, {"bench", Thing, kAsAround, kBench}, {"shelf", Thing, kAsAround, {}, k(MK::Shelf)}, {"crate", Thing, kAsAround, {}, k(MK::Crate)}, {"barrel", Thing, kAsAround, {}, k(MK::Barrel)}, {"statue", Thing, kAsAround, kStatue}, {"grave", Thing, G::Grass, kGrave}, {"sign", Thing, kAsAround, kSign}, {"tent", Thing, kAsAround, kTent}, {"campfire", Thing, kAsAround, kCampfire}, {"chest", Thing, kAsAround, {}, k(MK::Chest)},
        {"bedroll", Thing, kAsAround, kBedroll}, {"dirt", Floor, G::Dirt}, {"planks", Floor, G::Planks}, {"gravel", Floor, G::Gravel}, {"cobbles", Floor, G::Cobbles}, {"timber_wall", Wall, kAsAround}, {"iron_wall", Wall, kAsAround}, {"reinforced_door", Door, G::Flags}, {"iron_door", Door, G::Flags}, {"gate", Door, G::Cobbles}, {"fence_gate", Floor, G::Grass}, {"lumber_rack", Thing, kAsAround, kRack}, {"ore_bin", Thing, kAsAround, kBin},
        {"granary", Thing, kAsAround, kGranary}, {"workbench", Thing, kAsAround, kWorkbench}, {"sawmill", Thing, kAsAround, kSawmill}, {"forge", Thing, kAsAround, kForge}, {"kiln", Thing, kAsAround, kKiln}, {"loom", Thing, kAsAround, kLoom}, {"alchemy_table", Thing, kAsAround, kAlchemy}, {"quarry", Thing, kAsAround, kQuarry}, {"mine", Thing, kAsAround, kMine}, {"lumber_yard", Thing, kAsAround, kYard}, {"clay_pit", Thing, kAsAround, kClayPit},
        {"smelter", Thing, kAsAround, kKiln}, {"tannery", Thing, kAsAround, kLoom}, {"glassworks", Thing, kAsAround, kKiln}, {"well", Thing, kAsAround, kWell}, {"fishing_pier", Thing, G::Planks, kPosts}, {"garden_plot", Ornament, G::Soil, kPlants}, {"wall_torch", Wall, kAsAround}, {"lantern_post", Thing, kAsAround, kLantern}, {"brazier", Thing, kAsAround, {}, k(MK::Brazier)}, {"glow_crystal", Thing, kAsAround, kGlowCrystal},
        {"support", Ornament, kAsAround, kSupport}, {"pump", Thing, kAsAround, kPump}, {"drain", Floor, G::Gravel}, {"vent_shaft", Thing, kAsAround, kVent}, {"watchtower", Ornament, kAsAround, kTower}, {"guard_post", Ornament, G::Planks, kPosts}, {"spike_pit", Ornament, G::Dirt, kSpikes}, {"snare", Ornament, kAsAround, kWeb}, {"alarm_bell", Thing, kAsAround, kBell}, {"rally_point", Ornament, kAsAround, kFlag}, {"local_waystone", Thing, kAsAround, kWaystone},
        {"base_waystone", Thing, kAsAround, kWaystone}, {"dirt_road", Floor, G::Dirt}, {"cart_track", Floor, G::Gravel}, {"rail", Ornament, G::Gravel, kRail}, {"minecart", Ornament, G::Gravel, kCart}, {"winch", Thing, kAsAround, {}, k(MK::Winch)}, {"stable", Thing, kAsAround, kShed}, {"cart_shed", Thing, kAsAround, kShed}, {"dock", Ornament, G::Planks, kPosts}, {"bridge", Ornament, G::Planks, kPosts}, {"pier", Ornament, G::Planks, kPosts},
        {"tilled_soil", Floor, G::Soil}, {"grain_field", Ornament, G::Soil, kGrain}, {"vegetable_field", Ornament, G::Soil, kPlants}, {"herb_field", Ornament, G::Soil, kFlowers}, {"mushroom_bed", Ornament, G::Soil, kPlants}, {"berry_bushes", Ornament, G::Grass, kPlants}, {"vine_rows", Ornament, G::Soil, kPlants}, {"desert_orchard", Ornament, G::Sand, kPlants}, {"irrigation_channel", Floor, G::Gravel}, {"coop", Thing, kAsAround, kShed}, {"barn", Thing, kAsAround, kShed},
        {"glass_wall", Wall, kAsAround}, {"crystal_wall", Wall, kAsAround}, {"banner", Thing, kAsAround, kFlag}, {"pennants", Ornament, kAsAround, kGarland}, {"trophy", Thing, kAsAround, kTrophy}, {"ornamental_tree", Thing, G::Grass}, {"potted_plant", Thing, kAsAround, kPot}, {"rug", Ornament, G::Planks, kRug}, {"tapestry", Thing, kAsAround, kLoom}, {"candelabrum", Thing, kAsAround, kCandles}, {"bookshelf", Thing, kAsAround, {}, k(MK::Shelf)},
        {"weapon_rack", Thing, kAsAround, kWeapons}, {"spice_shelf", Thing, kAsAround, {}, k(MK::Shelf)}, {"guild_sign", Thing, kAsAround, kSign}, {"fountain", Thing, G::Paving, kFountain}, {"ornamental_pond", Hazard, G::Water}, {"lantern_string", Ornament, kAsAround, kLights}, {"crystal_lamp", Thing, kAsAround, kGlowCrystal}, {"wreath", Ornament, kAsAround, kGarland}, {"midwinter_lights", Ornament, kAsAround, kLights}, {"garland", Ornament, kAsAround, kGarland},
        {"bunting", Ornament, kAsAround, kGarland}, {"portcullis", Door, G::Flags}, {"vase", Thing, kAsAround, {}, k(MK::Vase)}, {"urn", Thing, kAsAround, {}, k(MK::Urn)}, {"box", Thing, kAsAround, {}, k(MK::Box)}, {"stool", Thing, kAsAround, {}, k(MK::Stool)}, {"palm", Thing, G::Sand}, {"pine", Thing, G::Grass},
        {"site_city", Thing, kAsAround, kCity}, {"site_dungeon", Thing, kAsAround, kCave}, {"site_poi", Thing, kAsAround, kStones}, {"site_base", Thing, kAsAround, kCamp}, {"site_bridge", Thing, kAsAround, kBridge}, {"node_ore", Thing, kAsAround, kOre}, {"node_herbs", Thing, kAsAround, kHerbs}, {"node_wood", Thing, kAsAround, kLogs},
    };
    return kCells;
}
} // namespace

u32 placeCells() { return static_cast<u32>(cells().size()); }
u32 placeCell(StringView name) {
    const Span<const Cell> all = cells();
    for (u32 i = 0; i < all.size(); ++i) {
        if (name == all[i].name) return i;
    }
    return 1;
}
const char* placeCellName(u32 cell) { return cells()[min(cell, placeCells() - 1)].name; }
What whatIs(u32 cell) { return cells()[min(cell, placeCells() - 1)].what; }
Ground groundOf(u32 cell) { return cells()[min(cell, placeCells() - 1)].ground; }
bool walkable(u32 cell) {
    const What what = whatIs(cell);
    return what == What::Floor || what == What::Door || what == What::Ornament;
}
i32 brokenAs(u32 cell) { return cells()[min(cell, placeCells() - 1)].thing; }

void PlaceKit::create(Engine& engine) {
    m_engine = &engine;
    m_paints.clear(), m_models.clear(), m_tinted.clear();
    m_models.resize(placeCells());
    for (render::MeshId& mesh : m_models) mesh = render::kInvalidMesh;
    if (engine.headless()) return void(m_paints.resize(Paints));
    render::Scene& scene = engine.scene();
    using namespace basics;
    static constexpr struct {
        u32 color;
        f32 roughness, metallic, nits;
    } kPaints[Paints] = {{0x9A7248, 0.75f, 0, 0}, {0x5B4029, 0.8f, 0, 0}, {0x9A958C, 0.85f, 0, 0}, {0x6A6E76, 0.4f, 1, 0}, {0xC8A24A, 0.35f, 1, 0}, {0x9A2F2A, 0.9f, 0, 0}, {0xDCD3BE, 0.95f, 0, 0}, {0x4F7A34, 0.9f, 0, 0}, {0xC8506E, 0.7f, 0, 0}, {0x3E6F8E, 0.08f, 0, 0}, {0xFFD27A, 0.5f, 0, 1800.0f}, {0xA8603E, 0.8f, 0, 0}, {0xC9A85A, 0.95f, 0, 0},
                         {0xBFD8E0, 0.05f, 0, 0}, {0x5E4630, 0.95f, 0, 0}, {0x5A7FC0, 0.3f, 0, 0}, {0xFF7A2A, 0.8f, 0, 2600.0f}, {0xE4DAC0, 0.7f, 0, 0}};
    const render::MaterialId wood = addMaterial(scene, makeWood(256, colorFromHex(0xA87F52), colorFromHex(0x6E4A2A)), 1.0f), hammered = addMaterial(scene, makeHammered(256, 7, colorFromHex(0x9C978C), colorFromHex(0x6A665E)), 1.0f);
    for (u32 i = 0; i < Paints; ++i) {
        if (i == Wood || i == Stone) {
            m_paints.push(i == Wood ? wood : hammered);
            if (i == Stone) {
                render::MaterialDesc desc = scene.material(hammered);
                desc.metallic = 0.0f;
                scene.setMaterial(hammered, desc);
            }
            continue;
        }
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(kPaints[i].color), desc.roughness = kPaints[i].roughness, desc.metallic = kPaints[i].metallic;
        if (kPaints[i].nits > 0.0f) desc.emissive = colorFromHex(kPaints[i].color), desc.emissiveIntensity = kPaints[i].nits;
        m_paints.push(scene.addMaterial(desc));
    }
    roof = addMaterial(scene, makeBricks(256, 6, 8, colorFromHex(0x8C4A34), colorFromHex(0x5A2E22)), 0.5f);
    render::MaterialDesc green;
    green.roughness = 0.9f;
    leaf = scene.addMaterial(green), needles = scene.addMaterial(green), stone = scene.addMaterial(green);
    m_frost = -1.0f, frost(0.0f);
    for (u32 i = 0; i < 3; ++i) boulders[i] = scene.addMesh(nature::makeBoulder(1.0f, 3 + i * 4));
    green.baseColor = colorFromHex(0x5F4630);
    bark = scene.addMaterial(green);
    oak = scene.addMesh(nature::makeTree(nature::Tree::Oak)), pine = scene.addMesh(nature::makeTree(nature::Tree::Pine)), palm = scene.addMesh(nature::makePalm(3));
    fire = makeCampfire(), embers = makeFlames();
}

void PlaceKit::frost(f32 much) {
    if (!m_engine || m_engine->headless() || abs(much - m_frost) < 0.001f) return;
    m_frost = much;
    const struct {
        render::MaterialId material;
        u32 color;
        f32 holds; // of the snow
    } kinds[] = {{leaf, 0x4E7A33, 0.72f}, {needles, 0x35582F, 0.6f}, {stone, 0x827D76, 0.5f}, {m_paints[Leaf], 0x4F7A34, 0.72f}};
    for (const auto& kind : kinds) {
        render::MaterialDesc desc = m_engine->scene().material(kind.material);
        const LinearColor bare = colorFromHex(kind.color), snow = colorFromHex(0xF2F6FC);
        const f32 t = kind.holds * much;
        desc.baseColor = {lerp(bare.r, snow.r, t), lerp(bare.g, snow.g, t), lerp(bare.b, snow.b, t), 1};
        m_engine->scene().setMaterial(kind.material, desc);
    }
}

render::MaterialId PlaceKit::glow(u32 color) {
    constexpr u32 kKey = 0xFFFFu;
    for (const Tinted& t : m_tinted) {
        if (t.key == kKey && t.color == color) return t.material;
    }
    if (m_engine->headless()) return {};
    render::MaterialDesc desc;
    desc.baseColor = desc.emissive = colorFromHex(color), desc.emissiveIntensity = 9000.0f;
    m_tinted.push(Tinted{kKey, color, m_engine->scene().addMaterial(desc)});
    return m_tinted.back().material;
}

render::MaterialId PlaceKit::ground(Ground kind, u32 color) {
    const u32 key = static_cast<u32>(kind);
    for (const Tinted& t : m_tinted) {
        if (t.key == key && t.color == color) return t.material;
    }
    if (m_engine->headless()) return {};
    render::Scene& scene = m_engine->scene();
    using namespace basics;
    const auto hex = [](u32 c) { return colorFromHex(c); };
    const auto mixed = [&](u32 usual) { return hex(color ? color : usual); };
    const auto soft = [&](u32 light, u32 dark, u32 dents, f32 scale) {
        const render::MaterialId made = addMaterial(scene, makeHammered(256, dents, hex(light), hex(dark)), scale);
        render::MaterialDesc desc = scene.material(made);
        desc.metallic = 0.0f, desc.roughness = 1.0f, desc.metalRoughTexture = {};
        desc.metalRoughTexture = render::MaterialDesc{}.metalRoughTexture;
        scene.setMaterial(made, desc);
        return made;
    };
    render::MaterialId made{};
    switch (kind) {
    case Ground::Flags: made = addMaterial(scene, makeStones(512, 4, 4, mixed(0xA8A296), hex(0x6A655C)), 1.0f / 3.0f); break;
    case Ground::Grass: made = soft(0x6A9048, 0x4C7234, 14, 0.4f); break;
    case Ground::Sand: made = soft(0xDCC892, 0xC4AC74, 6, 0.3f); break;
    case Ground::Snow: made = soft(0xF0F4F8, 0xD4DEE8, 5, 0.25f); break;
    case Ground::Paving: made = addMaterial(scene, makeStones(512, 4, 4, hex(0xB0A590), hex(0x6E6658)), 1.0f / 3.0f); break;
    case Ground::Cave: made = soft(0x7C7266, 0x544C42, 8, 0.35f); break;
    case Ground::Mosaic: made = addMaterial(scene, makeTiles(512, 8, hex(0xD8BE8A), hex(0x7A4A34)), 1.0f / 3.0f); break;
    case Ground::Dirt: made = soft(0x957E56, 0x745F3F, 9, 0.35f); break;
    case Ground::Planks: made = addMaterial(scene, makePlanks(512, 6, hex(0xA98252), hex(0x7A5632)), 0.5f); break;
    case Ground::Gravel: made = soft(0xA39D92, 0x6E6960, 16, 0.6f); break;
    case Ground::Cobbles: made = addMaterial(scene, makeStones(512, 7, 7, hex(0x8A857E), hex(0x4C4943)), 1.0f / 3.0f); break;
    case Ground::Soil: made = soft(0x6E5034, 0x4A3420, 10, 0.4f); break;
    case Ground::Lava: {
        render::MaterialDesc desc;
        desc.baseColor = hex(0x5A1A08), desc.roughness = 0.8f, desc.emissive = hex(0xFF5A14), desc.emissiveIntensity = 1500.0f;
        made = scene.addMaterial(desc);
        break;
    }
    case Ground::Water:
    case Ground::Ice: {
        render::MaterialDesc desc;
        desc.baseColor = kind == Ground::Water ? hex(0x2A5570) : hex(0xBFDCEA), desc.roughness = kind == Ground::Water ? 0.05f : 0.12f;
        made = scene.addMaterial(desc);
        break;
    }
    case Ground::Pit:
    case Ground::Count: {
        render::MaterialDesc desc;
        desc.baseColor = hex(0x050507), desc.roughness = 1.0f;
        made = scene.addMaterial(desc);
        break;
    }
    }
    m_tinted.push(Tinted{key, color, made});
    return made;
}

render::MaterialId PlaceKit::wall(u32 cell, u32 color) {
    const u32 key = 100 + cell;
    for (const Tinted& t : m_tinted) {
        if (t.key == key && t.color == color) return t.material;
    }
    if (m_engine->headless()) return {};
    render::Scene& scene = m_engine->scene();
    using namespace basics;
    const auto hex = [](u32 c) { return colorFromHex(c); };
    const StringView name = placeCellName(cell);
    render::MaterialId made{};
    const auto flat = [&](u32 c, f32 rough, f32 metallic, f32 nits) {
        render::MaterialDesc desc;
        desc.baseColor = hex(c), desc.roughness = rough, desc.metallic = metallic;
        if (nits > 0.0f) desc.emissive = hex(c), desc.emissiveIntensity = nits;
        return scene.addMaterial(desc);
    };
    if (name == "rock" || name == "roots") {
        made = addMaterial(scene, makeHammered(512, 6, hex(color ? color : 0x776C5E), hex(0x453D34)), 0.3f);
        render::MaterialDesc desc = scene.material(made);
        desc.metallic = 0.0f;
        desc.metalRoughTexture = render::MaterialDesc{}.metalRoughTexture;
        scene.setMaterial(made, desc);
    } else if (name == "masonry") made = addMaterial(scene, makeBricks(512, 4, 8, hex(color ? color : 0xA89E92), hex(0x6A635A)), 1.0f / 3.0f);
    else if (name == "timber_wall") made = addMaterial(scene, makePlanks(512, 5, hex(0x9A6E42), hex(0x5E4026)), 0.4f);
    else if (name == "iron_wall") made = flat(0x5A5E66, 0.45f, 0.9f, 0);
    else if (name == "warped") made = flat(0x4E3A70, 0.35f, 0, 0);
    else if (name == "glass_wall") made = flat(0x9CC7EA, 0.04f, 0, 0);
    else if (name == "crystal_wall") made = flat(0xC9E8F2, 0.05f, 0, 60.0f);
    else if (name == "plaster") made = flat(0xD9CDB4, 0.95f, 0, 0);
    else made = addMaterial(scene, makeBricks(512, 5, 12, hex(color ? color : 0x988E82), hex(0x5E574E)), 1.0f / 3.0f);
    m_tinted.push(Tinted{key, color, made});
    return made;
}

render::MeshId PlaceKit::model(u32 cell) {
    if (m_models[cell] != render::kInvalidMesh) return m_models[cell];
    const Span<const Piece> pieces = cells()[cell].model;
    if (pieces.empty() || m_engine->headless()) return render::kInvalidMesh;
    geometry::Mesh all;
    for (const Piece& piece : pieces) {
        geometry::Mesh shape;
        Vec3 scale{1.0f};
        switch (piece.form) {
        case Box: shape = geometry::makeCube(piece.size).toMesh(1.0f); break;
        case Can: shape = geometry::makeCylinder(1.0f, 1.0f, 20).toMesh(1.0f), scale = {piece.size.x, piece.size.y, piece.size.x}; break;
        case Cone: shape = geometry::makeCone(1.0f, 1.0f, 18).toMesh(1.0f), scale = {piece.size.x, piece.size.y, piece.size.x}; break;
        case Ball: shape = geometry::makeUvSphere(0.5f, 16, 10).toMesh(), scale = piece.size; break;
        }
        shape.submeshes.clear();
        shape.submeshes.push(geometry::Submesh{0, shape.indices.size(), piece.paint});
        all.append(shape, Mat4::translation(piece.at) * Mat4::fromMat3(Mat3::rotationY(piece.turn)) * Mat4::scale(scale));
    }
    return m_models[cell] = m_engine->scene().addMesh(all);
}

} // namespace nt::packs::places
