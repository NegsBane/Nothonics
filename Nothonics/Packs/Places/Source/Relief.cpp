#include <Nothonics/Packs/Places/Relief.h>

namespace nt::packs::places {

namespace {
constexpr i32 kAround[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}}; // north, east, south, west
constexpr f32 kSame = 1e-3f;                                      // m, or levels
constexpr f32 kCheek = 0.26f, kCheekHigh = 0.1f;                  // m: of the low walls along stairs, above the edges of the steps
constexpr f32 kCopeIn = 0.32f, kCopeOut = 0.06f, kCopeHigh = 0.05f, kCopeDeep = 0.16f; // the stones on top of a wall
constexpr f32 kCopeFrom = 0.7f; // m: lower ones have none
constexpr f32 kInto = 0.06f;    // m: so far a wall goes into the lower ground

Vec3 corner3(i32 x, i32 y, u32 k, f32 high) { return {static_cast<f32>(x + (k == 1 || k == 2 ? 1 : 0)) * Relief::kCell, high, static_cast<f32>(y + (k >= 2 ? 1 : 0)) * Relief::kCell}; }
Vec3 toward(i32 way) { return {static_cast<f32>(kAround[way][0]), 0, static_cast<f32>(kAround[way][1])}; }
} // namespace

void Relief::make(u32 width, u32 height, Span<const i8> levels, Span<const u8> kinds) {
    clear();
    m_beyond = false, m_low = m_high = 0.0f;
    for (const i8 level : levels) m_flat = m_flat && level == 0;
    if (m_flat || levels.size() < width * height) return void(m_flat = true);
    const i32 w = static_cast<i32>(width), h = static_cast<i32>(height);
    m_wide = w + 2 * kMargin, m_deep = h + 2 * kMargin;
    const u32 all = static_cast<u32>(m_wide * m_deep);
    m_level.resize(all), m_kind.resize(all), m_way.resize(all), m_corner.resize(all * 4), m_normal.resize(all * 4);
    for (i32 y = -kMargin; y < h + kMargin; ++y) {
        for (i32 x = -kMargin; x < w + kMargin; ++x) {
            const i32 bx = clamp(x, 0, w - 1), by = clamp(y, 0, h - 1), off = max(abs(x - bx), abs(y - by));
            const u32 of = static_cast<u32>(by * w + bx), at = index(x, y);
            const f32 here = static_cast<f32>(levels[of]);
            m_level[at] = off ? here * (1.0f - smoothstep(0.0f, static_cast<f32>(kMargin), static_cast<f32>(off))) : here;
            m_kind[at] = of >= kinds.size() || (off && !(kinds[of] & Block)) ? u8{Loose} : kinds[of];
            m_beyond = m_beyond || (off == 1 && levels[of] != 0);
            m_low = min(m_low, here * kStep), m_high = max(m_high, here * kStep);
        }
    }
    for (i8& way : m_way) way = -1;
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) m_way[index(x, y)] = static_cast<i8>(stairsAt(x, y));
    }
    for (i32 y = -kMargin; y <= h + kMargin; ++y) {
        for (i32 x = -kMargin; x <= w + kMargin; ++x) bend(x, y);
    }
    for (i32 y = -kMargin; y < h + kMargin; ++y) {
        for (i32 x = -kMargin; x < w + kMargin; ++x) light(x, y);
    }
}

bool Relief::change(i32 x, i32 y, i32 level, u8 kind) {
    const i32 w = m_wide - 2 * kMargin, h = m_deep - 2 * kMargin;
    const u32 at = m_flat ? 0u : index(x, y);
    // (Ground at the edge goes on beyond it)
    if (m_flat || x < 0 || y < 0 || x >= w || y >= h || ((x == 0 || y == 0 || x == w - 1 || y == h - 1) && m_level[at] != static_cast<f32>(level))) return false;
    m_level[at] = static_cast<f32>(level), m_kind[at] = kind;
    m_low = min(m_low, m_level[at] * kStep), m_high = max(m_high, m_level[at] * kStep);
    const auto around = [&](i32 far, auto&& each) {
        for (i32 ny = max(y - far, -kMargin); ny <= min(y + far, h + kMargin - 1); ++ny) {
            for (i32 nx = max(x - far, -kMargin); nx <= min(x + far, w + kMargin - 1); ++nx) each(nx, ny);
        }
    };
    around(2, [&](i32 nx, i32 ny) { if (nx >= 0 && ny >= 0 && nx < w && ny < h) m_way[index(nx, ny)] = static_cast<i8>(stairsAt(nx, ny)); });
    around(4, [&](i32 nx, i32 ny) { bend(nx, ny); });
    around(5, [&](i32 nx, i32 ny) { light(nx, ny); });
    return true;
}

