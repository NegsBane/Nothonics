#include "Stamps.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models::skin {

namespace {

struct Reader {
    const char* at;
    const char* end;

    void skip() {
        while (at < end && (*at == ' ' || *at == ',' || *at == '\n')) ++at;
    }
    bool number(f32& out) {
        skip();
        const char* const begin = at;
        bool minus = false;
        if (at < end && (*at == '-' || *at == '+')) minus = *at++ == '-';
        f32 value = 0.0f, part = 1.0f;
        bool any = false;
        while (at < end && *at >= '0' && *at <= '9') value = value * 10.0f + static_cast<f32>(*at++ - '0'), any = true;
        if (at < end && *at == '.') {
            ++at;
            while (at < end && *at >= '0' && *at <= '9') part *= 0.1f, value += part * static_cast<f32>(*at++ - '0'), any = true;
        }
        if (!any) return at = begin, false;
        return out = minus ? -value : value, true;
    }
    bool point(Vec2& p) { return number(p.x) && number(p.y); }
};

using Line = Array<Vec2>;

void curve(Line& line, Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    const f32 way = length(b - a) + length(c - b) + length(d - c);
    const u32 steps = clamp(static_cast<u32>(way * 0.35f) + 3u, 4u, 40u);
    for (u32 i = 1; i <= steps; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(steps), u = 1.0f - t;
        line.push(a * (u * u * u) + b * (3.0f * u * u * t) + c * (3.0f * u * t * t) + d * (t * t * t));
    }
}

bool readPath(Reader& in, Array<Line>& lines) {
    Vec2 now{};
    char what = 0;
    for (;;) {
        in.skip();
        if (in.at >= in.end || *in.at == ';') return true;
        if (*in.at >= 'A' && *in.at <= 'Z') what = *in.at++;
        if (what == 'Z') {
            if (!lines.empty() && !lines.back().empty()) lines.back().push(Vec2(lines.back()[0])), now = lines.back()[0];
            what = 0;
            continue;
        }
        Vec2 a, b, c;
        if (what == 'M') {
            if (!in.point(a)) return false;
            lines.push(Line{}), lines.back().push(a), now = a, what = 'L';
            continue;
        }
        if (lines.empty()) return false;
        if (what == 'L') {
            if (!in.point(a)) return false;
            lines.back().push(a), now = a;
        } else if (what == 'Q') {
            if (!in.point(a) || !in.point(b)) return false;
            curve(lines.back(), now, now + (a - now) * (2.0f / 3.0f), b + (a - b) * (2.0f / 3.0f), b), now = b;
        } else if (what == 'C') {
            if (!in.point(a) || !in.point(b) || !in.point(c)) return false;
            curve(lines.back(), now, a, b, c), now = c;
        } else return false;
    }
}

struct Edge {
    Vec2 a, b; // downwards
    i32 way;
};

struct Extent {
    u32 x0 = 0, y0 = 0, x1 = 0, y1 = 0; // without the last ones
};
// How much of each point the edges enclose, and where that is: only there `out` says something. winding: everything that is wound
// around at all; otherwise every second area
Extent cover(const Array<Edge>& edges, u32 size, bool winding, Array<f32>& out) {
    constexpr u32 kRows = 4;
    out.resize(size * size);
    if (edges.empty()) return {};
    Vec2 low{1e9f, 1e9f}, high{-1e9f, -1e9f};
    for (const Edge& e : edges) low = {min(low.x, min(e.a.x, e.b.x)), min(low.y, e.a.y)}, high = {max(high.x, max(e.a.x, e.b.x)), max(high.y, e.b.y)};
    const auto inside = [&](f32 v) { return static_cast<u32>(clamp(v, 0.0f, static_cast<f32>(size))); };
    const Extent there{inside(low.x - 1.0f), inside(low.y - 1.0f), inside(high.x + 2.0f), inside(high.y + 2.0f)};
    for (u32 y = there.y0; y < there.y1; ++y) {
        for (u32 x = there.x0; x < there.x1; ++x) out[y * size + x] = 0.0f;
    }
    struct Crossing {
        f32 x;
        i32 way;
    };
    // Edges by the row in which they begin
    Array<Array<u32>> begins;
    begins.resize(size);
    for (u32 i = 0; i < edges.size(); ++i) {
        const f32 top = max(edges[i].a.y, 0.0f);
        if (top < static_cast<f32>(size) && edges[i].b.y > 0.0f) begins[static_cast<u32>(top)].push(i);
    }
    Array<u32> active;
    Array<Crossing> crossings;
    for (u32 y = there.y0; y < there.y1; ++y) {
        for (const u32 i : begins[y]) active.push(i);
        for (u32 i = active.size(); i-- > 0;) {
            if (edges[active[i]].b.y <= static_cast<f32>(y)) active[i] = active.back(), active.pop();
        }
        f32* const row = &out[y * size];
        for (u32 k = 0; k < kRows; ++k) {
            const f32 at = static_cast<f32>(y) + (static_cast<f32>(k) + 0.5f) / static_cast<f32>(kRows);
            crossings.clear();
            for (const u32 i : active) {
                const Edge& e = edges[i];
                if (at < e.a.y || at >= e.b.y) continue;
                const Crossing one{e.a.x + (e.b.x - e.a.x) * (at - e.a.y) / (e.b.y - e.a.y), e.way};
                u32 place = crossings.size();
                crossings.push(one);
                while (place > 0 && crossings[place - 1].x > one.x) crossings[place] = crossings[place - 1], --place;
                crossings[place] = one;
            }
            i32 wound = 0;
            for (u32 i = 0; i + 1 < crossings.size(); ++i) {
                wound += winding ? crossings[i].way : 1;
                if (winding ? wound == 0 : wound % 2 == 0) continue;
                const f32 from = clamp(crossings[i].x, 0.0f, static_cast<f32>(size)), to = clamp(crossings[i + 1].x, 0.0f, static_cast<f32>(size));
                if (to <= from) continue;
                const u32 first = min(static_cast<u32>(from), size - 1), last = min(static_cast<u32>(to), size - 1);
                constexpr f32 kPart = 1.0f / static_cast<f32>(kRows);
                if (first == last) row[first] += (to - from) * kPart;
                else {
                    row[first] += (static_cast<f32>(first + 1) - from) * kPart;
                    for (u32 x = first + 1; x < last; ++x) row[x] += kPart;
                    row[last] += (to - static_cast<f32>(last)) * kPart;
                }
            }
        }
    }
    return there;
}

void addEdge(Array<Edge>& edges, Vec2 a, Vec2 b) {
    if (a.y == b.y) return;
    if (a.y < b.y) edges.push(Edge{a, b, 1});
    else edges.push(Edge{b, a, -1});
}
// All around the same way, so that pieces of a line that lie over each other add up
void addShape(Array<Edge>& edges, const Vec2* points, u32 count) {
    f32 area = 0.0f;
    for (u32 i = 0; i < count; ++i) area += points[i].x * points[(i + 1) % count].y - points[i].y * points[(i + 1) % count].x;
    for (u32 i = 0; i < count; ++i) {
        const Vec2 a = points[i], b = points[(i + 1) % count];
        if (area >= 0.0f) addEdge(edges, a, b);
        else addEdge(edges, b, a);
    }
}

void stroke(Array<Edge>& edges, const Line& line, f32 half) {
    const u32 kRound = half < 4.0f ? 10 : 20;
    Vec2 circle[20];
    for (u32 i = 0; i < kRound; ++i) circle[i] = {cos(kTwoPi * static_cast<f32>(i) / static_cast<f32>(kRound)), sin(kTwoPi * static_cast<f32>(i) / static_cast<f32>(kRound))};
    for (u32 i = 0; i < line.size(); ++i) {
        // Round at its ends and where it turns; in a gentle bend the boxes meet well enough
        bool bends = i == 0 || i + 1 == line.size();
        if (!bends) {
            const Vec2 in = line[i] - line[i - 1], out = line[i + 1] - line[i];
            const f32 l = length(in) * length(out);
            bends = l < 1e-9f || dot(in, out) <= 0.0f || abs(in.x * out.y - in.y * out.x) / l * half > 0.30f;
        }
        if (bends) {
            Vec2 round[20];
            for (u32 k = 0; k < kRound; ++k) round[k] = line[i] + circle[k] * half;
            addShape(edges, round, kRound);
        }
        if (i + 1 == line.size()) break;
        const Vec2 d = line[i + 1] - line[i];
        const f32 l = length(d);
        if (l < 1e-5f) continue;
        const Vec2 n{-d.y / l * half, d.x / l * half};
        const Vec2 box[4] = {line[i] + n, line[i + 1] + n, line[i + 1] - n, line[i] - n};
        addShape(edges, box, 4);
    }
}

} // namespace

