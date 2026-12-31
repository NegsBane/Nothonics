#include "Walls.h"

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Places/Place.h>

#include "Seams.h"

namespace nt::packs::places {

namespace {
constexpr f32 kDirtHigh = 0.55f, kDirtWide = 0.35f; // m: how far up a wall and out of a corner it gets at most
constexpr f32 kJoint = 0.02f;                       // m: half of one between two courses

// The same for the same place, whoever asks. In hands: rounding must not make two of one
u32 chanceOf(Vec3 at, u32 more) {
    const auto hand = [](f32 v) { return static_cast<u32>(static_cast<i32>(floor(v * 10.0f + 0.5f))); };
    u32 h = hand(at.x) * 73856093u ^ hand(at.y) * 83492791u ^ hand(at.z) * 19349663u ^ more * 2654435761u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12;
    return h;
}
f32 share(u32 chance) { return static_cast<f32>(chance % 1024) / 1023.0f; }

struct Point {
    WallSkin::Vertex vertex;
    f32 up;
};
using Chain = Array<Point>; // from the ground up

struct Maker {
    const WallFace& face;
    const WallMake& make;
    u32 seed;
    WallSkin& out;
    Vec3 along; // from `from` to `to`
    f32 wide, low;

    f32 dirtAt(f32 x, f32 y) const {
        if (face.swept || make.kind == WallMake::Kind::Plain) return 0.0f;
        f32 dirt = 0.56f * saturate(1.0f - (y - face.ground) / kDirtHigh);
        const f32 corner = lerp(0.52f, 0.3f, saturate((y - face.ground) / 2.5f)); // less and less of it farther up
        if (face.ends[0] == WallFace::End::Inner) dirt = max(dirt, corner * saturate(1.0f - x / kDirtWide));
        if (face.ends[1] == WallFace::End::Inner) dirt = max(dirt, corner * saturate(1.0f - (wide - x) / kDirtWide));
        return dirt;
    }
    Vec3 at(f32 x, f32 y) const { return {face.from.x + along.x * x, y, face.from.z + along.z * x}; }

    // How far rock comes out of the plane: not where a torch or a lever hangs, and not where something else begins
    f32 bulge(f32 x, f32 y) const {
        if (make.kind != WallMake::Kind::Rock) return 0.0f;
        if ((x < 0.01f && face.ends[0] == WallFace::End::Stops) || (x > wide - 0.01f && face.ends[1] == WallFace::End::Stops)) return 0.0f;
        const f32 up = y - face.ground;
        if (abs(x - 0.5f * wide) < 0.5f && up > 0.8f && up < 2.4f) return 0.0f;
        return kWallProud * share(chanceOf(at(x, y), seed + 3));
    }

    // The heights at which something happens anywhere along the face
    void rows(Array<f32>& ys) const {
        ys.push(low);
        if (make.kind == WallMake::Kind::Rock) {
            for (f32 y = floor(low) + 1.0f; y < face.high - 0.3f; y += 1.0f) {
                if (y > low + 0.3f) ys.push(y);
            }
        } else if (const f32 y = face.ground + kDirtHigh; !face.swept && make.kind != WallMake::Kind::Plain && y > low + 0.05f && y < face.high - 0.05f) {
            ys.push(y);
        }
        ys.push(face.high);
    }
    void column(f32 x, Array<Chain>& chains) const {
        Array<f32> ys;
        rows(ys);
        Chain& chain = chains.emplace();
        for (const f32 y : ys) {
            const Vec3 p = at(x, y) + face.normal * bulge(x, y);
            chain.push(Point{{p, face.normal, dirtAt(x, y)}, y});
        }
    }