// Light falls on it as on one ground: the normal of a corner is that of all cells that meet there at one height. A floor is
// level to its very edge
void Relief::light(i32 x, i32 y) {
    const u32 at = index(x, y);
    for (u32 k = 0; k < 4; ++k) {
        Vec3 sum{};
        const i32 lx = x + (k == 1 || k == 2 ? 1 : 0), ly = y + (k >= 2 ? 1 : 0);
        for (u32 c = 0; c < 4; ++c) { // the cell whose corner c lies there
            const i32 cx = lx - (c == 1 || c == 2 ? 1 : 0), cy = ly - (c >= 2 ? 1 : 0);
            const f32* const of = &m_corner[index(cx, cy) * 4];
            if (abs(of[c] - m_corner[at * 4 + k]) > kSame || way(cx, cy) >= 0 || (m_kind[index(cx, cy)] & Block)) continue;
            sum += normalize(Vec3{(of[0] + of[3] - of[1] - of[2]) * 0.5f / kCell, 1.0f, (of[0] + of[1] - of[2] - of[3]) * 0.5f / kCell});
        }
        m_normal[at * 4 + k] = (m_kind[at] & Level) || m_way[at] >= 0 || lengthSquared(sum) < 0.01f ? Vec3{0, 1, 0} : normalize(sum);
    }
}

// The first way up, from the north on: to a neighbor that is as much higher as one flight takes, with a place to come from on
// the other side, or another flight that ends here
i32 Relief::stairsAt(i32 x, i32 y) const {
    if (!(m_kind[index(x, y)] & Stairs)) return -1;
    const auto rise = [&](i32 fx, i32 fy, i32 tx, i32 ty) { return m_level[index(tx, ty)] - m_level[index(fx, fy)]; };
    const auto climbs = [](f32 levels) { return levels > static_cast<f32>(kWalkUp) + kSame && levels < static_cast<f32>(kStairsMost) + kSame; };
    for (i32 k = 0; k < 4; ++k) {
        const i32 tx = x + kAround[k][0], ty = y + kAround[k][1], fx = x - kAround[k][0], fy = y - kAround[k][1];
        if ((m_kind[index(tx, ty)] & Shut) || (m_kind[index(fx, fy)] & Shut) || !climbs(rise(x, y, tx, ty))) continue;
        if (abs(rise(fx, fy, x, y)) < static_cast<f32>(kWalkUp) + kSame || ((m_kind[index(fx, fy)] & Stairs) && climbs(rise(fx, fy, x, y)))) return k;
    }
    return -1;
}

// In levels: what a cell wants its corner to be
f32 Relief::own(u32 cell, u32 corner) const {
    const i32 k = m_way[cell];
    if (k < 0 || (static_cast<i32>(corner) != k && static_cast<i32>(corner) != (k + 1) % 4)) return m_level[cell];
    return m_level[static_cast<u32>(static_cast<i32>(cell) + kAround[k][1] * m_wide + kAround[k][0])];
}

