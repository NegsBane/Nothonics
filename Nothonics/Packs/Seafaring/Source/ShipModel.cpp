#include <Nothonics/Packs/Seafaring/ShipModel.h>

#include "ShipShape.h"

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Packs/Seafaring/Looks.h>

namespace nt::packs::seafaring {

using geometry::EditableMesh;
using geometry::Mesh;

namespace {

constexpr Vec3 kUp{0, 1, 0};
constexpr f32 kSides[] = {-1.0f, 1.0f};
constexpr f32 kPlank = 0.09f; // thickness of the hull
constexpr f32 kBeam = 3.15f;  // half the width at the deck
constexpr f32 kRailTop = kDeckHeight + 1.05f, kAftTop = kQuarterdeck + 0.92f, kForeTop = kForecastle + 0.85f;

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

// --- The lines of the hull ----------------------------------------------------------------------------------------------------------
// s runs from the bow (0) to the stern (1). h is 0 at the keel, 1 at the deck, and above that grows by 1 each meter.

f32 keelAt(f32 s) { return -1.75f + 1.15f * square(max(0.0f, 1.0f - s / 0.18f)) + 0.4f * square(max(0.0f, (s - 0.72f) / 0.28f)); }
f32 bowAt(f32 y) { return -10.1f - 0.42f * y; }
f32 sternAt(f32 y) { return 9.5f + 0.22f * y; }
f32 along(f32 z, f32 y) { return (z - bowAt(y)) / (sternAt(y) - bowAt(y)); }

f32 widthAt(f32 s, f32 h) {
    const f32 fore = saturate(s / 0.38f), aft = saturate((s - 0.55f) / 0.45f);
    const f32 plan = pow(sin(kHalfPi * fore), 0.72f) * (1.0f - 0.27f * aft * aft);
    const f32 fullness = s < 0.5f ? lerp(1.55f, 0.6f, smoothstep(0.0f, 1.0f, fore)) : lerp(0.6f, 1.75f, smoothstep(0.0f, 1.0f, aft));
    f32 width = kBeam * plan * pow(sin(kHalfPi * saturate(h)), fullness);
    if (h > 1.0f) width *= 1.0f + (h - 1.0f) * lerp(0.13f, -0.045f, saturate(s / 0.25f)); // wider at the bow, narrower elsewhere
    return max(width, 0.13f);
}
Vec3 hullAt(f32 side, f32 s, f32 h) {
    const f32 keel = keelAt(s), y = h < 1.0f ? keel + (kDeckHeight - keel) * (1.0f - cos(kHalfPi * max(h, 0.0f))) : kDeckHeight + h - 1.0f;
    return {side * widthAt(s, h), y, lerp(bowAt(y), sternAt(y), s)};
}
Vec3 outward(f32 side, f32 s, f32 h) {
    const f32 s0 = max(s - 0.01f, 0.0f), s1 = min(s + 0.01f, 1.0f), h0 = max(h - 0.03f, 0.0f);
    Vec3 n = cross(hullAt(side, s1, h) - hullAt(side, s0, h), hullAt(side, s, h + 0.03f) - hullAt(side, s, h0));
    if (n.x * side < 0.0f) n = -n;
    n.x += side * 1e-5f;
    return normalize(n);
}
f32 heightParam(f32 y) { return 1.0f + y - kDeckHeight; } // above the deck

// --- Building -----------------------------------------------------------------------------------------------------------------------

void paintAll(EditableMesh& mesh, Stuff stuff) {
    for (u32 f = 0; f < mesh.faceCount(); ++f) mesh.setFaceMaterial(f, stuff);
}

// One thing of several closed bodies.
struct Piece {
    EditableMesh mesh;
    Pcg32* random;

    explicit Piece(Pcg32& r) : random(&r) {}
    void add(EditableMesh body, Stuff stuff, Vec3 at = {}, Quat turned = {}) {
        paintAll(body, stuff);
        body.transform(Transform{at, turned, Vec3{1.0f}}.toMat4());
        mesh.append(body);
    }
    void box(Vec3 size, Stuff stuff, Vec3 at, Quat turned = {}) {
        const Vec3 up = size.y >= size.x && size.y >= size.z ? kUp : size.x >= size.z ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
        EditableMesh body = geometry::makeCube(size);
        geometry::projectUvs(body, 0.8f, up);
        const Vec2 shift{random->nextFloat(), random->nextFloat()};
        for (u32 i = 0; i < body.halfEdgeCount(); ++i) body.setUv(i, body.uv(i) + shift);
        add(static_cast<EditableMesh&&>(body), stuff, at, turned);
    }
    // A round one between two points
    void rod(Vec3 a, Vec3 b, f32 ra, f32 rb, Stuff stuff, u32 sides = 10) {
        const f32 size = length(b - a);
        const Vec2 outline[] = {{0, size}, {rb, size}, {ra, 0}, {0, 0}};
        EditableMesh body = geometry::makeLathe(outline, sides);
        for (u32 i = 0; i < body.halfEdgeCount(); ++i) body.setUv(i, {body.uv(i).x * max(1.0f, floor(ra * 6.0f + 0.5f)), body.uv(i).y * size * 0.5f});
        add(static_cast<EditableMesh&&>(body), stuff, a, Quat::fromTo(kUp, (b - a) / size));
    }
    template <usize N>
    void lathe(const Vec2 (&outline)[N], Stuff stuff, Vec3 at, Quat turned = {}, u32 sides = 16) { add(geometry::makeLathe(outline, sides), stuff, at, turned); }
};

struct Yard { // where ships are built
    ShipParts& out;
    ShipPlan& plan;
    Pcg32 random{7};
    ShipPlan::Mending mending = ShipPlan::Mending::Yes; // for the coming parts

    u32 put(const EditableMesh& mesh, f32 strength = 1.0f, f32 skin = 0.0f, f32 smoothing = 0.5f) {
        out.meshes.push(makeUnique<Mesh>(mesh.toMesh(smoothing)));
        geometry::FracturePart part;
        part.mesh = out.meshes.back().get();
        part.strength = strength;
        out.parts.push(part);
        plan.skin.push(skin);
        plan.repairs.push({mending, out.meshes.back()->bounds(), {}, {}, false});
        return out.parts.size() - 1;
    }
    // Where the battens go on the part that was built last
    void face(Vec3 at, Vec3 along_, Vec3 outside, Vec2 half, bool inside = false) {
        ShipPlan::Repair& repair = plan.repairs.back();
        const Vec3 z = normalize(outside), y = normalize(cross(z, along_)), x = cross(y, z);
        repair.how = ShipPlan::Mending::Boards, repair.patch = Transform{at, Quat::fromMat3(Mat3::fromColumns(x, y, z)), Vec3{1.0f}}, repair.size = half, repair.inside = inside;
    }
    u32 put(Piece& piece, f32 strength = 1.0f, f32 smoothing = 0.6f) { return put(piece.mesh, strength, 0.0f, smoothing); }

    // A plank on the hull between two places along it and two heights. `boards` that are painted on it.
    void plank(f32 side, f32 s0, f32 s1, f32 h0, f32 h1, Stuff stuff, f32 boards = 2.0f, f32 thick = kPlank, f32 out_ = 0.0f, f32 skin = 0.0f) {
        const u32 steps = max(2u, static_cast<u32>((s1 - s0) * 26.0f + 0.5f));
        EditableMesh mesh;
        for (u32 i = 0; i <= steps; ++i) {
            const f32 s = lerp(s0, s1, static_cast<f32>(i) / static_cast<f32>(steps));
            const f32 hs[] = {h0, h1};
            for (const f32 h : hs) {
                const Vec3 at = hullAt(side, s, h), n = outward(side, s, h);
                mesh.addVertex(at + n * out_);
                mesh.addVertex(at + n * (out_ - thick));
            }
        }
        const f32 row = floor(random.nextFloat() * 8.0f) / 8.0f, shift = random.nextFloat(), size = length(hullAt(side, s1, h1) - hullAt(side, s0, h1)) / 4.0f;
        const auto at = [&](u32 i, u32 high, u32 inside) { return i * 4 + high * 2 + inside; };
        const auto quad = [&](u32 a, u32 b, u32 c, u32 d, Vec2 ta, Vec2 tb, Vec2 tc, Vec2 td, u32 material, bool smooth) {
            const u32 corners[] = {a, b, c, d}, back[] = {d, c, b, a};
            const Vec2 uvs[] = {ta, tb, tc, td}, uvsBack[] = {td, tc, tb, ta};
            mesh.addFace(side > 0.0f ? Span<const u32>(back) : Span<const u32>(corners), side > 0.0f ? Span<const Vec2>(uvsBack) : Span<const Vec2>(uvs), material, smooth);
        };
        const f32 v0 = row, v1 = row + boards / 8.0f;
        for (u32 i = 0; i < steps; ++i) {
            const f32 u0 = shift + size * static_cast<f32>(i) / static_cast<f32>(steps), u1 = shift + size * static_cast<f32>(i + 1) / static_cast<f32>(steps);
            const auto uv = [&](u32 n, Vec2 usual) { // what is painted on the side goes on from plank to plank
                const Vec3 p = mesh.position(n);
                return stuff == kBand ? Vec2{p.z / kStripeLength, (p.y - kDeckHeight) / kStripeHeight} : usual;
            };
            quad(at(i, 0, 0), at(i + 1, 0, 0), at(i + 1, 1, 0), at(i, 1, 0), uv(at(i, 0, 0), {u0, v0}), uv(at(i + 1, 0, 0), {u1, v0}), uv(at(i + 1, 1, 0), {u1, v1}), uv(at(i, 1, 0), {u0, v1}), stuff, true);
            quad(at(i, 0, 1), at(i, 1, 1), at(i + 1, 1, 1), at(i + 1, 0, 1), {u0, v0}, {u0, v1}, {u1, v1}, {u1, v0}, kSplit, true);
            quad(at(i, 1, 0), at(i + 1, 1, 0), at(i + 1, 1, 1), at(i, 1, 1), {u0, 0.03f}, {u1, 0.03f}, {u1, 0.09f}, {u0, 0.09f}, kSplit, false);
            quad(at(i, 0, 0), at(i, 0, 1), at(i + 1, 0, 1), at(i + 1, 0, 0), {u0, 0.03f}, {u0, 0.09f}, {u1, 0.09f}, {u1, 0.03f}, kSplit, false);
        }
        quad(at(0, 0, 0), at(0, 1, 0), at(0, 1, 1), at(0, 0, 1), {0, 0.02f}, {0.1f, 0.02f}, {0.1f, 0.05f}, {0, 0.05f}, kSplit, false);
        quad(at(steps, 0, 0), at(steps, 0, 1), at(steps, 1, 1), at(steps, 1, 0), {0, 0.02f}, {0, 0.05f}, {0.1f, 0.05f}, {0.1f, 0.02f}, kSplit, false);
        put(mesh, 1.0f, skin, 0.7f);
        const f32 s = (s0 + s1) * 0.5f, h = (h0 + h1) * 0.5f;
        face(hullAt(side, s, h) + outward(side, s, h) * out_, hullAt(side, s1, h) - hullAt(side, s0, h), outward(side, s, h), {0.5f * length(hullAt(side, s1, h) - hullAt(side, s0, h)), 0.5f * length(hullAt(side, s, h1) - hullAt(side, s, h0))}, h0 >= 1.0f);
    }