// A design while it is drawn, one of its paths after the other
struct Designs::Drawing {
    Drawing(StringView path, u32 size, bool around) : in{path.data(), path.data() + path.size()}, size(size), around(around) {
        one.resize(size * size), two.resize(size * size);
        for (f32& v : one) v = 0.0f;
        for (f32& v : two) v = 0.0f;
    }
    bool step(); // false: that was all, or the path is wrong
    void finish(Mask& mask) const;
    Reader in;
    u32 size, design = kNoDesign;
    bool around, right = true;
    Array<f32> one, two, now;
    Array<Line> lines;
    Array<Edge> edges;
};

bool Designs::Drawing::step() {
    const f32 scale = static_cast<f32>(size) / 100.0f;
    in.skip();
    if (in.at < in.end && *in.at == ';') ++in.at;
    in.skip();
    if (in.at >= in.end) return false;
    const char color = *in.at++;
    const char kind = in.at < in.end ? *in.at++ : ' ';
    f32 wide = 0.0f;
    if (color < '0' || color > '2' || (kind != 's' && kind != 'f' && kind != 'n') || (kind == 's' && !in.number(wide))) {
        return right = false;
    }
    lines.clear(), edges.clear();
    right = readPath(in, lines);
    for (Line& line : lines) {
        for (Vec2& p : line) p = (p + Vec2{50.0f, 50.0f}) * scale;
    }
    // What goes around comes in again on the other side
    const u32 plain = lines.size();
    for (u32 i = 0; around && i < plain; ++i) {
        for (u32 k = 0; k < 2; ++k) {
            Line moved = lines[i];
            for (Vec2& p : moved) p.x += k ? static_cast<f32>(size) : -static_cast<f32>(size);
            lines.push(move(moved));
        }
    }
    for (const Line& line : lines) {
        if (kind == 's') stroke(edges, line, max(wide * 0.5f * scale, 0.35f));
        else if (kind == 'n') addShape(edges, line.data(), line.size());
        else {
            for (u32 i = 0; i < line.size(); ++i) addEdge(edges, line[i], line[(i + 1) % line.size()]);
        }
    }
    const Extent there = cover(edges, size, kind != 'f', now);
    for (u32 y = there.y0; y < there.y1; ++y) {
        for (u32 i = y * size + there.x0; i < y * size + there.x1; ++i) {
            if (now[i] <= 0.0f) continue;
            const f32 a = min(now[i], 1.0f), stays = 1.0f - a;
            one[i] = one[i] * stays + (color == '1' ? a : 0.0f), two[i] = two[i] * stays + (color == '2' ? a : 0.0f);
        }
    }
    return right;
}