// The corner where four cells meet. Those that are one slope share it; between others the ground breaks off there
void Relief::bend(i32 x, i32 y) {
    constexpr i32 kCells[4][2] = {{-1, -1}, {0, -1}, {0, 0}, {-1, 0}};
    constexpr u32 kCorners[4] = {2, 3, 0, 1};
    u32 cells[4], group[4];
    f32 wants[4];
    bool stiff[4], there[4];
    for (u32 i = 0; i < 4; ++i) {
        const i32 cx = x + kCells[i][0], cy = y + kCells[i][1];
        there[i] = cx >= -kMargin && cy >= -kMargin && cx < m_wide - kMargin && cy < m_deep - kMargin;
        cells[i] = index(cx, cy), group[i] = i, wants[i] = own(cells[i], kCorners[i]), stiff[i] = (m_kind[cells[i]] & Level) || m_way[cells[i]] >= 0;
    }
    for (u32 i = 0; i < 4; ++i) {
        const u32 next = (i + 1) % 4, a = group[i], b = group[next];
        if (a == b || ((m_kind[cells[i]] | m_kind[cells[next]]) & Block) || abs(wants[i] - wants[next]) > static_cast<f32>(kWalkUp) + kSame) continue;
        for (u32& g : group) g = g == b ? a : g;
    }
    for (u32 i = 0; i < 4; ++i) {
        if (!there[i]) continue;
        f32 firm = 0.0f, loose = 0.0f, firms = 0.0f, looses = 0.0f;
        for (u32 j = 0; j < 4; ++j) {
            if (group[j] != group[i]) continue;
            if (stiff[j]) firm += wants[j], firms += 1.0f;
            else loose += wants[j], looses += 1.0f;
        }
        m_corner[cells[i] * 4 + kCorners[i]] = (stiff[i] ? wants[i] : firms > 0.0f ? firm / firms : loose / looses) * kStep;
    }
}

bool Relief::passes(i32 ax, i32 ay, i32 bx, i32 by) const {
    if (m_flat) return true;
    const i32 dx = bx - ax, dy = by - ay;
    if (dx != 0 && dy != 0) return (passes(ax, ay, bx, ay) && passes(bx, ay, bx, by)) || (passes(ax, ay, ax, by) && passes(ax, by, bx, by));
    const i32 up = dx ? (dx > 0 ? 1 : 3) : dy > 0 ? 2 : 0, down = (up + 2) % 4;
    const i32 a = way(ax, ay), b = way(bx, by);
    // Over the top of a flight, whichever way one goes; onto another flight only if that goes on the same way
    if (a == up) return b < 0 || b == up;
    if (b == down) return a < 0 || a == down;
    if (abs(level(ax, ay) - level(bx, by)) > static_cast<f32>(kWalkUp) + kSame) return false;
    // From the foot of a flight; beside it only onto the same broad one
    if (a >= 0 && a != down) return b == a && sameStairs(ax, ay, bx, by);
    if (b >= 0 && b != up) return a == b && sameStairs(ax, ay, bx, by);
    return true;
}

bool Relief::sameStairs(i32 x, i32 y, i32 nx, i32 ny) const {
    const i32 k = way(x, y);
    return k >= 0 && way(nx, ny) == k && abs(level(x, y) - level(nx, ny)) < kSame && abs(level(x + kAround[k][0], y + kAround[k][1]) - level(nx + kAround[k][0], ny + kAround[k][1])) < kSame;
}

// Not between two cells of one flight, and not where the ground beside them is as high as their top
bool Relief::cheek(i32 x, i32 y, i32 side) const {
    const i32 k = way(x, y), nx = x + kAround[side][0], ny = y + kAround[side][1];
    if (k < 0 || (m_kind[index(nx, ny)] & Block) || sameStairs(x, y, nx, ny)) return false;
    const u32 a = static_cast<u32>((side + 2) % 4), b = static_cast<u32>((side + 3) % 4); // its corners along this edge
    return min(corner(nx, ny, a), corner(nx, ny, b)) < floor(x + kAround[k][0], y + kAround[k][1]) - 0.1f || way(nx, ny) >= 0;
}

f32 Relief::cheekAt(i32 x, i32 y, f32 part) const {
    const i32 k = way(x, y);
    const f32 foot = floor(x, y), rise = floor(x + kAround[k][0], y + kAround[k][1]) - foot;
    return foot + min(rise * (part + 1.0f / static_cast<f32>(stepsFor(rise))) + kCheekHigh, rise + kCheekHigh);
}

bool Relief::onCheek(f32 px, f32 pz) const {
    const i32 x = static_cast<i32>(nt::floor(px / kCell)), y = static_cast<i32>(nt::floor(pz / kCell)), k = way(x, y);
    if (k < 0) return false;
    const f32 u = px / kCell - static_cast<f32>(x), v = pz / kCell - static_cast<f32>(y), across = k % 2 ? v : u; // from the north, or from the west
    const i32 before = k % 2 ? 0 : 3;
    return (across < kCheek / kCell && cheek(x, y, before)) || (across > 1.0f - kCheek / kCell && cheek(x, y, (before + 2) % 4));
}