    // An outer corner: the edge of this face, and the middle of the round between it and the other one
    void corner(bool end, Array<Chain>& chains) const {
        const f32 x = end ? wide : 0.0f;
        const Vec3 p = at(x, 0.0f), in = along * (end ? -1.0f : 1.0f), other = -in, both = face.normal + other, between = normalize(both);
        Chain edge, middle;
        const auto ring = [&](f32 y, f32 back, f32 proud) {
            const Vec3 up{0, y, 0};
            const f32 dirt = dirtAt(x, y);
            edge.push(Point{{p + up + in * back + face.normal * proud, face.normal, dirt}, y});
            middle.push(Point{{p + up + both * (proud - 0.29f * back), between, dirt}, y});
        };
        const f32 foot = max(face.feet[end ? 1 : 0], low);
        ring(low, 0.0f, 0.0f); // (it closes with the floor and with the ceiling)
        if (foot > low + 0.01f) ring(foot, 0.0f, 0.0f);
        if (make.kind == WallMake::Kind::Rock) {
            f32 y = foot;
            for (u32 i = 0; i < 40; ++i) {
                const u32 own = chanceOf({p.x, static_cast<f32>(i), p.z}, seed + 5);
                y += i ? 0.35f + 0.35f * share(own) : 0.3f;
                if (y > face.high - 0.15f) break;
                ring(y, 0.14f + 0.26f * share(own / 1024), 0.5f * bulge(x, y));
            }
        } else if (!make.courses.empty()) {
            f32 whole = 0.0f;
            for (const f32 course : make.courses) whole += course;
            f32 y = floor(low / whole) * whole;
            for (u32 i = 0; y < face.high; ++i) {
                const f32 top = y + make.courses[i % make.courses.size()];
                const f32 a = max(y + kJoint, foot + 0.02f), b = min(top - kJoint, face.high - 0.02f);
                y = top;
                if (b - a < 0.06f) continue;
                // Most are worn round, some have lost their edge, and a few stand a finger before the others
                const u32 own = chanceOf({p.x, y, p.z}, seed + 7);
                const bool broken = own % 6 == 0, stands = own % 6 == 1;
                const f32 back = broken ? 0.08f + 0.05f * share(own / 8) : 0.02f + 0.03f * share(own / 8), proud = stands ? 0.018f : 0.0f;
                ring(a, back, proud);
                if (broken && b - a > 0.2f) ring(lerp(a, b, 0.3f + 0.4f * share(own / 8192)), back * 0.45f, proud); // (not along all of it)
                ring(b, broken && own / 64 % 2 ? 0.03f : back, proud);
            }
        }
        ring(face.high, 0.0f, 0.0f);
        chains.push(move(end ? edge : middle)), chains.push(move(end ? middle : edge));
    }