void Designs::Drawing::finish(Mask& mask) const {
    mask.levels.clear();
    Mask::Level& first = mask.levels.emplace();
    first.size = size, first.both.resize(size * size * 2);
    for (u32 i = 0; i < size * size; ++i) first.both[i * 2] = static_cast<u8>(one[i] * 255.0f + 0.5f), first.both[i * 2 + 1] = static_cast<u8>(two[i] * 255.0f + 0.5f);
    for (u32 s = size / 2; s >= 8; s /= 2) {
        Mask::Level next;
        next.size = s, next.both.resize(s * s * 2);
        const Mask::Level& last = mask.levels.back();
        for (u32 y = 0; y < s; ++y) {
            for (u32 x = 0; x < s; ++x) {
                for (u32 c = 0; c < 2; ++c) {
                    const u8* const p = &last.both[(y * 2 * last.size + x * 2) * 2 + c];
                    next.both[(y * s + x) * 2 + c] = static_cast<u8>((p[0] + p[2] + p[last.size * 2] + p[last.size * 2 + 2] + 2) / 4);
                }
            }
        }
        mask.levels.push(move(next));
    }
}

bool drawMask(StringView path, u32 size, bool around, Mask& mask) {
    Designs::Drawing drawing(path, size, around);
    while (drawing.step()) {}
    drawing.finish(mask);
    return drawing.right;
}