f32 Relief::at(f32 px, f32 pz, f32 radius) const {
    if (m_flat) return 0.0f;
    const i32 x = static_cast<i32>(nt::floor(px / kCell)), y = static_cast<i32>(nt::floor(pz / kCell));
    if (x < -kMargin || y < -kMargin || x >= m_wide - kMargin || y >= m_deep - kMargin) return 0.0f;
    const f32 u = px / kCell - static_cast<f32>(x), v = pz / kCell - static_cast<f32>(y);
    if (const i32 k = way(x, y); k >= 0) {
        const f32 part = k == 0 ? 1.0f - v : k == 1 ? u : k == 2 ? v : 1.0f - u, across = k == 0 ? u : k == 1 ? v : k == 2 ? 1.0f - u : 1.0f - v; // from its left side
        const f32 foot = floor(x, y), rise = floor(x + kAround[k][0], y + kAround[k][1]) - foot, steps = static_cast<f32>(stepsFor(rise));
        if ((across < kCheek / kCell && cheek(x, y, (k + 3) % 4)) || (across > 1.0f - kCheek / kCell && cheek(x, y, (k + 1) % 4))) return cheekAt(x, y, part);
        return foot + rise * (min(nt::floor((part + radius / kCell) * steps), steps - 1.0f) + 1.0f) / steps;
    }
    // Four triangles that meet in its middle
    const f32* const c = &m_corner[index(x, y) * 4];
    const f32 middle = 0.25f * (c[0] + c[1] + c[2] + c[3]);
    const f32 edges[4] = {v, 1.0f - u, 1.0f - v, u}; // how far from the northern, eastern, southern, western one
    u32 near = 0;
    for (u32 k = 1; k < 4; ++k) near = edges[k] < edges[near] ? k : near;
    const f32 in = 2.0f * edges[near], along = near == 0 ? u : near == 1 ? v : near == 2 ? 1.0f - u : 1.0f - v;
    const f32 from = c[near], to = c[(near + 1) % 4];
    return from * (1.0f - in) + (to - from) * (along - 0.5f * in) + middle * in;
}

Vec2 Relief::slope(f32 x, f32 z) const {
    if (m_flat) return {};
    const i32 cx = static_cast<i32>(nt::floor(x / kCell)), cy = static_cast<i32>(nt::floor(z / kCell));
    if (way(cx, cy) >= 0) return {};
    const f32* const c = &m_corner[index(cx, cy) * 4];
    return {(c[1] + c[2] - c[0] - c[3]) * 0.5f / kCell, (c[2] + c[3] - c[0] - c[1]) * 0.5f / kCell};
}