    void put(const Chain& chain, Array<u32>& numbers) const {
        for (const Point& point : chain) numbers.push(out.vertices.size()), out.vertices.push(point.vertex);
    }
    // The strip between two chains, triangle by triangle from the ground up
    void sew(const Chain& a, const Array<u32>& na, const Chain& b, const Array<u32>& nb) const {
        const auto triangle = [&](u32 i, u32 j, u32 k) {
            const Vec3 side = cross(out.vertices[j].at - out.vertices[i].at, out.vertices[k].at - out.vertices[i].at);
            if (lengthSquared(side) < 1e-10f) return;
            if (dot(side, out.vertices[i].normal + out.vertices[j].normal + out.vertices[k].normal) > 0.0f) out.indices.pushAll(i, j, k);
            else out.indices.pushAll(i, k, j);
        };
        for (u32 i = 0, k = 0; i + 1 < a.size() || k + 1 < b.size();) {
            const bool left = k + 1 >= b.size() || (i + 1 < a.size() && a[i + 1].up <= b[k + 1].up);
            if (left) triangle(na[i], na[i + 1], nb[k]), ++i;
            else triangle(na[i], nb[k + 1], nb[k]), ++k;
        }
    }
    void run() const {
        Array<Chain> chains;
        const bool shaped = make.kind == WallMake::Kind::Stone || make.kind == WallMake::Kind::Rock;
        const auto side = [&](bool end) {
            const WallFace::End what = face.ends[end ? 1 : 0];
            if (what == WallFace::End::Outer && shaped) return corner(end, chains);
            const bool dirty = what == WallFace::End::Inner && dirtAt(end ? wide : 0.0f, face.high) > 0.0f && wide > 2.5f * kDirtWide;
            if (dirty && end) column(wide - kDirtWide, chains);
            column(end ? wide : 0.0f, chains);
            if (dirty && !end) column(kDirtWide, chains);
        };
        side(false);
        if (make.kind == WallMake::Kind::Rock) {
            const u32 parts = max(static_cast<u32>(wide / 0.8f), 1u);
            for (u32 i = 1; i < parts; ++i) column(wide * static_cast<f32>(i) / static_cast<f32>(parts), chains);
        }
        side(true);
        Array<Array<u32>> numbers;
        for (const Chain& chain : chains) put(chain, numbers.emplace());
        for (u32 i = 0; i + 1 < chains.size(); ++i) sew(chains[i], numbers[i], chains[i + 1], numbers[i + 1]);
        if (make.kind != WallMake::Kind::Rock) return;
        // Light on rock follows its bulges
        const u32 first = numbers[0][0];
        Array<Vec3> sums;
        sums.resize(out.vertices.size() - first);
        for (Vec3& s : sums) s = {};
        for (u32 i = m_firstIndex; i + 2 < out.indices.size(); i += 3) {
            const Vec3 side3 = cross(out.vertices[out.indices[i + 1]].at - out.vertices[out.indices[i]].at, out.vertices[out.indices[i + 2]].at - out.vertices[out.indices[i]].at);
            for (u32 k = 0; k < 3; ++k) sums[out.indices[i + k] - first] += side3;
        }
        for (u32 c = 0; c < numbers.size(); ++c) {
            // (at both ends as flat as the face beside it, or there would be a line)
            const f32 much = c == 0 || c + 1 == numbers.size() ? 0.0f : 0.8f;
            for (const u32 n : numbers[c]) {
                if (lengthSquared(sums[n - first]) > 1e-10f) out.vertices[n].normal = normalize(lerp(out.vertices[n].normal, normalize(sums[n - first]), much));
            }
        }
    }
    u32 m_firstIndex = 0;
};
} // namespace

WallMake wallMake(u32 cell, u32 luck) {
    using enum WallMake::Kind;
    // As the pictures have them: rows of 2 m (Models/Blender/MatWall.py)
    static constexpr f32 kDungeon1[] = {0.515f, 0.433f, 0.577f, 0.474f}, kDungeon2[] = {0.303f, 0.364f, 0.283f, 0.343f, 0.303f, 0.404f}, kDungeon3[] = {0.42f, 0.5f, 0.34f, 0.38f, 0.36f};
    static constexpr f32 kMasonry1[] = {0.385f, 0.278f, 0.353f, 0.257f, 0.406f, 0.321f}, kMasonry2[] = {0.333f, 0.333f, 0.333f, 0.333f, 0.333f, 0.333f}, kMasonry3[] = {0.33f, 0.22f, 0.374f, 0.242f, 0.286f, 0.22f, 0.33f};
    const StringView name = placeCellName(cell);
    if (name == "rock" || name == "roots") return {Rock, {}};
    if (name == "timber_wall") return {Timber, {}};
    if (name == "masonry") return {Stone, luck % 3 == 0 ? Span<const f32>(kMasonry1) : luck % 3 == 1 ? Span<const f32>(kMasonry2) : Span<const f32>(kMasonry3)};
    if (name == "wall" || name == "wall_torch") return {Stone, luck % 3 == 0 ? Span<const f32>(kDungeon1) : luck % 3 == 1 ? Span<const f32>(kDungeon2) : Span<const f32>(kDungeon3)};
    return {Plain, {}};
}

void wallFace(const WallFace& face, const WallMake& make, u32 seed, WallSkin& out) {
    const Vec3 off{face.to.x - face.from.x, 0, face.to.z - face.from.z};
    const f32 wide = length(off);
    if (wide < 0.01f || face.high - face.from.y < 0.01f) return;
    Maker maker{face, make, seed, out, off * (1.0f / wide), wide, face.from.y, out.indices.size()};
    maker.run();
}

} // namespace nt::packs::places