Vec2 Mask::sample(Vec2 at, f32 step, bool around) const {
    if (levels.empty() || at.y < -1.02f || at.y > 1.02f || (!around && (at.x < -1.02f || at.x > 1.02f))) return {};
    u32 level = 0;
    while (level + 1 < levels.size() && step * static_cast<f32>(levels[level + 1].size) * 0.5f > 0.75f) ++level;
    const Level& l = levels[level];
    const i32 size = static_cast<i32>(l.size);
    const f32 x = (at.x * 0.5f + 0.5f) * static_cast<f32>(size) - 0.5f, y = (at.y * 0.5f + 0.5f) * static_cast<f32>(size) - 0.5f;
    const f32 left = floor(x), top = floor(y), fx = x - left, fy = y - top;
    const i32 x0 = static_cast<i32>(left), y0 = static_cast<i32>(top);
    f32 sum[2] = {};
    for (i32 j = 0; j < 2; ++j) {
        for (i32 i = 0; i < 2; ++i) {
            i32 px = x0 + i;
            const i32 py = y0 + j;
            if (around) px = ((px % size) + size) % size;
            if (px < 0 || py < 0 || px >= size || py >= size) continue;
            const f32 w = (i ? fx : 1.0f - fx) * (j ? fy : 1.0f - fy);
            const u8* const p = &l.both[static_cast<u32>(py * size + px) * 2];
            sum[0] += w * static_cast<f32>(p[0]), sum[1] += w * static_cast<f32>(p[1]);
        }
    }
    return Vec2{sum[0], sum[1]} * (1.0f / 255.0f);
}

bool Designs::add(const JsonValue& json) {
    if (!json["designs"].isObject()) return false;
    for (const JsonMember& member : json["designs"].members()) {
        u32 at = find(member.key);
        if (at == kNoDesign) at = m_designs.size(), m_designs.push(Design{String(member.key), {}, false});
        m_drawing.reset(); // it reads from a path
        m_designs[at].path = String(member.value.asString());
        for (u32 i = m_drawn.size(); i-- > 0;) {
            if (m_drawn[i].design == at) m_drawn[i] = move(m_drawn.back()), m_drawn.pop();
        }
    }
    for (const JsonValue& name : json["around"].items()) {
        if (const u32 at = find(name.asString()); at != kNoDesign) m_designs[at].around = true;
    }
    return true;
}
bool Designs::parse(StringView text) {
    JsonDocument document;
    return document.parse(text) && add(document.root());
}
u32 Designs::find(StringView name) const {
    for (u32 i = 0; i < m_designs.size(); ++i) {
        if (m_designs[i].name.view() == name) return i;
    }
    return kNoDesign;
}
Designs::Designs() = default;
Designs::~Designs() = default;

bool Designs::draw(u32 design, u32 size) const {
    jobs::JobMutexGuard guard(m_lock);
    for (const Drawn& one : m_drawn) {
        if (one.design == design && one.size == size) return true;
    }
    if (!m_drawing || m_drawing->design != design || m_drawing->size != size) {
        m_drawing = makeUnique<Drawing>(m_designs[design].path.view(), size, m_designs[design].around);
        m_drawing->design = design;
        return false;
    }
    if (m_drawing->step()) return false;
    UniquePtr<Mask> mask = makeUnique<Mask>();
    m_drawing->finish(*mask), m_drawing.reset();
    m_drawn.push(Drawn{design, size, move(mask)});
    return true;
}

const Mask& Designs::mask(u32 design, u32 size) const {
    jobs::JobMutexGuard guard(m_lock);
    for (const Drawn& one : m_drawn) {
        if (one.design == design && one.size == size) return *one.mask;
    }
    UniquePtr<Mask> mask = makeUnique<Mask>();
    drawMask(m_designs[design].path.view(), size, m_designs[design].around, *mask);
    m_drawn.push(Drawn{design, size, move(mask)});
    return *m_drawn.back().mask;
}

} // namespace nt::packs::models::skin