void Relief::cell(i32 x, i32 y, Array<Quad>& out, bool coping) const {
    if (!m_flat && (m_kind[index(x, y)] & Block)) return;
    const auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal, Skin skin) { out.push(Quad{{a, b, c, d}, {normal, normal, normal, normal}, skin, x, y}); };
    if (const i32 k = way(x, y); k >= 0) {
        const Vec3 along = toward(k), right = toward((k + 1) % 4);
        const f32 foot = floor(x, y), rise = floor(x + kAround[k][0], y + kAround[k][1]) - foot;
        const u32 steps = stepsFor(rise);
        const Vec3 from = Vec3{(static_cast<f32>(x) + 0.5f) * kCell, 0, (static_cast<f32>(y) + 0.5f) * kCell} - along * (0.5f * kCell);
        const bool leftWall = cheek(x, y, (k + 3) % 4), rightWall = cheek(x, y, (k + 1) % 4);
        const Vec3 l = right * (-0.5f * kCell + (leftWall ? kCheek : 0.0f)), r = right * (0.5f * kCell - (rightWall ? kCheek : 0.0f)), up{0, 1, 0};
        for (u32 i = 0; i < steps; ++i) {
            const f32 low = foot + rise * static_cast<f32>(i) / static_cast<f32>(steps), high = foot + rise * static_cast<f32>(i + 1) / static_cast<f32>(steps);
            const Vec3 front = from + along * (kCell * static_cast<f32>(i) / static_cast<f32>(steps)), back = from + along * (kCell * static_cast<f32>(i + 1) / static_cast<f32>(steps));
            quad(front + l + up * (low - (i ? 0.0f : kInto)), front + r + up * (low - (i ? 0.0f : kInto)), front + r + up * high, front + l + up * high, -along, Skin::Riser);
            quad(front + l + up * high, front + r + up * high, back + r + up * high, back + l + up * high, up, Skin::Tread);
        }
        // The low walls along its sides: their outer faces are those of the edges
        const f32 bend = 1.0f - 1.0f / static_cast<f32>(steps); // from there on they are level
        for (i32 side = 0; side < 2; ++side) {
            if (!(side ? rightWall : leftWall)) continue;
            const Vec3 outer = right * (side ? 0.5f * kCell : -0.5f * kCell), inner = side ? r : l, in = right * (side ? -1.0f : 1.0f);
            const f32 parts[3] = {0.0f, bend, 1.0f};
            for (u32 i = 0; i < 2; ++i) {
                const Vec3 a = from + along * (parts[i] * kCell), b = from + along * (parts[i + 1] * kCell), ha = up * cheekAt(x, y, parts[i]), hb = up * cheekAt(x, y, parts[i + 1]);
                const Vec3 top = normalize(cross(b + hb - a - ha, right)), wall = up * foot;
                quad(a + outer + ha, a + inner + ha, b + inner + hb, b + outer + hb, top.y < 0.0f ? -top : top, Skin::Coping);
                quad(a + inner + wall, b + inner + wall, b + inner + hb, a + inner + ha, in, Skin::Side);
            }
            const Vec3 a = from, b = from + along * kCell, ha = up * cheekAt(x, y, 0.0f), hb = up * cheekAt(x, y, 1.0f);
            quad(a + outer + up * (foot - kInto), a + inner + up * (foot - kInto), a + inner + ha, a + outer + ha, -along, Skin::Side);
            quad(b + outer + up * (foot + rise - kInto), b + inner + up * (foot + rise - kInto), b + inner + hb, b + outer + hb, along, Skin::Side);
        }
    } else {
        const u32 at = index(x, y) * 4;
        const f32* const c = &m_corner[at];
        const Vec3* const n = &m_normal[at];
        const Vec3 p[4] = {corner3(x, y, 0, c[0]), corner3(x, y, 1, c[1]), corner3(x, y, 2, c[2]), corner3(x, y, 3, c[3])};
        if (abs(c[0] + c[2] - c[1] - c[3]) < kSame) out.push(Quad{{p[0], p[1], p[2], p[3]}, {n[0], n[1], n[2], n[3]}, Skin::Ground, x, y});
        else {
            const Vec3 middle = (p[0] + p[1] + p[2] + p[3]) * 0.25f, normal = normalize(n[0] + n[1] + n[2] + n[3]);
            for (u32 i = 0; i < 4; ++i) out.push(Quad{{p[i], p[(i + 1) % 4], middle, middle}, {n[i], n[(i + 1) % 4], normal, normal}, Skin::Ground, x, y});
        }
    }
    edge(x, y, true, coping, out), edge(x, y, false, coping, out);
}