    // A beam of rectangular section along a path: `wide` along `across`, `high` at a right angle to that.
    u32 beam(Span<const Vec3> path, Vec3 across, f32 wide, f32 high, Stuff stuff, f32 strength = 1.0f) {
        EditableMesh mesh;
        const u32 count = static_cast<u32>(path.size());
        f32 run = random.nextFloat();
        Array<f32> runs;
        for (u32 i = 0; i < count; ++i) {
            const Vec3 ahead = normalize(path[min(i + 1, count - 1)] - path[i > 0 ? i - 1 : 0]);
            const Vec3 x = normalize(across - ahead * dot(across, ahead)) * (wide * 0.5f), y = normalize(cross(ahead, x)) * (high * 0.5f);
            const Vec3 corners[] = {path[i] - x - y, path[i] + x - y, path[i] + x + y, path[i] - x + y};
            for (const Vec3 c : corners) mesh.addVertex(c);
            if (i > 0) run += length(path[i] - path[i - 1]) * 0.7f;
            runs.push(run);
        }
        for (u32 i = 0; i + 1 < count; ++i) {
            for (u32 k = 0; k < 4; ++k) {
                const u32 n = (k + 1) % 4, corners[] = {i * 4 + k, i * 4 + n, i * 4 + 4 + n, i * 4 + 4 + k};
                const f32 low = static_cast<f32>(k) * 0.23f, wideness = k % 2 ? high : wide;
                const Vec2 uvs[] = {{low, runs[i]}, {low + wideness, runs[i]}, {low + wideness, runs[i + 1]}, {low, runs[i + 1]}};
                mesh.addFace(corners, uvs, stuff, true);
            }
        }
        const u32 end = (count - 1) * 4, first[] = {3, 2, 1, 0}, last[] = {end, end + 1, end + 2, end + 3};
        const Vec2 uvs[] = {{0, 0}, {wide, 0}, {wide, high}, {0, high}};
        mesh.addFace(first, uvs, stuff, false);
        mesh.addFace(last, uvs, stuff, false);
        return put(mesh, strength);
    }
    // Along the hull, `in` meters inside of its outer face
    void rail(f32 side, f32 z0, f32 z1, f32 y, f32 wide, f32 high, Stuff stuff, f32 in = 0.05f) {
        const f32 h = heightParam(y), s0 = max(along(z0, y), 0.0f), s1 = min(along(z1, y), 1.0f);
        Vec3 path[9];
        for (u32 i = 0; i < 9; ++i) {
            const f32 s = lerp(s0, s1, static_cast<f32>(i) / 8.0f);
            path[i] = hullAt(side, s, h) - outward(side, s, h) * in;
            path[i].y = y + high * 0.5f - 0.004f;
        }
        beam(path, {1, 0, 0}, wide, high, stuff);
    }

    // Hatches: boards end there. What is left of a board beyond that is built after everything else, so that the numbers of
    // the parts stay as they are.
    struct Hole {
        f32 half, z0, z1; // it reaches as far to the left as to the right
    };
    struct Board {
        f32 y, x0, x1, a, b, inset; // from side to side, and along the ship
        f32 size() const { return (x1 - x0) * (b - a); }
    };
    Array<Board> rest{};
    // The largest part of it comes first.
    void cut(const Board& board, Span<const Hole> holes, Array<Board>& out_) {
        for (const Hole& hole : holes) {
            if (board.x0 > hole.half - 0.01f || board.x1 < -hole.half + 0.01f || board.a > hole.z1 - 0.01f || board.b < hole.z0 + 0.01f) continue;
            const f32 a = max(board.a, hole.z0), b = min(board.b, hole.z1);
            const Board parts[] = {{board.y, board.x0, board.x1, board.a, a, board.inset}, {board.y, board.x0, board.x1, b, board.b, board.inset}, {board.y, board.x0, -hole.half, a, b, board.inset}, {board.y, hole.half, board.x1, a, b, board.inset}};
            for (const Board& part : parts) {
                if (part.x1 - part.x0 > 0.03f && part.b - part.a > 0.03f) cut(part, holes, out_);
            }
            return;
        }
        out_.push(board);
        for (u32 i = out_.size() - 1; i > 0 && out_[i].size() > out_[i - 1].size(); --i) {
            const Board other = out_[i];
            out_[i] = out_[i - 1], out_[i - 1] = other;
        }
    }

