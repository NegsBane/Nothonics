#include <Nothonics/Packs/Places/Pond.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Generation.h>

namespace nt::packs::places {

namespace {
constexpr f32 kRound = 1.45f;               // m: how wide the corners of a shore are turned
constexpr f32 kShelf = -0.62f, kSinks = 0.95f; // m: how far the bank goes down at once, and so far from the edge it has
constexpr f32 kEdge = 0.4f;                   // m from the ground's edge to where that bank goes under water
const terrain::NoiseLayer kWinds{.frequency = 0.55f, .amplitude = 1.0f, .octaves = 2, .seed = 19};

f32 sinks(f32 off) { return kShelf * smoothstep(0.04f, kSinks, off) + (kPondBed - kShelf) * smoothstep(0.75f, 1.15f, off); }

// How far a point of a cell is from the edge of what it belongs to, which is round at its corners. dx, dz: from the cell's corner,
// m. ends(nx, ny): whether that neighbor is on the other side of the edge
template <class Ends>
f32 fromEdge(f32 dx, f32 dz, const Ends& ends) {
    // Two edges that meet in a corner are one round edge
    const auto near = [&](i32 nx, i32 ny, f32 off) { return ends(nx, ny) ? saturate(1.0f - off / kRound) : 0.0f; };
    const f32 across = max(near(-1, 0, dx), near(1, 0, kCell - dx)), along = max(near(0, -1, dz), near(0, 1, kCell - dz));
    f32 off = kRound * (1.0f - length(Vec2{across, along}));
    // And around what only touches it at a corner
    for (u32 k = 0; k < 4; ++k) {
        const i32 nx = k & 1 ? 1 : -1, ny = k & 2 ? 1 : -1;
        if (ends(nx, ny)) off = min(off, length(Vec2{nx > 0 ? kCell - dx : dx, ny > 0 ? kCell - dz : dz}));
    }
    return max(off, 0.0f);
}

constexpr u32 kFine = 10; // squares across a cell
// The corners of those squares, high(x, z) at each, with their normals. Gives the highest
template <class High>
f32 points(i32 x, i32 y, PondBank& out, const High& high) {
    constexpr f32 kStep = kCell / static_cast<f32>(kFine);
    out.at.clear(), out.normals.clear(), out.indices.clear();
    f32 highest = -1e9f;
    const f32 left = static_cast<f32>(x) * kCell, top = static_cast<f32>(y) * kCell;
    for (u32 j = 0; j <= kFine; ++j) {
        for (u32 i = 0; i <= kFine; ++i) {
            const f32 px = left + static_cast<f32>(i) * kStep, pz = top + static_cast<f32>(j) * kStep, h = high(px, pz);
            constexpr f32 kOff = 0.12f; // (within the cell: beside it the ground is another one's)
            const f32 x0 = max(px - kOff, left), x1 = min(px + kOff, left + kCell), z0 = max(pz - kOff, top), z1 = min(pz + kOff, top + kCell);
            out.at.push(Vec3{px, h, pz});
            out.normals.push(normalize(Vec3{(high(x0, pz) - high(x1, pz)) / (x1 - x0), 1.0f, (high(px, z0) - high(px, z1)) / (z1 - z0)}));
            highest = max(highest, h);
        }
    }
    return highest;
}
} // namespace

Shore shoreAt(const PlacePlan& plan, i32 x, i32 y) {
    const u32 cell = plan.at(x, y);
    const What what = whatIs(cell);
    if (!plan.has(x, y) || what == What::Nothing) return plan.around == Ground::Water ? Shore::Water : Shore::Soft;
    const Ground ground = groundOf(cell);
    if (what == What::Hazard && ground == Ground::Water) return Shore::Water;
    if (what == What::Wall) return StringView(placeCellName(cell)) == "rock" ? Shore::Soft : Shore::Hard;
    if (what == What::Hazard || what == What::Door) return Shore::Hard;
    const bool laid = ground == Ground::Flags || ground == Ground::Paving || ground == Ground::Mosaic || ground == Ground::Planks || ground == Ground::Cobbles;
    return laid ? Shore::Hard : Shore::Soft;
}

f32 pondDepth(const PlacePlan& plan, i32 x, i32 y, Vec2 at) {
    const f32 dx = at.x - static_cast<f32>(x) * kCell, dz = at.y - static_cast<f32>(y) * kCell;
    const f32 off = fromEdge(dx, dz, [&](i32 nx, i32 ny) { return shoreAt(plan, x + nx, y + ny) == Shore::Soft; });
    // It winds a little, but its edge stays where the ground of the next cell begins
    return off + 0.5f * (terrain::evaluateLayer(kWinds, at) - 0.5f) * saturate(off / 0.4f);
}

void pondBank(const PlacePlan& plan, i32 x, i32 y, PondBank& out) {
    const f32 highest = points(x, y, out, [&](f32 px, f32 pz) { return sinks(pondDepth(plan, x, y, {px, pz})); });
    if (highest < kPondLevel - 0.05f) {
        out.at.clear(), out.normals.clear();
        return;
    }
    for (u32 j = 0; j < kFine; ++j) {
        for (u32 i = 0; i < kFine; ++i) {
            const u32 a = j * (kFine + 1) + i, b = a + 1, c = a + kFine + 1, d = c + 1;
            out.indices.pushAll(a, c, b), out.indices.pushAll(b, c, d);
        }
    }
}

f32 shoreFar(const PlacePlan& plan, i32 x, i32 y, Vec2 at, f32 rim) {
    const f32 dx = at.x - static_cast<f32>(x) * kCell, dz = at.y - static_cast<f32>(y) * kCell;
    f32 far = 2.5f; // (beyond that two cells would not know the same shores)
    bool soft = false;
    for (i32 ny = -1; ny <= 1; ++ny) {
        for (i32 nx = -1; nx <= 1; ++nx) {
            const Shore shore = shoreAt(plan, x + nx, y + ny);
            if (shore == Shore::Water) continue;
            if (shore == Shore::Soft && !plan.inside) {
                soft = true;
                continue;
            }
            const f32 across = nx < 0 ? dx : nx > 0 ? kCell - dx : 0.0f, along = ny < 0 ? dz : ny > 0 ? kCell - dz : 0.0f;
            far = min(far, length(Vec2{across, along}) - rim);
        }
    }
    return soft ? min(far, pondDepth(plan, x, y, at) - kEdge) : far;
}

void pondSurface(const PlacePlan& plan, i32 x, i32 y, f32 level, f32 rim, geometry::Mesh& out) {
    constexpr u32 kSquares = 6;
    const u32 first = out.positions.size();
    for (u32 j = 0; j <= kSquares; ++j) {
        for (u32 i = 0; i <= kSquares; ++i) {
            const Vec2 at{(static_cast<f32>(x) + static_cast<f32>(i) / kSquares) * kCell, (static_cast<f32>(y) + static_cast<f32>(j) / kSquares) * kCell};
            out.positions.push(Vec3{at.x, level, at.y}), out.normals.push(Vec3{0, 1, 0}), out.tangents.push(Vec4{1, 0, 0, -1});
            out.uvs.push(Vec2{}), out.uvs2.push(Vec2{shoreFar(plan, x, y, at, rim), plan.inside ? 0.0f : 1.0f}); // it stands still, and may freeze
        }
    }
    for (u32 j = 0; j < kSquares; ++j) {
        for (u32 i = 0; i < kSquares; ++i) {
            const u32 a = first + j * (kSquares + 1) + i, b = a + 1, c = a + kSquares + 1, d = c + 1;
            out.indices.pushAll(a, c, b), out.indices.pushAll(b, c, d);
        }
    }
}

f32 driftHeight(const PlacePlan& plan, i32 x, i32 y, Vec2 at) {
    static const u32 drift = placeCell("drift");
    static constexpr terrain::NoiseLayer kWaves{.frequency = 0.16f, .amplitude = 1.0f, .octaves = 2, .seed = 47};
    const f32 off = fromEdge(at.x - static_cast<f32>(x) * kCell, at.y - static_cast<f32>(y) * kCell, [&](i32 nx, i32 ny) { return plan.at(x + nx, y + ny) != drift; });
    return smoothstep(0.0f, kRound, off) * lerp(0.95f, 1.6f, terrain::evaluateLayer(kWaves, at));
}

void driftBank(const PlacePlan& plan, i32 x, i32 y, PondBank& out) {
    points(x, y, out, [&](f32 px, f32 pz) { return driftHeight(plan, x, y, {px, pz}); });
    for (u32 j = 0; j < kFine; ++j) {
        for (u32 i = 0; i < kFine; ++i) {
            const u32 a = j * (kFine + 1) + i, b = a + 1, c = a + kFine + 1, d = c + 1;
            out.indices.pushAll(a, c, b), out.indices.pushAll(b, c, d);
        }
    }
}

} // namespace nt::packs::places