// What stands between a cell and the one to its west or its north, from the lower ground to the higher one. It runs out where they
// meet
void Relief::edge(i32 x, i32 y, bool west, bool coping, Array<Quad>& out) const {
    const i32 nx = west ? x - 1 : x, ny = west ? y : y - 1;
    if (m_flat || ((m_kind[index(x, y)] | m_kind[index(nx, ny)]) & Block) || sameStairs(x, y, nx, ny)) return;
    const Vec3 from = corner3(x, y, 0, 0.0f), along = west ? Vec3{0, 0, kCell} : Vec3{kCell, 0, 0}, away = west ? Vec3{-1, 0, 0} : Vec3{0, 0, -1};
    // How high each side is along it. Beside stairs it is the low wall along them, or their foot where the ground beside them is higher
    struct Side {
        f32 a, b;
        i32 x, y, way;
        bool wall;
    };
    const auto sideOf = [&](i32 cx, i32 cy, u32 k, u32 l, i32 side) {
        Side s{corner(cx, cy, k), corner(cx, cy, l), cx, cy, way(cx, cy), false};
        if (s.way < 0 || s.way % 2 == side % 2) return Side{s.a, s.b, cx, cy, -1, false}; // (the front of a flight, or its top)
        s.wall = cheek(cx, cy, side);
        if (!s.wall) s.a = s.b = floor(cx, cy), s.way = -1;
        return s;
    };
    const Side mine = west ? sideOf(x, y, 0, 3, 3) : sideOf(x, y, 0, 1, 0), other = west ? sideOf(nx, ny, 1, 2, 1) : sideOf(nx, ny, 3, 2, 2);
    const auto high = [&](const Side& s, f32 part) { return s.way < 0 ? lerp(s.a, s.b, part) : cheekAt(s.x, s.y, s.way == 1 || s.way == 2 ? part : 1.0f - part); };
    f32 cuts[5] = {0.0f, 1.0f};
    u32 count = 2;
    const Side* const both[] = {&mine, &other};
    for (const Side* const s : both) { // where a low wall stops rising
        if (s->way < 0) continue;
        const f32 flat = 1.0f / static_cast<f32>(stepsFor(floor(s->x + kAround[s->way][0], s->y + kAround[s->way][1]) - floor(s->x, s->y)));
        const f32 cut = s->way == 1 || s->way == 2 ? 1.0f - flat : flat;
        u32 i = count++;
        for (; i > 0 && cuts[i - 1] > cut; --i) cuts[i] = cuts[i - 1];
        cuts[i] = cut;
    }
    const auto face = [&](f32 p, f32 q, f32 lowP, f32 lowQ, f32 highP, f32 highQ, const Side& top, Vec3 normal) {
        const Vec3 a = from + along * p, b = from + along * q, up{0, 1, 0};
        const f32 into = highP - lowP > kSame || highQ - lowQ > kSame ? kInto : 0.0f;
        out.push(Quad{{a + up * (lowP - into), b + up * (lowQ - into), b + up * highQ, a + up * highP}, {normal, normal, normal, normal}, Skin::Side, top.x, top.y});
        if (!coping || top.way >= 0 || max(highP - lowP, highQ - lowQ) < kCopeFrom) return;
        const Vec3 out1 = normal * kCopeOut, in = -normal * kCopeIn, sideways = normalize(along);
        const auto stone = [&](Vec3 c, Vec3 d, Vec3 e, Vec3 f, Vec3 n) { out.push(Quad{{c, d, e, f}, {n, n, n, n}, Skin::Coping, top.x, top.y}); };
        const Vec3 ta = a + up * (highP + kCopeHigh), tb = b + up * (highQ + kCopeHigh), deep = up * kCopeDeep, thin = up * (kCopeHigh + kInto);
        Vec3 slant = normalize(cross(tb - ta, normal));
        slant = slant.y < 0.0f ? -slant : slant;
        stone(ta + out1, tb + out1, tb + in, ta + in, slant);
        stone(ta + out1 - deep, tb + out1 - deep, tb + out1, ta + out1, normal);
        stone(ta + in - thin, tb + in - thin, tb + in, ta + in, -normal);
        stone(ta + out1 - deep, ta - deep, tb - deep, tb + out1 - deep, -up);
        stone(ta + in - thin, ta + out1 - thin, ta + out1, ta + in, -sideways), stone(tb + in - thin, tb + out1 - thin, tb + out1, tb + in, sideways);
    };
    for (u32 i = 0; i + 1 < count; ++i) {
        const f32 p = cuts[i], q = cuts[i + 1];
        const f32 mp = high(mine, p), mq = high(mine, q), op = high(other, p), oq = high(other, q), dp = mp - op, dq = mq - oq;
        if (max(abs(dp), abs(dq)) < kSame || q - p < kSame) continue;
        if (dp > -kSame && dq > -kSame) face(p, q, op, oq, mp, mq, mine, away);
        else if (dp < kSame && dq < kSame) face(p, q, mp, mq, op, oq, other, -away);
        else { // they cross: each is higher on its own end
            const f32 part = dp / (dp - dq), m = lerp(p, q, part), meets = lerp(mp, mq, part);
            if (dp > 0.0f) face(p, m, op, meets, mp, meets, mine, away), face(m, q, meets, mq, meets, oq, other, -away);
            else face(p, m, mp, meets, op, meets, other, -away), face(m, q, meets, oq, meets, mq, mine, away);
        }
    }
}

} // namespace nt::packs::places
