#include <Nothonics/Packs/Medieval/Breakables.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::medieval;

// Everything that can be smashed is one thing until then, and nothing of it is inside out.
NT_TEST(Breakables, HoldTogether) {
    for (u32 i = 0; i < kKinds; ++i) {
        const Kind kind = static_cast<Kind>(i);
        geometry::Fracture parts;
        if (!BreakableKit::assemble(kind, parts)) NT_LOG_ERROR("Breakables", "%s is not closed", infoOf(kind).name);
        physics::DestructibleData data;
        NT_REQUIRE(data.build(parts));
        for (const geometry::FracturePiece& piece : parts.pieces) {
            if (piece.volume <= 0.0f) NT_LOG_ERROR("Breakables", "Part %u of the %s is inside out", piece.part, infoOf(kind).name);
            NT_EXPECT(piece.volume > 0.0f);
        }
        physics::World world;
        physics::DestructibleDesc desc;
        desc.density = infoOf(kind).density;
        const physics::Destructible thing(world, data, desc);
        NT_LOG_INFO("Breakables", "%s: %u pieces, %u bonds, %.1f kg, the heaviest %.1f", infoOf(kind).name, parts.pieces.size(), parts.bonds.size(), static_cast<f64>(data.volume() * desc.density), static_cast<f64>([&] {
            f32 most = 0.0f;
            for (const geometry::FracturePiece& piece : parts.pieces) most = max(most, piece.volume * desc.density);
            return most;
        }()));
        if (thing.groupCount() != 1) {
            for (u32 g = 0; g < thing.groupCount(); ++g) NT_LOG_ERROR("Breakables", "Group %u of the %s: %u pieces, with part %u", g, infoOf(kind).name, thing.group(g).pieces.size(), parts.pieces[thing.group(g).pieces[0]].part);
        }
        NT_EXPECT_EQ(thing.groupCount(), 1u);
    }
}