    // Boards of a deck whose top is at y, between two places along the ship.
    void boards(f32 y, f32 z0, f32 z1, u32 rows, u32 lengths, Span<const Hole> holes = {}, f32 inset = 0.075f) {
        const f32 half = kBeam - 0.05f, wide = 2.0f * half / static_cast<f32>(rows), size = (z1 - z0) / static_cast<f32>(lengths);
        for (u32 r = 0; r < rows; ++r) {
            const f32 x0 = -half + wide * static_cast<f32>(r), x1 = x0 + wide;
            for (u32 k = 0; k < lengths + r % 2; ++k) {
                const f32 shift = r % 2 && lengths > 1 ? 0.5f : 0.0f;
                if (r % 2 && lengths == 1 && k > 0) continue;
                const f32 a = max(z0, z0 + size * (static_cast<f32>(k) - shift)), b = min(z1, z0 + size * (static_cast<f32>(k) + 1.0f - shift));
                Array<Board> parts;
                cut({y, x0, x1, a, b, inset}, holes, parts);
                for (u32 i = 0; i < parts.size(); ++i) {
                    if (i == 0) board(parts[i]);
                    else rest.push(parts[i]);
                }
            }
        }
    }
    void board(const Board& how) {
        constexpr f32 kThick = 0.07f, kWide = 2.0f * (kBeam - 0.05f) / 9.0f;
        constexpr u32 kSteps = 8;
        Vec2 left[kSteps + 1], right[kSteps + 1];
        u32 count = 0;
        for (u32 i = 0; i <= kSteps; ++i) {
            const f32 z = lerp(how.a, how.b, static_cast<f32>(i) / kSteps), w = hullWidth(how.y, z) - how.inset;
            const f32 l = max(how.x0, -w), r = min(how.x1, w);
            if (r - l < 0.04f) {
                if (count > 0) break;
                continue;
            }
            left[count] = {l, z}, right[count] = {r, z}, ++count;
        }
        if (count < 2) return;
        EditableMesh mesh;
        Array<u32> top, bottom;
        Array<Vec2> uvs, back;
        const f32 row = floor(random.nextFloat() * 8.0f) / 8.0f, along_ = random.nextFloat();
        const auto corner = [&](Vec2 p) {
            top.push(mesh.addVertex({p.x, how.y, p.y}));
            uvs.push({along_ + p.y / 4.0f, row + (p.x - how.x0) / kWide * 3.0f / 8.0f});
        };
        for (u32 i = 0; i < count; ++i) corner(left[i]);
        for (u32 i = count; i-- > 0;) corner(right[i]);
        const u32 n = top.size();
        for (u32 i = 0; i < n; ++i) mesh.addVertex(mesh.position(i) - Vec3{0, kThick, 0});
        for (u32 i = n; i-- > 0;) bottom.push(n + i), back.push(uvs[i]);
        mesh.addFace(top, uvs, kDeck, false);
        mesh.addFace(bottom, back, kSplit, false);
        for (u32 i = 0; i < n; ++i) {
            const u32 next = (i + 1) % n, side[] = {i, n + i, n + next, next};
            const Vec2 sides[] = {uvs[i], uvs[i] + Vec2{0, 0.03f}, uvs[next] + Vec2{0, 0.03f}, uvs[next]};
            mesh.addFace(side, sides, kSplit, false);
        }
        put(mesh);
        const Vec2 middle = (left[0] + right[0] + left[count - 1] + right[count - 1]) * 0.25f;
        face({middle.x, how.y, middle.y}, {0, 0, 1}, kUp, {0.5f * (left[count - 1].y - left[0].y), 0.25f * (right[0].x - left[0].x + right[count - 1].x - left[count - 1].x)});
    }
};

void buildSides(Yard& y) {
    // Below the deck: rows of planks, their ends not above each other
    constexpr u32 kRows = 10, kLengths = 8;
    for (const f32 side : kSides) {
        for (u32 row = 0; row < kRows; ++row) {
            const f32 h0 = 0.04f + 0.96f * static_cast<f32>(row) / kRows, h1 = 0.04f + 0.96f * static_cast<f32>(row + 1) / kRows;
            const f32 shift = row % 2 ? 0.5f : 0.0f;
            for (u32 k = 0; k < kLengths + row % 2; ++k) {
                const f32 s0 = max(0.0f, (static_cast<f32>(k) - shift) / kLengths), s1 = min(1.0f, (static_cast<f32>(k) + 1.0f - shift) / kLengths);
                y.plank(side, s0, s1, h0, h1, row < 7 ? kBottom : kHull, 2.0f, kPlank, 0.0f, kPlank);
            }
        }
        // Thick ones at the waterline of the guns, that protect the side
        for (u32 k = 0; k < 4; ++k) y.plank(side, 0.004f + 0.249f * static_cast<f32>(k), 0.004f + 0.249f * static_cast<f32>(k + 1), 0.945f, 1.035f, kDark, 1.0f, 0.1f, 0.085f);
        // The bulwark, with ports for the guns
        const auto run = [&](f32 z0, f32 z1, f32 low, f32 high, Stuff stuff) {
            const f32 middle = (low + high) * 0.5f;
            y.plank(side, max(along(z0, middle), 0.0f), min(along(z1, middle), 1.0f), heightParam(low), heightParam(high), stuff, high - low > 0.3f ? 2.0f : 1.0f);
        };
        const f32 low = kDeckHeight + 0.38f, high = kDeckHeight + 0.9f;
        const f32 cuts[] = {-12.0f, -7.6f, -4.0f, 0.0f, 4.0f, 7.0f, 12.0f};
        for (u32 k = 0; k < 6; ++k) run(cuts[k], cuts[k + 1], kDeckHeight, low, kBand), run(cuts[k], cuts[k + 1], high, kRailTop, kBand);
        f32 from = -12.0f;
        for (u32 g = 0; g < kGuns / 2; ++g) {
            const f32 z = y.plan.guns[g].at.z;
            run(from, z - 0.36f, low, high, kBand);
            from = z + 0.36f;
        }
        run(from, 4.0f, low, high, kBand), run(4.0f, 7.0f, low, high, kBand), run(7.0f, 12.0f, low, high, kBand);
        // The castles
        const f32 aft[] = {kRailTop, kRailTop + 0.7f, kRailTop + 1.3f, kAftTop};
        for (u32 k = 0; k < 3; ++k) {
            run(kQuarterFront, 7.0f, aft[k], aft[k + 1], k == 1 ? kPaint : kHull);
            run(7.0f, 12.0f, aft[k], aft[k + 1], k == 1 ? kPaint : kHull);
        }
        run(-14.0f, -9.0f, kRailTop, kForeTop, kHull), run(-9.0f, kForecastleEnd, kRailTop, kForeTop, kHull);
        // Rails
        y.rail(side, kForecastleEnd - 0.05f, -3.0f, kRailTop, 0.26f, 0.09f, kDark), y.rail(side, -3.0f, 0.6f, kRailTop, 0.26f, 0.09f, kDark), y.rail(side, 0.6f, kQuarterFront + 0.05f, kRailTop, 0.26f, 0.09f, kDark);
        y.rail(side, kQuarterFront - 0.06f, 7.0f, kAftTop, 0.26f, 0.1f, kGold), y.rail(side, 7.0f, 12.0f, kAftTop, 0.26f, 0.1f, kGold);
        y.rail(side, -14.0f, -9.0f, kForeTop, 0.26f, 0.1f, kGold), y.rail(side, -9.0f, kForecastleEnd + 0.06f, kForeTop, 0.26f, 0.1f, kGold);
        // A line of gold along the side, below the castles
        y.rail(side, -14.0f, -2.0f, kDeckHeight + 0.26f, 0.07f, 0.06f, kGold, -0.03f), y.rail(side, -2.0f, 12.0f, kDeckHeight + 0.26f, 0.07f, 0.06f, kGold, -0.03f);
    }
}

void buildBones(Yard& y) {
    // Keel, stem and sternpost
    y.mending = ShipPlan::Mending::No;
    Vec3 path[7];
    const auto line = [&](f32 s0, f32 s1, f32 below) {
        for (u32 i = 0; i < 7; ++i) {
            const f32 s = lerp(s0, s1, static_cast<f32>(i) / 6.0f), k = keelAt(s) - below;
            path[i] = {0, k, lerp(bowAt(k), sternAt(k), s)};
        }
        y.beam(path, {1, 0, 0}, 0.3f, 0.36f, kBottom, 2.0f);
    };
    line(0.02f, 0.35f, 0.08f), line(0.35f, 0.68f, 0.08f), line(0.68f, 1.0f, 0.08f);
    for (u32 i = 0; i < 7; ++i) {
        const f32 h = lerp(-0.95f, 1.55f, static_cast<f32>(i) / 6.0f);
        path[i] = {0, h, bowAt(h) - 0.06f};
    }
    y.beam(path, {1, 0, 0}, 0.3f, 0.34f, kHull, 2.0f);
    for (u32 i = 0; i < 7; ++i) {
        const f32 h = lerp(1.5f, 3.25f, static_cast<f32>(i) / 6.0f), t = static_cast<f32>(i) / 6.0f;
        path[i] = {0, h, bowAt(h) - 0.08f - 0.75f * t * t};
    }
    y.beam(path, {1, 0, 0}, 0.26f, 0.42f, kHull, 2.0f);
    for (u32 i = 0; i < 7; ++i) {
        const f32 h = lerp(-1.4f, 1.3f, static_cast<f32>(i) / 6.0f);
        path[i] = {0, h, sternAt(h) + 0.12f};
    }
    y.plan.rudderPart = y.beam(path, {1, 0, 0}, 0.24f, 0.24f, kHull, 2.0f);
    // Ribs, and the beams that carry the deck
    y.mending = ShipPlan::Mending::Yes;
    for (u32 k = 0; k < 6; ++k) {
        const f32 z = -7.4f + 2.9f * static_cast<f32>(k);
        for (const f32 side : kSides) {
            for (u32 part = 0; part < 2; ++part) {
                Vec3 rib[6];
                for (u32 i = 0; i < 6; ++i) {
                    const f32 h = lerp(part ? 0.5f : 0.06f, part ? 0.97f : 0.5f, static_cast<f32>(i) / 5.0f), s = along(z, 0.0f);
                    rib[i] = hullAt(side, s, h) - outward(side, s, h) * (kPlank + 0.065f);
                }
                y.beam(rib, {0, 0, 1}, 0.16f, 0.14f, kTimber, 1.5f);
            }
        }
        const f32 w = hullWidth(kDeckHeight - 0.15f, z) - 0.1f;
        const Vec3 across[] = {{-w, kDeckHeight - 0.12f, z}, {w, kDeckHeight - 0.12f, z}}; // flat: there are heads below them
        y.beam(across, {0, 0, 1}, 0.18f, 0.1f, kTimber, 1.5f);
    }
    for (u32 k = 0; k < 3; ++k) {
        const f32 z = 4.8f + 2.0f * static_cast<f32>(k), w = hullWidth(kQuarterdeck - 0.15f, z) - 0.1f;
        const Vec3 across[] = {{-w, kQuarterdeck - 0.12f, z}, {w, kQuarterdeck - 0.12f, z}};
        y.beam(across, {0, 0, 1}, 0.18f, 0.1f, kTimber, 1.5f);
    }
}

void buildStern(Yard& y) {
    // Boards across, along the lines of the sides
    constexpr f32 kEdges[] = {-1.33f, -0.85f, -0.35f, 0.15f, 0.7f, kDeckHeight, 1.95f, 3.2f, 3.5f, kAftTop};
    for (u32 k = 0; k + 1 < 10; ++k) {
        const auto param = [](f32 at) {
            const f32 keel = keelAt(1.0f);
            return at >= kDeckHeight ? heightParam(at) : acos(clamp(1.0f - (at - keel) / (kDeckHeight - keel), -1.0f, 1.0f)) / kHalfPi;
        };
        const Vec3 a = hullAt(1, 1, param(kEdges[k])), b = hullAt(1, 1, param(kEdges[k + 1]));
        const Vec3 corners[] = {{-a.x, a.y, a.z}, {a.x, a.y, a.z}, {b.x, b.y, b.z}, {-b.x, b.y, b.z}};
        EditableMesh mesh;
        for (const Vec3 c : corners) mesh.addVertex(c + Vec3{0, 0, 0.06f});
        for (const Vec3 c : corners) mesh.addVertex(c - Vec3{0, 0, 0.05f});
        const f32 row = static_cast<f32>(k % 4) * 0.25f, high = 0.25f;
        const auto quad = [&](u32 p, u32 q, u32 r, u32 s, u32 stuff) {
            const u32 list[] = {p, q, r, s};
            const auto uv = [&](u32 i) { return Vec2{mesh.position(i).x / 4.0f + 0.5f, row + (i % 4 > 1 ? high : 0.0f)}; };
            const Vec2 uvs[] = {uv(p), uv(q), uv(r), uv(s)};
            mesh.addFace(list, uvs, stuff, false);
        };
        const u32 stuff = k < 3 ? kBottom : k == 6 || k == 8 ? kPaint : kHull;
        quad(0, 1, 2, 3, stuff), quad(5, 4, 7, 6, kSplit), quad(1, 0, 4, 5, kSplit), quad(3, 2, 6, 7, kSplit), quad(2, 1, 5, 6, kSplit), quad(0, 3, 7, 4, kSplit);
        y.put(mesh, 1.0f, k < 5 ? 0.11f : 0.0f);
        const Vec3 up = normalize(b - a - Vec3{b.x - a.x, 0, 0});
        y.face(Vec3{0, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f + 0.06f}, {1, 0, 0}, cross(Vec3{1, 0, 0}, up), {0.45f * (a.x + b.x), 0.5f * length(b - a)});
    }
    // The great windows
    const f32 lean = atan(0.22f);
    for (u32 k = 0; k < 5; ++k) {
        Piece window(y.random);
        const f32 x = (static_cast<f32>(k) - 2.0f) * 0.82f;
        const Quat turned = about({1, 0, 0}, lean);
        const Vec3 at{x, 2.58f, sternAt(2.58f) + 0.09f};
        const auto place = [&](Vec3 p) { return at + turned.rotate(p); };
        window.box({0.6f, 0.86f, 0.2f}, kGlass, place({0, 0, -0.08f}), turned); // through the boards: it is seen in the cabin, too
        window.box({0.7f, 0.07f, 0.12f}, kGold, place({0, 0.44f, 0.02f}), turned), window.box({0.7f, 0.07f, 0.12f}, kGold, place({0, -0.44f, 0.02f}), turned);
        for (const f32 side : kSides) window.box({0.07f, 0.9f, 0.1f}, kGold, place({side * 0.32f, 0, 0.02f}), turned);
        window.box({0.025f, 0.84f, 0.24f}, kDark, place({0, 0, -0.08f}), turned);
        for (const f32 side : kSides) window.box({0.6f, 0.025f, 0.24f}, kDark, place({0, side * 0.14f, -0.08f}), turned);
        y.put(window);
    }
    Piece shelf(y.random);
    const f32 w = hullWidth(1.8f, 9.0f);
    shelf.box({2.0f * w + 0.2f, 0.12f, 0.3f}, kGold, {0, 1.98f, sternAt(1.98f) + 0.16f});
    for (u32 k = 0; k < 6; ++k) shelf.lathe({{0, 0.0f}, {0.09f, -0.04f}, {0.06f, -0.2f}, {0.03f, -0.34f}, {0, -0.36f}}, kGold, {(static_cast<f32>(k) - 2.5f) * 0.82f, 1.93f, sternAt(1.76f) + 0.14f}, {}, 10);
    y.put(shelf);
    Piece top(y.random);
    top.box({2.0f * hullWidth(kAftTop, 9.5f) + 0.3f, 0.12f, 0.3f}, kGold, {0, kAftTop + 0.05f, sternAt(kAftTop) - 0.02f});
    // A crest with a sun in the middle
    top.lathe({{0, 0.07f}, {0.2f, 0.06f}, {0.26f, 0.0f}, {0, 0}}, kGold, {0, 4.0f, sternAt(4.0f) + 0.06f}, about({1, 0, 0}, kHalfPi - 0.2f), 20);
    for (u32 k = 0; k < 12; ++k) {
        const f32 a = kTwoPi * static_cast<f32>(k) / 12.0f;
        top.box({0.05f, 0.22f, 0.03f}, kGold, {sin(a) * 0.36f, 4.0f + cos(a) * 0.36f, sternAt(4.0f) + 0.08f + 0.2f * cos(a) * 0.36f}, about({0, 0, 1}, -a));
    }
    y.put(top);
    for (u32 k = 0; k < 2; ++k) {
        Piece lantern(y.random);
        const Vec3 at{kSides[k] * 1.75f, kAftTop + 0.1f, sternAt(kAftTop)};
        lantern.rod(at, at + Vec3{0, 0.5f, 0.12f}, 0.045f, 0.035f, kIron, 8);
        const Vec3 cup = at + Vec3{0, 0.5f, 0.12f};
        lantern.lathe({{0, 0.42f}, {0.11f, 0.4f}, {0.17f, 0.3f}, {0.14f, 0.04f}, {0, 0.02f}}, kGlass, cup, {}, 8);
        lantern.lathe({{0, 0.66f}, {0.03f, 0.62f}, {0.05f, 0.54f}, {0.2f, 0.42f}, {0.19f, 0.39f}, {0, 0.39f}}, kGold, cup, {}, 8);
        lantern.lathe({{0, 0.05f}, {0.16f, 0.05f}, {0.17f, 0.01f}, {0.06f, -0.06f}, {0, -0.06f}}, kGold, cup, {}, 8);
        for (u32 i = 0; i < 8; ++i) {
            const f32 a = kTwoPi * (static_cast<f32>(i) + 0.0f) / 8.0f;
            lantern.rod(cup + Vec3{cos(a) * 0.145f, 0.04f, sin(a) * 0.145f}, cup + Vec3{cos(a) * 0.178f, 0.4f, sin(a) * 0.178f}, 0.01f, 0.01f, kGold, 4);
        }
        y.put(lantern);
        y.plan.lanterns[k] = cup + Vec3{0, 0.22f, 0};
    }
    y.plan.rudder = {0, 1.0f, sternAt(1.0f) + 0.3f};
}

// The hatches on the deck; the second one is the companionway.
struct Hatch {
    f32 z0, z1;
};
constexpr Hatch kHatches[] = {{-5.55f, -4.64f}, {kStairFront, kStairBack}, {1.18f, 2.22f}}; // their edges lie where boards end, else short ones are left
constexpr f32 kStairHolds = 5.0f; // how strong they are: whoever climbs over them pushes against them when the ship rolls
constexpr f32 kCoaming = 0.09f, kLining = 0.14f; // around them: how thick, and how far down

// The side of a hatch, with a rail for those who would fall in
void coaming(Piece& piece, Vec3 a, Vec3 b, bool railed, f32 down = kLining) {
    const Vec3 way = b - a, middle = (a + b) * 0.5f;
    const bool aside = abs(way.x) > abs(way.z);
    const auto lying = [&](f32 wide, f32 high) { return aside ? Vec3{abs(way.x), high, wide} : Vec3{wide, high, abs(way.z)}; };
    piece.box(lying(kCoaming, 0.2f + down), kDark, {middle.x, kDeckHeight + 0.1f - 0.5f * down, middle.z});
    if (!railed) return;
    piece.box(lying(0.08f, 0.07f), kTimber, {middle.x, kDeckHeight + 0.95f, middle.z});
    const u32 posts = aside ? 2 : 4;
    for (u32 i = 0; i < posts; ++i) {
        const Vec3 at = nt::lerp(a, b, 0.02f + 0.96f * static_cast<f32>(i) / static_cast<f32>(posts - 1));
        piece.box({0.06f, 0.74f, 0.06f}, kTimber, {at.x, kDeckHeight + 0.56f, at.z});
    }
}

// An upright wall across the ship, of any shape without dents: seen from the stern, counterclockwise
void slab(Piece& piece, Span<const Vec2> outline, f32 z, f32 thick, Stuff stuff) {
    EditableMesh mesh;
    const u32 n = static_cast<u32>(outline.size());
    for (u32 back = 0; back < 2; ++back) {
        for (const Vec2 p : outline) mesh.addVertex({p.x, p.y, z + (back ? -0.5f : 0.5f) * thick});
    }
    Array<u32> front, back;
    Array<Vec2> uvs, backUvs;
    const auto uv = [&](Vec2 p) { return Vec2{p.y * 0.6f, p.x * 0.6f}; };
    for (u32 i = 0; i < n; ++i) front.push(i), uvs.push(uv(outline[i]));
    for (u32 i = n; i-- > 0;) back.push(n + i), backUvs.push(uv(outline[i]));
    mesh.addFace(front, uvs, stuff, false), mesh.addFace(back, backUvs, stuff, false);
    for (u32 i = 0; i < n; ++i) {
        const u32 next = (i + 1) % n, side[] = {i, n + i, n + next, next};
        const Vec2 sides[] = {uv(outline[i]), uv(outline[i]) + Vec2{0, 0.03f}, uv(outline[next]) + Vec2{0, 0.03f}, uv(outline[next])};
        mesh.addFace(side, sides, stuff, false);
    }
    piece.add(static_cast<EditableMesh&&>(mesh), stuff);
}
// From x (not below 0) out to the hull, at the right or left side. The hull's ribs reach a little into it.
void slabToHull(Piece& piece, f32 side, f32 x, f32 y0, f32 y1, f32 z, f32 thick, Stuff stuff) {
    constexpr u32 kSteps = 6;
    Vec2 outline[kSteps + 3];
    outline[0] = {side * x, y0}, outline[kSteps + 2] = {side * x, y1};
    for (u32 i = 0; i <= kSteps; ++i) {
        const f32 y = lerp(y0, y1, static_cast<f32>(i) / kSteps);
        outline[i + 1] = {side * (hullWidth(y, z) - 0.1f), y};
    }
    if (side < 0.0f) {
        for (u32 i = 0; i < (kSteps + 3) / 2; ++i) {
            const Vec2 other = outline[i];
            outline[i] = outline[kSteps + 2 - i], outline[kSteps + 2 - i] = other;
        }
    }
    slab(piece, outline, z, thick, stuff);
}

void buildDecks(Yard& y) {
    Yard::Hole holes[3];
    for (u32 i = 0; i < 3; ++i) holes[i] = {kStairHalf, kHatches[i].z0, kHatches[i].z1};
    holes[1].z0 = holes[0].z1; // no board is as short as what lies between them: the sill of the stair is there
    y.boards(kDeckHeight, -9.9f, 9.5f, 9, 4, holes);
    y.boards(kQuarterdeck, kQuarterFront - 0.12f, 9.9f, 9, 2);
    y.boards(kForecastle, -10.6f, kForecastleEnd + 0.12f, 9, 1);

    // Walls below the higher decks, with doors
    const f32 fore = hullWidth(1.8f, kForecastleEnd) - 0.14f;
    constexpr f32 kWallTop = kQuarterdeck - 0.073f, kDoorTop = kDeckHeight + kDoorHigh, kSeam = 1.75f; // between two boards
    for (u32 k = 0; k < 6; ++k) {
        const f32 side = k < 3 ? -1.0f : 1.0f, z = kQuarterFront + 0.02f;
        Piece board(y.random);
        if (k == 2 || k == 3) { // above the door
            board.box({kDoorWide - 0.004f, kWallTop - kDoorTop, 0.08f}, kPaint, {side * kDoorWide * 0.5f, (kWallTop + kDoorTop) * 0.5f, z});
            board.box({kDoorWide - 0.004f, 0.05f, 0.14f}, kGold, {side * kDoorWide * 0.5f, kDoorTop + 0.027f, z});
            y.plan.doors[k - 2] = {{side * kDoorWide, kDeckHeight, z}, side, y.put(board)};
            continue;
        }
        if (k == 0 || k == 5) slabToHull(board, side, kSeam + 0.005f, kDeckHeight + 0.002f, kWallTop, z, 0.08f, kPaint);
        else {
            board.box({kSeam - kDoorWide - 0.005f, kWallTop - kDeckHeight - 0.002f, 0.08f}, kPaint, {side * (kSeam + kDoorWide) * 0.5f, (kWallTop + kDeckHeight) * 0.5f, z});
            board.box({0.07f, kDoorHigh, 0.12f}, kGold, {side * (kDoorWide + 0.04f), kDeckHeight + 0.003f + kDoorHigh * 0.5f, z}); // the post of the door
        }
        y.put(board);
        y.face({side * (k == 0 || k == 5 ? 2.2f : 1.3f), (kQuarterdeck + kDeckHeight) * 0.5f, z - 0.04f}, kUp, {0, 0, -1}, {1.05f, 0.45f});
    }
    for (u32 k = 0; k < 5; ++k) {
        const f32 wide = 2.0f * fore / 5.0f, x = -fore + wide * (static_cast<f32>(k) + 0.5f);
        Piece board(y.random);
        board.box({wide - 0.01f, kForecastle - kDeckHeight - 0.075f, 0.08f}, kPaint, {x, (kForecastle + kDeckHeight) * 0.5f - 0.035f, kForecastleEnd - 0.02f});
        y.put(board);
    }

    // Stairs. What walks on them walks on a slope.
    const auto stairs = [&](f32 x, f32 z, f32 rise, u32 steps, f32 way, f32 wide, f32 deep) {
        Piece flight(y.random);
        const f32 high = rise / static_cast<f32>(steps);
        for (u32 i = 0; i + 1 < steps; ++i) {
            const f32 top = high * static_cast<f32>(i + 1), at = z - way * deep * (static_cast<f32>(steps - 1 - i) - 0.5f);
            flight.box({wide, 0.05f, deep + 0.03f}, kDeck, {x, kDeckHeight + top - 0.025f, at});
            flight.box({wide - 0.06f, top - 0.05f, deep - 0.004f}, kDark, {x, kDeckHeight + (top - 0.05f) * 0.5f, at + way * 0.02f});
        }
        y.put(flight, 1.0f, 0.3f);
    };
    for (const f32 side : kSides) stairs(side * 1.95f, kQuarterFront - 0.06f, kQuarterdeck - kDeckHeight, 9, 1.0f, 0.95f, 0.28f);
    stairs(0.0f, kForecastleEnd + 0.06f, kForecastle - kDeckHeight, 4, -1.0f, 1.2f, 0.29f);

    // Railings at the edge of the higher decks
    const auto railing = [&](f32 x0, f32 x1, f32 height, f32 z) {
        Piece rail(y.random);
        rail.box({x1 - x0, 0.07f, 0.14f}, kGold, {(x0 + x1) * 0.5f, height + 0.83f, z});
        rail.box({x1 - x0, 0.05f, 0.12f}, kDark, {(x0 + x1) * 0.5f, height + 0.025f, z});
        const u32 count = max(2u, static_cast<u32>((x1 - x0) / 0.24f));
        for (u32 i = 0; i < count; ++i) {
            const f32 x = lerp(x0 + 0.06f, x1 - 0.06f, static_cast<f32>(i) / static_cast<f32>(count - 1));
            rail.lathe({{0, 0.8f}, {0.03f, 0.79f}, {0.022f, 0.66f}, {0.05f, 0.34f}, {0.045f, 0.2f}, {0.025f, 0.12f}, {0.04f, 0.04f}, {0, 0.04f}}, kPaint, {x, height, z}, {}, 8);
        }
        y.put(rail);
    };
    railing(-1.42f, 0.0f, kQuarterdeck, kQuarterFront - 0.04f), railing(0.0f, 1.42f, kQuarterdeck, kQuarterFront - 0.04f);
    railing(-fore, -0.65f, kForecastle, kForecastleEnd + 0.04f), railing(0.65f, fore, kForecastle, kForecastleEnd + 0.04f);

    // Hatches with gratings, that light falls through. Of the companionway this is only the left side: somebody has to fit
    // into the hole, and parts have no dents for those who bump into them.
    for (const Hatch& hole : kHatches) {
        Piece hatch(y.random);
        const f32 deep = hole.z1 - hole.z0 + kCoaming, wide = 2.0f * kStairHalf + kCoaming + 0.01f, z = (hole.z0 + hole.z1) * 0.5f;
        if (hole.z0 == kStairFront) {
            coaming(hatch, {-0.5f * wide, 0, hole.z0 - kCoaming}, {-0.5f * wide, 0, hole.z1 + kCoaming}, true);
            y.put(hatch, kStairHolds);
            continue;
        }
        for (const f32 side : kSides) {
            coaming(hatch, {side * wide * 0.5f, 0, z - deep * 0.5f}, {side * wide * 0.5f, 0, z + deep * 0.5f}, false);
            coaming(hatch, {-wide * 0.5f, 0, z + side * deep * 0.5f}, {wide * 0.5f, 0, z + side * deep * 0.5f}, false);
        }
        for (u32 i = 1; i < 8; ++i) hatch.box({0.05f, 0.05f, deep}, kTimber, {-wide * 0.5f + wide * static_cast<f32>(i) / 8.0f, kDeckHeight + 0.17f, z});
        for (u32 i = 1; i < 7; ++i) hatch.box({wide, 0.04f, 0.05f}, kTimber, {0, kDeckHeight + 0.18f, z - deep * 0.5f + deep * static_cast<f32>(i) / 7.0f});
        y.put(hatch, kStairHolds);
    }
}

void buildMasts(Yard& y) {
    y.mending = ShipPlan::Mending::No;
    struct Look {
        f32 z, deck, joint, top, radius;
    };
    constexpr Look kLooks[kMasts] = {{-7.6f, kForecastle, 8.0f, 13.0f, 0.2f}, {-0.35f, kDeckHeight, 8.8f, 14.8f, 0.23f}, {6.75f, kQuarterdeck, 8.7f, 12.0f, 0.16f}};
    for (u32 m = 0; m < kMasts; ++m) {
        const Look& look = kLooks[m];
        ShipPlan::Mast& mast = y.plan.masts[m];
        mast.foot = {0, look.deck, look.z}, mast.joint = look.joint, mast.top = look.top, mast.radius = look.radius;
        const f32 split = look.deck + 0.9f, r = look.radius;
        Piece foot(y.random);
        foot.rod({0, keelAt(along(look.z, -1.0f)) + 0.05f, look.z}, {0, split, look.z}, r * 1.04f, r, kTimber, 14);
        foot.lathe({{0, 0.14f}, {r + 0.05f, 0.14f}, {r + 0.14f, 0.0f}, {0, 0}}, kDark, {0, look.deck, look.z}, {}, 14);
        y.put(foot, 2.0f);
        Piece lower(y.random);
        lower.rod({0, split, look.z}, {0, look.joint, look.z}, r, r * 0.82f, kTimber, 14);
        for (u32 i = 0; i < 4; ++i) { // iron around it
            const f32 at = lerp(split + 0.4f, look.joint - 0.5f, static_cast<f32>(i) / 3.0f);
            lower.lathe({{0, 0.06f}, {r + 0.012f, 0.06f}, {r + 0.012f, 0.0f}, {0, 0}}, kIron, {0, at, look.z}, {}, 14);
        }
        mast.lower = y.put(lower, 1.4f);
        // The top: a round platform that carries the upper mast
        Piece top(y.random);
        const f32 wide = m == 1 ? 0.95f : 0.65f;
        top.lathe({{0, 0.0f}, {wide, 0.0f}, {wide, -0.07f}, {r + 0.1f, -0.32f}, {0, -0.34f}}, kDark, {0, look.joint, look.z}, {}, 16);
        for (u32 i = 0; i < 12; ++i) {
            const f32 a = kTwoPi * static_cast<f32>(i) / 12.0f;
            const Vec3 at{cos(a) * (wide - 0.04f), look.joint - 0.01f, look.z + sin(a) * (wide - 0.04f)};
            if (m == 1) top.rod(at, at + Vec3{0, 0.72f, 0}, 0.022f, 0.022f, kTimber, 6);
        }
        if (m == 1) {
            EditableMesh ring = geometry::makeTorus(wide - 0.04f, 0.035f, 24, 8);
            top.add(static_cast<EditableMesh&&>(ring), kDark, {0, look.joint + 0.74f, look.z});
        }
        y.put(top, 1.4f);
        Piece upper(y.random);
        upper.rod({0, look.joint - 0.01f, look.z}, {0, look.top, look.z}, r * 0.72f, r * 0.36f, kTimber, 12);
        upper.lathe({{0, 0.16f}, {0.07f, 0.13f}, {0.1f, 0.06f}, {0.06f, 0.0f}, {0, 0}}, kGold, {0, look.top - 0.02f, look.z}, {}, 12);
        mast.upper = y.put(upper, 1.2f);
    }
    // The bowsprit
    const Vec3 heel{0, 2.55f, -8.6f}, tip{0, 4.6f, -15.0f};
    const Vec3 middle = nt::lerp(heel, tip, 0.55f);
    Piece inner(y.random), outer(y.random);
    inner.rod(heel, middle, 0.19f, 0.15f, kTimber, 12);
    inner.box({0.62f, 0.62f, 0.3f}, kDark, {0, kForecastle + 0.3f, heel.z}); // it stands on the deck, and lies on the stem
    inner.box({0.22f, 0.95f, 0.34f}, kDark, {0, 3.05f, -11.5f});
    const f32 lashed[] = {-0.13f, 0.0f, 0.13f};
    for (const f32 at : lashed) inner.lathe({{0, 0.035f}, {0.21f, 0.03f}, {0.21f, -0.03f}, {0, -0.035f}}, kRope, nt::lerp(heel, tip, 0.45f + at * 0.15f), Quat::fromTo(kUp, normalize(tip - heel)), 12);
    outer.rod(middle, tip, 0.15f, 0.08f, kTimber, 12);
    outer.lathe({{0, 0.05f}, {0.17f, 0.04f}, {0.17f, -0.04f}, {0, -0.05f}}, kIron, middle, Quat::fromTo(kUp, normalize(tip - heel)), 12);
    y.put(inner, 2.0f);
    const u32 sprit = y.put(outer, 1.4f);

    const ShipPlan::Mast(&masts)[kMasts] = y.plan.masts;
    const auto square = [&](u32 index, u32 mast, u32 part, f32 height, f32 half, f32 foot, f32 drop) {
        ShipPlan::SailSpot& spot = y.plan.sails[index];
        spot.mast = mast, spot.part = part, spot.yard = half;
        spot.pivot = {0, height, masts[mast].foot.z - masts[mast].radius - 0.22f};
        spot.corners[0] = {-half * 0.93f, -0.08f, 0}, spot.corners[1] = {half * 0.93f, -0.08f, 0};
        spot.corners[2] = {-foot, -drop, -0.15f}, spot.corners[3] = {foot, -drop, -0.15f};
        spot.columns = 13, spot.rows = 9;
    };
    square(0, 0, masts[0].lower, 7.5f, 3.5f, 3.5f, 3.75f);
    square(1, 0, masts[0].upper, 11.7f, 2.4f, 3.2f, 3.7f);
    square(2, 1, masts[1].lower, 8.2f, 4.2f, 4.2f, 4.5f);
    square(3, 1, masts[1].upper, 13.3f, 2.8f, 3.9f, 4.6f);
    // Behind the mizzenmast, between a gaff and a boom; and one between the foremast and the bowsprit
    ShipPlan::SailSpot& mizzen = y.plan.sails[4];
    mizzen.mast = 2, mizzen.part = masts[2].lower, mizzen.square = false;
    mizzen.pivot = {0, 8.3f, masts[2].foot.z + 0.2f};
    mizzen.corners[0] = {0, 0, 0}, mizzen.corners[1] = {0, 1.7f, 3.6f}, mizzen.corners[2] = {0, -2.45f, 0}, mizzen.corners[3] = {0, -2.2f, 4.5f};
    mizzen.columns = 9, mizzen.rows = 8;
    ShipPlan::SailSpot& jib = y.plan.sails[5];
    jib.mast = 0, jib.part = sprit, jib.square = false;
    jib.pivot = nt::lerp(heel, tip, 0.93f) + Vec3{0, 0.18f, 0};
    const Vec3 peak = Vec3{0, 10.3f, masts[0].foot.z - 0.5f} - jib.pivot;
    jib.corners[0] = peak - Vec3{0, 0.25f, 0.12f}, jib.corners[1] = peak, jib.corners[2] = {0, 0, 0}, jib.corners[3] = Vec3{0, 4.3f, -9.0f} - jib.pivot;
    jib.columns = 7, jib.rows = 11;
    y.plan.flags[0] = {0, masts[1].top + 0.05f, masts[1].foot.z}, y.plan.flags[1] = {0, kAftTop + 0.1f, sternAt(kAftTop)};
    Piece staff(y.random);
    staff.rod(y.plan.flags[1], y.plan.flags[1] + Vec3{0, 2.3f, 0.75f}, 0.05f, 0.03f, kTimber, 8);
    y.put(staff);
}

void buildFittings(Yard& y) {
    // Carriages of the guns, fixed to the deck: the barrel runs back on them
    for (ShipPlan::Gun& gun : y.plan.guns) {
        Piece carriage(y.random);
        const f32 s = gun.side, x = gun.at.x, z = gun.at.z;
        const auto at = [&](f32 out, f32 up, f32 aside) { return Vec3{x + s * out, kDeckHeight + up, z + aside}; };
        for (const f32 side : kSides) {
            carriage.box({1.15f, 0.12f, 0.1f}, kCarriage, at(-0.12f, 0.27f, side * 0.21f));
            carriage.box({0.85f, 0.12f, 0.1f}, kCarriage, at(-0.02f, 0.39f, side * 0.21f));
            carriage.box({0.5f, 0.12f, 0.1f}, kCarriage, at(0.08f, 0.51f, side * 0.21f));
            for (u32 i = 0; i < 2; ++i) {
                const Vec3 hub = at(i ? 0.28f : -0.5f, 0.13f, side * 0.33f);
                carriage.lathe({{0, 0.045f}, {0.06f, 0.045f}, {0.13f, 0.035f}, {0.13f, -0.035f}, {0, -0.035f}}, kDark, hub, about({1, 0, 0}, side * kHalfPi), 14);
            }
        }
        for (u32 i = 0; i < 2; ++i) carriage.box({0.12f, 0.12f, 0.62f}, kIron, at(i ? 0.28f : -0.5f, 0.14f, 0));
        carriage.box({0.7f, 0.06f, 0.36f}, kCarriage, at(-0.15f, 0.26f, 0));
        y.mending = ShipPlan::Mending::No;
        gun.part = y.put(carriage, 1.0f, 0.4f);
        y.mending = ShipPlan::Mending::Yes;
        // The lid of the port, open
        Piece lid(y.random);
        const f32 w = hullWidth(kDeckHeight + 0.95f, z);
        const Quat open = about({0, 0, 1}, s * 0.25f);
        lid.box({0.56f, 0.06f, 0.7f}, kPaint, {s * (w + 0.27f), kDeckHeight + 1.01f, z}, open);
        lid.box({0.5f, 0.02f, 0.62f}, kDark, {s * (w + 0.27f), kDeckHeight + 0.97f, z}, open);
        y.put(lid);
    }
    // Balls in racks, barrels and crates, tied down
    for (const f32 side : kSides) {
        Piece rack(y.random);
        const f32 z = 0.0f, x = side * (hullWidth(kDeckHeight + 0.3f, z) - 0.3f);
        rack.box({0.2f, 0.1f, 0.9f}, kDark, {x, kDeckHeight + 0.05f, z});
        for (u32 i = 0; i < 5; ++i) rack.add(geometry::makeIcoSphere(0.085f, 2), kIron, {x, kDeckHeight + 0.15f, z - 0.36f + 0.18f * static_cast<f32>(i)});
        y.put(rack, 1.0f, 0.9f);
    }
    const auto barrel = [&](Vec3 at, Quat turned, f32 size) {
        Piece cask(y.random);
        const f32 r = 0.25f * size, h = 0.72f * size;
        cask.lathe({{0, h - 0.03f}, {r * 0.78f, h - 0.03f}, {r * 0.8f, h}, {r * 0.86f, h}, {r, h * 0.5f}, {r * 0.86f, 0}, {r * 0.8f, 0}, {0, 0.0f}}, kTimber, at, turned, 14);
        const f32 hoops[] = {0.1f, 0.27f, 0.68f, 0.85f};
        for (const f32 t : hoops) {
            const f32 wide = lerp(r, r * 0.86f, square(2.0f * t - 1.0f)) + 0.008f;
            cask.lathe({{0, 0.025f}, {wide, 0.025f}, {wide, -0.025f}, {0, -0.025f}}, kIron, at + turned.rotate({0, h * t, 0}), turned, 14);
        }
        y.put(cask, 0.5f, 0.6f);
    };
    barrel({-1.5f, kDeckHeight, -5.9f}, {}, 1.0f), barrel({-2.05f, kDeckHeight, -5.95f}, {}, 1.0f), barrel({1.18f, kDeckHeight, 4.2f}, {}, 0.95f); // beside the door
    Piece crate(y.random);
    crate.box({0.7f, 0.6f, 0.7f}, kDeck, {1.7f, kDeckHeight + 0.3f, -5.95f}, about(kUp, 0.15f));
    for (const f32 side : kSides) crate.box({0.74f, 0.08f, 0.74f}, kDark, {1.7f, kDeckHeight + 0.3f + side * 0.25f, -5.95f}, about(kUp, 0.15f));
    y.put(crate, 0.5f);
    // The stand of the wheel, and the compass before it
    y.plan.helm = {0, kQuarterdeck + 0.98f, 5.5f};
    Piece stand(y.random);
    for (const f32 side : kSides) {
        const f32 z = y.plan.helm.z - 0.2f + side * 0.11f;
        stand.box({0.16f, 1.05f, 0.08f}, kTimber, {0, kQuarterdeck + 0.52f, z});
        stand.box({0.4f, 0.1f, 0.08f}, kTimber, {0, kQuarterdeck + 0.05f, z});
    }
    stand.rod({0, y.plan.helm.y, y.plan.helm.z - 0.42f}, {0, y.plan.helm.y, y.plan.helm.z}, 0.05f, 0.05f, kIron, 10);
    stand.lathe({{0, 0.1f}, {0.13f, 0.1f}, {0.13f, -0.1f}, {0, -0.1f}}, kRope, {0, y.plan.helm.y, y.plan.helm.z - 0.2f}, about({1, 0, 0}, kHalfPi), 14);
    y.mending = ShipPlan::Mending::No;
    y.plan.helmPart = y.put(stand);
    y.mending = ShipPlan::Mending::Yes;
    Piece compass(y.random);
    compass.box({0.42f, 0.72f, 0.34f}, kDark, {0, kQuarterdeck + 0.36f, 4.85f});
    compass.box({0.48f, 0.05f, 0.4f}, kTimber, {0, kQuarterdeck + 0.74f, 4.85f});
    compass.lathe({{0, 0.05f}, {0.12f, 0.04f}, {0.15f, 0.0f}, {0, 0}}, kGold, {0, kQuarterdeck + 0.765f, 4.85f}, {}, 18);
    y.put(compass);
    // Windows at the sides of the cabin
    for (const f32 side : kSides) {
        for (u32 k = 0; k < 2; ++k) {
            const f32 z = 5.6f + 2.1f * static_cast<f32>(k), height = 2.7f, s = along(z, height), h = heightParam(height);
            const Vec3 n = outward(side, s, h), at = hullAt(side, s, h) + n * 0.02f;
            const Quat turned = about(kUp, atan2(n.x, n.z)) * about({1, 0, 0}, -asin(clamp(n.y, -1.0f, 1.0f)));
            Piece window(y.random);
            const auto place = [&](Vec3 p) { return at + turned.rotate(p); };
            window.box({0.62f, 0.6f, 0.16f}, kGlass, place({0, 0, -0.055f}), turned); // through the planks
            for (const f32 i : kSides) {
                window.box({0.76f, 0.07f, 0.12f}, kGold, place({0, i * 0.33f, 0.02f}), turned);
                window.box({0.07f, 0.6f, 0.1f}, kGold, place({i * 0.33f, 0, 0.02f}), turned);
            }
            window.box({0.03f, 0.6f, 0.2f}, kDark, place({0, 0, -0.055f}), turned), window.box({0.62f, 0.03f, 0.2f}, kDark, place({0, 0, -0.055f}), turned);
            y.put(window);
        }
        // Where the shrouds are tied to the hull
        for (u32 m = 0; m < kMasts; ++m) {
            const f32 z = y.plan.masts[m].foot.z + 0.7f, height = m == 1 ? kDeckHeight + 0.98f : m == 0 ? kForeTop - 0.2f : kAftTop - 0.25f;
            Piece channel(y.random);
            channel.box({0.34f, 0.07f, 2.0f}, kDark, {side * (hullWidth(height, z) + 0.13f), height, z});
            if (m == 1) channel.box({0.3f, 0.04f, 1.9f}, kIron, {side * (hullWidth(height, z) + 0.13f), height - 0.05f, z});
            y.put(channel);
        }
        // The anchor on its beam
        Piece anchor(y.random);
        const Vec3 head{side * (hullWidth(2.7f, -9.2f) + 0.62f), 2.86f, -9.35f};
        anchor.box({1.3f, 0.16f, 0.16f}, kDark, head + Vec3{-side * 0.52f, 0.02f, 0});
        anchor.rod(head + Vec3{0, 0.05f, 0}, head + Vec3{0, -0.35f, 0}, 0.025f, 0.025f, kRope, 6);
        anchor.rod(head + Vec3{0, -0.33f, 0}, head + Vec3{0, -1.65f, 0}, 0.045f, 0.055f, kIron, 8);
        anchor.box({0.09f, 0.09f, 1.0f}, kTimber, head + Vec3{0, -0.5f, 0});
        for (const f32 i : kSides) {
            const Vec3 crown = head + Vec3{0, -1.62f, i * 0.012f}, bend = head + Vec3{0, -1.5f, i * 0.3f}, fluke = head + Vec3{0, -1.2f, i * 0.48f};
            anchor.rod(crown, bend, 0.055f, 0.05f, kIron, 8), anchor.rod(nt::lerp(crown, bend, 0.96f), fluke, 0.049f, 0.02f, kIron, 8);
            anchor.box({0.16f, 0.2f, 0.03f}, kIron, fluke + Vec3{0, 0.0f, -i * 0.04f}, about({1, 0, 0}, i * 0.5f));
        }
        y.put(anchor);
    }
    // What carries the figure at the bow
    Piece bracket(y.random);
    y.plan.figure = {0, 2.88f, bowAt(2.88f) - 1.15f};
    const Vec3 root{0, 2.62f, bowAt(2.62f) - 0.2f}, end = y.plan.figure + Vec3{0, -0.12f, 0.16f};
    bracket.rod(root, end, 0.2f, 0.12f, kDark, 12);
    for (u32 i = 0; i < 2; ++i) bracket.rod(nt::lerp(root, end, 0.45f + 0.35f * static_cast<f32>(i)), nt::lerp(root, end, 0.55f + 0.35f * static_cast<f32>(i)), 0.2f - 0.025f * static_cast<f32>(i), 0.19f - 0.025f * static_cast<f32>(i), kGold, 12);
    y.mending = ShipPlan::Mending::No;
    y.plan.figurePart = y.put(bracket, 1.0f, 0.8f);
}

// Below the deck and in the cabin
void buildInside(Yard& y) {
    y.mending = ShipPlan::Mending::Yes;
    for (const Yard::Board& board : y.rest) y.board(board);

    // The other sides of the companionway. It is open ahead, where the stair begins.
    constexpr f32 kEdge = kStairHalf + 0.5f * kCoaming + 0.005f;
    Piece right(y.random), behind(y.random), sill(y.random);
    coaming(right, {kEdge, 0, kStairFront - kCoaming}, {kEdge, 0, kStairBack + kCoaming}, true), y.put(right, kStairHolds);
    coaming(behind, {-kStairHalf, 0, kStairBack + 0.5f * kCoaming}, {kStairHalf, 0, kStairBack + 0.5f * kCoaming}, true, 0.07f), y.put(behind, kStairHolds); // heads pass below it
    sill.box({2.0f * kStairHalf - 0.004f, 0.2f, kCoaming}, kDark, {0, kDeckHeight - 0.1f, kStairFront - 0.5f * kCoaming - 0.002f}), y.put(sill, kStairHolds);
    // Its stair: steps between two boards, one after the other as steep as people can walk when the ship pitches
    constexpr u32 kSteps = 9;
    constexpr f32 kHigh = (kDeckHeight - kLowerDeck) / kSteps, kDeep = 0.28f;
    Piece stair(y.random);
    for (u32 i = 1; i < kSteps; ++i) stair.box({2.0f * kStairHalf - 0.12f, 0.05f, kDeep + 0.02f}, kDeck, {0, kDeckHeight - kHigh * static_cast<f32>(i) - 0.025f, kStairFront + kDeep * (static_cast<f32>(i) - 0.5f)});
    const f32 lean = atan2(kHigh, kDeep), size = length(Vec2{kHigh, kDeep}) * (kSteps - 1);
    for (const f32 side : kSides) stair.box({0.05f, 0.2f, size - 0.08f}, kTimber, {side * (kStairHalf - 0.035f), kDeckHeight - kHigh * (0.5f * kSteps) - 0.06f, kStairFront + kDeep * 0.5f * (kSteps - 1)}, about({1, 0, 0}, lean));
    // It hangs on the sill, and stands on the lower deck
    stair.box({2.0f * kStairHalf - 0.15f, 0.1f, 0.1f}, kTimber, {0, kDeckHeight - 0.16f, kStairFront - 0.03f});
    stair.box({2.0f * kStairHalf - 0.15f, 0.06f, 0.1f}, kTimber, {0, kLowerDeck + 0.026f, kStairFront + kDeep * (kSteps - 1) - 0.08f});
    y.put(stair, kStairHolds, 0.3f);

    // The lower deck, on beams from rib to rib
    for (u32 k = 1; k < 5; ++k) {
        const f32 z = -7.4f + 2.9f * static_cast<f32>(k), height = kLowerDeck - 0.139f, w = hullWidth(height - 0.07f, z) - 0.1f;
        const Vec3 across[] = {{-w, height, z}, {w, height, z}};
        y.beam(across, {0, 0, 1}, 0.16f, 0.14f, kTimber, 1.5f);
    }
    y.boards(kLowerDeck, -kLowerEnd, kLowerEnd, 9, 3, {}, 0.18f);
    // Walls at its ends: behind them the hull is too narrow and too low
    for (const f32 end : kSides) {
        for (const f32 side : kSides) {
            Piece wall(y.random);
            slabToHull(wall, side, 0.0f, kLowerDeck - 0.06f, kDeckHeight - 0.073f, end * (kLowerEnd + 0.03f), 0.06f, kDeck);
            y.put(wall);
        }
    }

    // What stands in the cabin
    const auto things = [&](Vec3 at, auto&& build, f32 strength = 0.5f) {
        Piece piece(y.random);
        const auto box = [&](Vec3 size, Stuff stuff, Vec3 where) { piece.box(size, stuff, at + where); };
        build(box);
        y.put(piece, strength);
    };
    things({-1.85f, kDeckHeight, 8.05f}, [](const auto& box) { // a bed
        box({0.86f, 0.42f, 1.9f}, kDark, {0, 0.212f, 0}), box({0.78f, 0.12f, 1.82f}, kPaint, {0, 0.47f, 0}), box({0.6f, 0.1f, 0.34f}, kPatch, {0, 0.56f, 0.7f});
        box({0.05f, 0.3f, 1.9f}, kTimber, {0.42f, 0.5f, 0}), box({0.86f, 0.75f, 0.05f}, kTimber, {0, 0.4f, 0.95f});
    });
    things({1.4f, kDeckHeight, 7.95f}, [](const auto& box) { // the table with a chart
        box({1.0f, 0.06f, 1.5f}, kTimber, {0, 0.77f, 0}), box({0.7f, 0.01f, 1.0f}, kPatch, {0, 0.803f, 0}), box({0.86f, 0.12f, 1.34f}, kDark, {0, 0.69f, 0});
        for (u32 i = 0; i < 4; ++i) box({0.08f, 0.66f, 0.08f}, kTimber, {i % 2 ? 0.4f : -0.4f, 0.332f, i / 2 ? 0.64f : -0.64f});
    });
    things({-2.1f, kDeckHeight, 5.7f}, [](const auto& box) { // a chest
        box({0.5f, 0.36f, 0.9f}, kTimber, {0, 0.182f, 0}), box({0.52f, 0.14f, 0.92f}, kDark, {0, 0.43f, 0});
        for (const f32 z : kSides) box({0.54f, 0.52f, 0.05f}, kIron, {0, 0.262f, z * 0.3f});
    });
    things({2.3f, kDeckHeight, 6.1f}, [](const auto& box) { // shelves
        for (const f32 z : kSides) box({0.32f, 1.7f, 0.04f}, kDark, {0, 0.852f, z * 0.48f});
        for (u32 i = 0; i < 5; ++i) box({0.3f, 0.035f, 0.94f}, kTimber, {0, 0.1f + 0.39f * static_cast<f32>(i), 0});
        for (u32 i = 0; i < 3; ++i) box({0.2f, 0.24f, 0.6f}, i == 1 ? kPaint : kPatch, {0.02f, 0.238f + 0.39f * static_cast<f32>(i), -0.1f + 0.1f * static_cast<f32>(i)});
    });
    things({0, kDeckHeight, 9.24f}, [](const auto& box) { // a bench below the windows
        box({2.6f, 0.38f, 0.42f}, kDark, {0, 0.192f, 0}), box({2.66f, 0.07f, 0.46f}, kPaint, {0, 0.415f, 0});
    });

    // And on the lower deck
    const auto cask = [&](Vec3 at, f32 size) {
        Piece piece(y.random);
        const f32 r = 0.27f * size, h = 0.78f * size;
        piece.lathe({{0, h - 0.03f}, {r * 0.8f, h - 0.03f}, {r * 0.82f, h}, {r * 0.86f, h}, {r, h * 0.5f}, {r * 0.86f, 0}, {r * 0.8f, 0}, {0, 0}}, kTimber, at + Vec3{0, 0.002f, 0}, {}, 14);
        const f32 hoops[] = {0.12f, 0.3f, 0.7f, 0.88f};
        for (const f32 t : hoops) {
            const f32 wide = lerp(r, r * 0.86f, square(2.0f * t - 1.0f)) + 0.008f;
            piece.lathe({{0, 0.025f}, {wide, 0.025f}, {wide, -0.025f}, {0, -0.025f}}, kIron, at + Vec3{0, h * t, 0}, {}, 14);
        }
        y.put(piece, 0.5f, 0.6f);
    };
    cask({1.45f, kLowerDeck, 3.0f}, 1.0f), cask({1.4f, kLowerDeck, 3.62f}, 1.0f), cask({1.32f, kLowerDeck, 4.22f}, 0.95f), cask({1.3f, kLowerDeck, -5.4f}, 0.95f);
    const auto box = [&](Vec3 at, f32 size, f32 turn) {
        Piece piece(y.random);
        piece.box({size, size * 0.86f, size}, kDeck, at + Vec3{0, size * 0.43f + 0.002f, 0}, about(kUp, turn));
        for (const f32 side : kSides) piece.box({size + 0.04f, 0.07f, size + 0.04f}, kDark, at + Vec3{0, size * (0.43f + 0.33f * side) + 0.002f, 0}, about(kUp, turn));
        y.put(piece, 0.5f);
    };
    box({-1.42f, kLowerDeck, 3.3f}, 0.7f, 0.08f), box({-1.32f, kLowerDeck, 4.15f}, 0.7f, -0.1f), box({-1.42f, kLowerDeck + 0.606f, 3.32f}, 0.5f, 0.3f);
}

} // namespace

f32 hullWidth(f32 y, f32 z) {
    const f32 s = saturate(along(z, y)), keel = keelAt(s);
    if (y <= keel) return 0.0f;
    return widthAt(s, y > kDeckHeight ? heightParam(y) : acos(clamp(1.0f - (y - keel) / (kDeckHeight - keel), -1.0f, 1.0f)) / kHalfPi);
}

void buildShip(ShipParts& out, ShipPlan& plan) {
    plan = {};
    plan.ropes = {0, kDeckHeight, 0.37f};
    const Vec3 posts[] = {{-1.3f, kQuarterdeck, 5.4f}, {1.4f, kDeckHeight, 1.2f}, {-1.5f, kDeckHeight, -1.6f}, {1.3f, kDeckHeight, -4.0f}, {0.0f, kForecastle, -8.4f}, {-1.2f, kDeckHeight, 2.2f}, {1.2f, kDeckHeight, -2.0f}};
    for (const Vec3 post : posts) plan.posts.push(post);
    // Two at a time along the open deck, from the bow to the mast
    for (u32 i = 0; i < 10; ++i) plan.boarding.push({i % 2 ? 1.1f : -1.1f, kDeckHeight, -6.0f + 1.5f * static_cast<f32>(i / 2)});
    constexpr f32 kPorts[kGuns / 2] = {-5.2f, -3.2f, -1.2f, 1.15f};
    for (u32 g = 0; g < kGuns; ++g) {
        const f32 z = kPorts[g % 4], side = g < kGuns / 2 ? -1.0f : 1.0f;
        plan.guns[g].side = side;
        plan.guns[g].at = {side * (hullWidth(kDeckHeight + 0.6f, z) - 0.62f), kDeckHeight + 0.64f, z};
    }
    Yard yard{out, plan};
    buildSides(yard);
    buildBones(yard);
    buildStern(yard);
    buildDecks(yard);
    buildMasts(yard);
    buildFittings(yard);
    buildInside(yard);

    // Dry: all of the hull up to the deck, and above that only the cabin. Two rows make the step between them; along the
    // ship, the cabin begins at a column that lies in its front wall.
    constexpr f32 kStep = 1.19f;
    constexpr u32 kWall = 11; // the last column ahead of the cabin
    const f32 heights[DrySpace::kUp] = {-1.6f, -0.9f, 0.2f, kDeckHeight - 0.1f, kDeckHeight, kQuarterdeck - 0.05f};
    plan.dry.front = kQuarterFront - 0.05f - kStep * kWall, plan.dry.back = plan.dry.front + kStep * (DrySpace::kAlong - 1);
    for (u32 row = 0; row < DrySpace::kUp; ++row) {
        plan.dry.heights[row] = heights[row];
        for (u32 i = 0; i < DrySpace::kAlong; ++i) {
            const f32 z = plan.dry.along(i);
            const bool in = z < sternAt(heights[row]) - 0.06f && (row < 4 || i > kWall);
            plan.dry.half[row][i] = in ? max(hullWidth(heights[row], z) - 0.06f, 0.0f) : 0.0f;
        }
    }
}

void buildFloat(Mesh& mesh) {
    constexpr u32 kAlong = 22, kUpwards = 8;
    EditableMesh hull;
    // Each ring from the deck at the left, around the keel, to the deck at the right
    for (u32 i = 0; i <= kAlong; ++i) {
        for (u32 k = 0; k <= 2 * kUpwards; ++k) {
            const f32 h = abs(static_cast<f32>(k) / kUpwards - 1.0f);
            hull.addVertex(hullAt(k < kUpwards ? -1.0f : 1.0f, static_cast<f32>(i) / kAlong, h));
        }
    }
    constexpr u32 kRing = 2 * kUpwards + 1;
    for (u32 i = 0; i < kAlong; ++i) {
        for (u32 k = 0; k < kRing; ++k) {
            const u32 next = (k + 1) % kRing, face[] = {i * kRing + k, (i + 1) * kRing + k, (i + 1) * kRing + next, i * kRing + next};
            hull.addFace(face);
        }
    }
    u32 first[kRing], last[kRing];
    for (u32 k = 0; k < kRing; ++k) first[k] = k, last[k] = kAlong * kRing + kRing - 1 - k;
    hull.addFace(first), hull.addFace(last);
    mesh = hull.toMesh();
    if (mesh.volume() < 0.0f) {
        for (u32 i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const u32 b = mesh.indices[i + 1];
            mesh.indices[i + 1] = mesh.indices[i + 2], mesh.indices[i + 2] = b;
        }
    }
}

namespace {
void rope(Mesh& mesh, Vec3 a, Vec3 b, f32 radius, f32 sag = 0.0f, u32 parts = 1) {
    constexpr u32 kAround = 4;
    const Vec3 way = normalize(b - a), u = normalize(cross(way, abs(way.y) < 0.9f ? kUp : Vec3{1, 0, 0})), v = cross(way, u);
    const u32 base = mesh.vertexCount();
    const f32 size = length(b - a);
    for (u32 i = 0; i <= parts; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(parts);
        const Vec3 at = nt::lerp(a, b, t) - Vec3{0, sag * 4.0f * t * (1.0f - t), 0};
        for (u32 k = 0; k < kAround; ++k) {
            const f32 angle = kTwoPi * static_cast<f32>(k) / kAround;
            const Vec3 n = u * cos(angle) + v * sin(angle);
            mesh.positions.push(at + n * radius), mesh.normals.push(n), mesh.uvs.push({static_cast<f32>(k) * 0.25f, t * size * 2.0f});
        }
    }
    for (u32 i = 0; i < parts; ++i) {
        for (u32 k = 0; k < kAround; ++k) {
            const u32 n = (k + 1) % kAround, p = base + i * kAround;
            mesh.indices.pushAll(p + k, p + n, p + kAround + n, p + k, p + kAround + n, p + kAround + k);
        }
    }
}
Mesh finish(Piece& piece, f32 smoothing = 0.7f) { return piece.mesh.toMesh(smoothing); }
} // namespace

void buildRigging(const ShipPlan& plan, u32 index, Mesh& mesh) {
    const ShipPlan::Mast& mast = plan.masts[index];
    mesh.clear();
    const f32 foot = index == 1 ? kDeckHeight + 0.98f : index == 0 ? kForeTop - 0.2f : kAftTop - 0.25f;
    constexpr u32 kShrouds = 5;
    for (const f32 side : kSides) {
        Vec3 low[kShrouds], high[kShrouds];
        for (u32 i = 0; i < kShrouds; ++i) {
            const f32 z = mast.foot.z - 0.15f + 0.42f * static_cast<f32>(i);
            low[i] = {side * (hullWidth(foot, z) + 0.22f), foot + 0.04f, z};
            high[i] = {side * (mast.radius + 0.02f), mast.joint - 0.35f, mast.foot.z + 0.02f * static_cast<f32>(i)};
            rope(mesh, low[i], high[i], 0.02f);
            rope(mesh, low[i], nt::lerp(low[i], high[i], 0.045f), 0.05f); // blocks
        }
        const u32 rungs = static_cast<u32>((mast.joint - foot - 0.8f) / 0.36f);
        for (u32 r = 1; r < rungs; ++r) {
            const f32 t = static_cast<f32>(r) / static_cast<f32>(rungs + 1);
            for (u32 i = 0; i + 1 < kShrouds; ++i) rope(mesh, nt::lerp(low[i], high[i], t), nt::lerp(low[i + 1], high[i + 1], t), 0.011f, 0.015f, 2);
        }
        // From the top on up, and back down to the side
        const f32 wide = index == 1 ? 0.92f : 0.62f;
        for (u32 i = 0; i < 3; ++i) rope(mesh, {side * wide * 0.9f, mast.joint, mast.foot.z + 0.25f * static_cast<f32>(i)}, {side * 0.06f, mast.top - 1.1f, mast.foot.z}, 0.014f);
        rope(mesh, {side * (hullWidth(foot, mast.foot.z + 1.9f) + 0.1f), foot, mast.foot.z + 1.9f}, {side * 0.05f, mast.top - 0.5f, mast.foot.z}, 0.014f);
    }
    // Stays ahead: to the mast before it, or the bowsprit
    if (index == 0) {
        rope(mesh, {0, mast.joint - 0.2f, mast.foot.z - 0.1f}, {0, 3.75f, -12.2f}, 0.022f);
        rope(mesh, {0, mast.top - 0.4f, mast.foot.z}, {0, 4.6f, -14.9f}, 0.016f, 0.1f, 4);
        rope(mesh, {0, 3.75f, -12.2f}, {0, 0.55f, bowAt(0.55f) - 0.2f}, 0.022f);
        for (const f32 side : kSides) rope(mesh, {0, 3.7f, -12.1f}, {side * hullWidth(2.4f, -9.7f), 2.4f, -9.7f}, 0.016f);
    } else {
        const ShipPlan::Mast& before = plan.masts[index - 1];
        rope(mesh, {0, mast.joint - 0.2f, mast.foot.z - 0.1f}, {0, before.foot.y + (index == 1 ? 0.6f : 3.5f), before.foot.z + 0.25f}, 0.022f, 0.12f, 5);
        rope(mesh, {0, mast.top - 0.4f, mast.foot.z}, {0, before.joint + 0.3f, before.foot.z + 0.1f}, 0.016f, 0.12f, 5);
    }
    mesh.submeshes.push({0, mesh.indices.size(), kRope});
}

Mesh buildYard(f32 half) {
    Pcg32 random(3);
    Piece yard(random);
    yard.rod({0, 0, 0}, {-half, 0, 0}, 0.1f, 0.05f, kTimber, 10), yard.rod({0, 0, 0}, {half, 0, 0}, 0.1f, 0.05f, kTimber, 10);
    const u32 count = static_cast<u32>(half * 2.2f);
    for (u32 i = 0; i < count; ++i) { // ropes around it that hold the sail
        const f32 x = lerp(-half * 0.9f, half * 0.9f, static_cast<f32>(i) / static_cast<f32>(count - 1));
        yard.lathe({{0, 0.02f}, {0.108f, 0.02f}, {0.108f, -0.02f}, {0, -0.02f}}, kRope, {x, 0, 0}, about({0, 0, 1}, kHalfPi), 10);
    }
    yard.box({0.2f, 0.16f, 0.34f}, kIron, {0, 0, 0.14f});
    Mesh mesh = finish(yard);
    // Lifts, up to the mast
    const u32 first = mesh.indices.size();
    Mesh lifts;
    rope(lifts, {-half * 0.95f, 0.05f, 0}, {0, half * 0.42f + 0.3f, 0.2f}, 0.012f), rope(lifts, {half * 0.95f, 0.05f, 0}, {0, half * 0.42f + 0.3f, 0.2f}, 0.012f);
    lifts.submeshes.push({0, lifts.indices.size(), kRope});
    mesh.append(lifts);
    return first ? static_cast<Mesh&&>(mesh) : Mesh{};
}

Mesh buildSpars(const ShipPlan::SailSpot& spot) {
    Pcg32 random(8);
    Piece spars(random);
    const auto spar = [&](Vec3 a, Vec3 b, f32 r) {
        const Vec3 way = normalize(b - a);
        spars.rod(a - way * 0.1f, b + way * 0.35f, r, r * 0.6f, kTimber, 10);
    };
    spar(spot.corners[0] + Vec3{0, 0.07f, 0}, spot.corners[1] + Vec3{0, 0.07f, 0}, 0.065f);
    spar(spot.corners[2] - Vec3{0, 0.12f, 0}, spot.corners[3] - Vec3{0, 0.12f, 0}, 0.075f);
    return finish(spars);
}

Mesh buildBundle(f32 half) {
    // Cloth in folds, tied every half meter
    constexpr u32 kAround = 12;
    const u32 steps = static_cast<u32>(half * 14.0f);
    Mesh mesh;
    for (u32 i = 0; i <= steps; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(steps), x = lerp(-half * 0.93f, half * 0.93f, t);
        const f32 tie = abs(sin(x * kPi / 0.55f)), ends = sqrt(saturate(8.0f * min(t, 1.0f - t)));
        const f32 r = (0.09f + 0.08f * pow(tie, 0.6f)) * (0.35f + 0.65f * ends);
        for (u32 k = 0; k <= kAround; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / kAround, fold = 1.0f + 0.1f * sin(a * 3.0f + x * 4.0f);
            mesh.positions.push({x, -0.12f - r * 0.6f + cos(a) * r * fold, sin(a) * r * 0.9f * fold});
            mesh.uvs.push({x * 0.4f, static_cast<f32>(k) / kAround * 0.3f});
        }
    }
    for (u32 i = 0; i < steps; ++i) {
        for (u32 k = 0; k < kAround; ++k) {
            const u32 a = i * (kAround + 1) + k, b = a + kAround + 1;
            mesh.indices.pushAll(a, a + 1, b + 1, a, b + 1, b);
        }
    }
    geometry::generateNormals(mesh);
    return mesh;
}

Mesh buildBarrel() {
    Pcg32 random(4);
    Piece gun(random);
    // Turned from the button at the back to the mouth, whose inside is dark
    const Vec2 outline[] = {{0, 1.42f}, {0.0f, 0.9f}, {0.062f, 0.9f}, {0.065f, 1.42f}, {0.105f, 1.42f}, {0.128f, 1.38f}, {0.122f, 1.33f}, {0.09f, 1.27f}, {0.095f, 1.1f}, {0.115f, 1.09f}, {0.115f, 1.04f}, {0.1f, 1.03f},
                            {0.13f, 0.25f}, {0.15f, 0.24f}, {0.15f, 0.17f}, {0.137f, 0.16f}, {0.155f, -0.3f}, {0.178f, -0.32f}, {0.178f, -0.4f}, {0.15f, -0.43f}, {0.07f, -0.49f}, {0.045f, -0.53f}, {0.066f, -0.58f}, {0.055f, -0.64f}, {0, -0.66f}};
    // (Without the first point, which would close the mouth)
    gun.add(geometry::makeLathe(Span<const Vec2>(outline + 1, sizeof(outline) / sizeof(outline[0]) - 1), 24), kGun, {}, about({1, 0, 0}, -kHalfPi));
    gun.rod({-0.25f, 0, 0}, {0.25f, 0, 0}, 0.05f, 0.05f, kGun, 12);
    gun.box({0.05f, 0.05f, 0.09f}, kGunTrim, {0, 0.165f, 0.33f});
    for (const f32 z : kSides) {
        EditableMesh ring = geometry::makeTorus(0.05f, 0.012f, 14, 6);
        gun.add(static_cast<EditableMesh&&>(ring), kGun, {z * 0.05f, 0.16f, -0.02f}, about({0, 0, 1}, kHalfPi));
    }
    EditableMesh band = geometry::makeTorus(0.128f, 0.012f, 24, 8);
    gun.add(static_cast<EditableMesh&&>(band), kGunTrim, {0, 0, -1.36f}, about({1, 0, 0}, kHalfPi));
    // Rings along it
    const Vec2 rings[] = {{-1.065f, 0.117f}, {-0.205f, 0.152f}, {0.36f, 0.18f}};
    for (const Vec2 at : rings) {
        EditableMesh ring = geometry::makeTorus(at.y, 0.009f, 24, 8);
        gun.add(static_cast<EditableMesh&&>(ring), kGunTrim, {0, 0, at.x}, about({1, 0, 0}, kHalfPi));
    }
    return finish(gun, 0.8f);
}

Mesh buildPatch(const ShipPlan& plan, u32 part) {
    const ShipPlan::Repair& repair = plan.repairs[part];
    if (repair.how != ShipPlan::Mending::Boards) return {};
    Pcg32 random(500 + part);
    Piece patch(random);
    const Transform& at = repair.patch;
    const auto batten = [&](Vec2 a, Vec2 b, f32 height, f32 side) {
        const Vec2 d = b - a;
        const Quat turned = at.rotation * about({0, 0, 1}, atan2(d.y, d.x));
        const Vec2 middle = (a + b) * 0.5f;
        patch.box({length(d), 0.15f + 0.04f * random.nextFloat(), 0.036f}, kPatch, at.transformPoint({middle.x, middle.y, height}), turned);
        for (u32 i = 0; i < 4; ++i) { // nails, two at each end
            const Vec2 p = nt::lerp(a, b, i < 2 ? 0.09f : 0.91f) + normalize(Vec2{-d.y, d.x}) * (i % 2 ? 0.04f : -0.04f);
            patch.lathe({{0, 0.012f}, {0.01f, 0.01f}, {0.016f, 0.0f}, {0, 0}}, kIron, at.transformPoint({p.x, p.y, height + side * 0.018f}), at.rotation * about({1, 0, 0}, side * kHalfPi), 7);
        }
    };
    const auto crooked = [&](f32 most) { return (random.nextFloat() * 2.0f - 1.0f) * most; };
    const f32 half = repair.size.x, high = repair.size.y + 0.09f;
    const u32 across = max(1u, static_cast<u32>(half * 2.0f / 0.95f));
    for (u32 face = 0; face < (repair.inside ? 2u : 1u); ++face) {
        const f32 side = face ? -1.0f : 1.0f, height = face ? -kPlank - 0.02f : 0.02f;
        for (u32 i = 0; i < across; ++i) {
            const f32 x = lerp(-half, half, (static_cast<f32>(i) + 0.5f) / static_cast<f32>(across)) + crooked(0.08f), lean = crooked(0.13f);
            batten({x - lean, -high - 0.05f * random.nextFloat()}, {x + lean, high + 0.05f * random.nextFloat()}, height, side);
        }
        // One over the others
        if (half > 0.5f) {
            const f32 x = crooked(half * 0.3f), wide = min(half * 0.8f, 0.75f), tilt = min(high * 0.5f, 0.16f) * (random.nextFloat() < 0.5f ? -1.0f : 1.0f);
            batten({x - wide, -tilt}, {x + wide, tilt}, height + side * 0.036f, side);
        }
    }
    return finish(patch, 0.4f);
}

Mesh buildHammer() {
    Pcg32 random(9);
    Piece hammer(random);
    hammer.rod({0, -0.1f, 0}, {0, 0.24f, 0}, 0.015f, 0.013f, kTimber, 8);
    hammer.box({0.045f, 0.045f, 0.09f}, kIron, {0, 0.24f, -0.02f});
    hammer.rod({0, 0.24f, -0.06f}, {0, 0.24f, -0.09f}, 0.026f, 0.026f, kIron, 10);
    hammer.box({0.03f, 0.014f, 0.06f}, kIron, {0, 0.232f, 0.05f}, about({1, 0, 0}, 0.3f));
    return finish(hammer);
}

Mesh buildWheel() {
    Pcg32 random(5);
    Piece wheel(random);
    constexpr f32 kRim = 0.5f;
    for (u32 ring = 0; ring < 2; ++ring) {
        const f32 r = ring ? kRim : kRim - 0.07f;
        EditableMesh rim = geometry::makeTorus(r, ring ? 0.034f : 0.018f, 36, 8);
        wheel.add(static_cast<EditableMesh&&>(rim), ring ? kTimber : kGold, {}, about({1, 0, 0}, kHalfPi));
    }
    for (u32 i = 0; i < 8; ++i) {
        const Quat turned = about({0, 0, 1}, kTwoPi * static_cast<f32>(i) / 8.0f);
        const Vec2 spoke[] = {{0, 0.76f}, {0.018f, 0.75f}, {0.026f, 0.68f}, {0.014f, 0.56f}, {0.024f, 0.5f}, {0.018f, 0.42f}, {0.03f, 0.28f}, {0.018f, 0.12f}, {0, 0.06f}};
        wheel.lathe(spoke, kTimber, {}, turned, 10);
    }
    wheel.lathe({{0, 0.07f}, {0.05f, 0.065f}, {0.1f, 0.03f}, {0.11f, -0.04f}, {0, -0.04f}}, kGold, {}, about({1, 0, 0}, kHalfPi), 18);
    return finish(wheel, 0.8f);
}

Mesh buildDoor(f32 side) {
    Pcg32 random(10);
    Piece leaf(random);
    // From the hinge toward the middle, a little apart from everything
    constexpr f32 kWide = kDoorWide - 0.012f, kHigh = kDoorHigh - 0.02f, kFrame = 0.11f, kPane = 0.8f;
    const auto box = [&](Vec3 size, Stuff stuff, Vec3 at) { leaf.box(size, stuff, {-side * (at.x + 0.006f), at.y + 0.01f, at.z}); };
    for (u32 i = 0; i < 2; ++i) box({kFrame, kHigh, 0.05f}, kTimber, {i ? kWide - 0.5f * kFrame : 0.5f * kFrame, 0.5f * kHigh, 0});
    const f32 rails[] = {0.5f * kFrame, 0.95f, 0.95f + kPane + kFrame, kHigh - 0.5f * kFrame};
    for (const f32 y : rails) box({kWide - 2.0f * kFrame + 0.01f, kFrame, 0.048f}, kTimber, {0.5f * kWide, y, 0});
    box({kWide - 2.0f * kFrame + 0.01f, kHigh - 0.02f, 0.02f}, kDark, {0.5f * kWide, 0.5f * kHigh, 0});
    box({kWide - 2.0f * kFrame, kPane, 0.03f}, kGlass, {0.5f * kWide, 0.95f + 0.5f * (kPane + kFrame), 0});
    box({0.03f, kPane, 0.045f}, kGold, {0.5f * kWide, 0.95f + 0.5f * (kPane + kFrame), 0});
    for (const f32 at : kSides) box({kWide - 2.0f * kFrame, 0.03f, 0.045f}, kGold, {0.5f * kWide, 0.95f + 0.5f * (kPane + kFrame) + at * kPane / 6.0f, 0});
    for (const f32 out : kSides) leaf.lathe({{0, 0.06f}, {0.035f, 0.04f}, {0.02f, 0}, {0, 0}}, kGold, {-side * (kWide - 0.05f), 1.05f, out * 0.024f}, about({1, 0, 0}, out * kHalfPi), 10);
    return finish(leaf);
}

Mesh buildRudder() {
    Pcg32 random(6);
    Piece rudder(random);
    const Vec2 outline[] = {{0, 0.7f}, {0, -2.55f}, {0.85f, -2.45f}, {0.8f, -1.3f}, {0.42f, -0.5f}, {0.3f, 0.7f}};
    EditableMesh blade = geometry::makePrism(outline, 0.12f);
    geometry::projectUvs(blade, 0.6f, kUp);
    rudder.add(static_cast<EditableMesh&&>(blade), kBottom, {}, about(kUp, -kHalfPi));
    const f32 hinges[] = {0.2f, -0.7f, -1.7f};
    for (const f32 y : hinges) rudder.box({0.16f, 0.07f, 0.4f}, kIron, {0, y, 0.14f});
    return finish(rudder);
}

void describeVessel(const ShipPlan& plan, physics::VesselDesc& desc) {
    if (plan.kind != ShipKind::GreatShip) return describeSmall(plan, desc);
    desc = {};
    Mesh hull;
    buildFloat(hull);
    physics::makeFloatCells(hull, 5, 14, desc.cells);
    physics::divideHolds(desc.cells, 3);
    desc.waterline = 0.0f;
    desc.ballast = {0, -0.9f, 0.3f};
    for (const ShipPlan::SailSpot& spot : plan.sails) {
        physics::SailDesc sail;
        const Vec3 a = spot.corners[1] - spot.corners[2], b = spot.corners[3] - spot.corners[0];
        sail.center = spot.pivot + (spot.corners[0] + spot.corners[1] + spot.corners[2] + spot.corners[3]) * 0.25f;
        sail.area = 0.5f * length(cross(a, b));
        sail.mostAngle = spot.square ? 0.95f : 0.7f;
        desc.sails.push(sail);
    }
    const f32 hatches[] = {-6.0f, 0.5f, 6.0f};
    for (const f32 z : hatches) desc.hatches.push({{0, kDeckHeight + 0.15f, z}, 0.5f});
    desc.rudderAt = {0, -0.9f, 9.6f};
    // Livelier than a real one, which takes minutes to gain speed and an hour to sink
    desc.windPower = 5.0f, desc.heeling = 0.13f;
    desc.dragAhead = 0.006f, desc.dragAheadSlow = 0.008f;
    desc.rudderPower = 0.02f, desc.rudderSlow = 0.06f;
    desc.leaking = 0.15f;
}

} // namespace nt::packs::seafaring
