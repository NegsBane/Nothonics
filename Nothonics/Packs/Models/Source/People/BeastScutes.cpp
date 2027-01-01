#include "BeastKit.h"

#include <Nothonics/Core/UniquePtr.h>

// Scutes: small horny shields that overlap like tiles, in close rows along the back, over the shoulders and on all that is exposed.
// The largest lie in the middle. To the sides they become smaller, flatter and more like the skin, until they are lost in its own
// scales: nobody wears them, they have grown. An exoskeleton covers the whole body: most of it is a second skin with a relief of the
// same shields (one picture), and only where it is thickest they are shapes of their own.
namespace nt::packs::models::beast {

using namespace characters;

namespace {

struct Shell {
    const Making& making;
    Shaper& shaper;
    Vec3 color, skin;    // what the plates are made of, and what is around them
    f32 size, spikes;
    render::MaterialId horn, hide; // for shapes, and for the second skin
};

// Where a line through a part of the body is, and what lies around it
struct Core {
    const Surface *skin, *more; // more: where the part goes on, as the trunk does at the shoulder
    Vec3 from, to;              // the middle of the part
    Vec3 back;                  // which way is 0 radians
    f32 far = 0.28f;            // no part is thicker
};

bool onCore(const Core& core, f32 t, f32 angle, Spot& spot) {
    const Vec3 axis = normalize(core.to - core.from), z = normalize(core.back - axis * dot(core.back, axis)), x = cross(axis, z), from = lerp(core.from, core.to, t), way = z * cos(angle) + x * sin(angle);
    Spot other;
    const bool a = core.skin->look(from, way, core.far, spot, true), b = core.more && core.more->look(from, way, core.far, other, true);
    if (b && (!a || other.far > spot.far)) spot = other;
    if (a || b) return true;
    spot.far = 0.11f, spot.at = from + way * spot.far, spot.normal = way;
    return false;
}

// --- One of them ----------------------------------------------------------------------------------------------------------

struct Scute {
    Vec3 at{}, down{0, -1, 0}, normal{0, 0, 1}; // the middle of its upper edge, which lies under the one above
    f32 width = 0.02f, length = 0.025f;
    f32 rise = 0.0016f, keel = 0.2f; // how far its end stands off, meters; the ridge in its middle, of its width
    Vec3 color{1.0f};
    Tie tie;
    bool fine = false; // with a rim of its own
};

void put(Shaper& shaper, const Scute& s) {
    const Vec3 down = normalize(s.down - s.normal * dot(s.down, s.normal)), beside = cross(s.normal, down);
    const f32 w = s.width * 0.5f;
    const auto point = [&](f32 x, f32 y, f32 high, f32 light, Vec2 lean) {
        Point p;
        p.at = s.at + beside * (x * w) + down * (y * s.length) + s.normal * high, p.color = s.color * light, p.tie = s.tie, p.uv = Vec2{0.078f, 0.0775f} + Vec2{x * w, y * s.length} * 0.1f; // a plain place in the picture of relief()
        struct Lit {
            Point p;
            Vec3 normal;
        };
        return Lit{p, normalize(s.normal + (beside * lean.x + down * lean.y) * 0.36f)}; // not far: drawn styles lay a line where a surface turns
    };
    const auto face = [&](const auto& a, const auto& b, const auto& c) { shaper.smooth({a.p, b.p, c.p}, a.normal, b.normal, c.normal); };
    const f32 high = s.keel * w;
    // A shield: straight above, round below. Dark at its edge, so that each is seen against the next one
    const auto al = point(-0.92f, 0.0f, -0.0004f, 0.74f, {-0.3f, 0.0f}), ar = point(0.92f, 0.0f, -0.0004f, 0.74f, {0.3f, 0.0f});
    const auto bl = point(-1.0f, 0.55f, s.rise * 0.35f, 0.64f, {-0.75f, 0.15f}), br = point(1.0f, 0.55f, s.rise * 0.35f, 0.64f, {0.75f, 0.15f});
    const auto cl = point(-0.58f, 0.90f, s.rise * 0.7f, 0.60f, {-0.55f, 0.55f}), cr = point(0.58f, 0.90f, s.rise * 0.7f, 0.60f, {0.55f, 0.55f});
    const auto tip = point(0.0f, 1.06f, s.rise, 0.64f, {0.0f, 0.75f}), top = point(0.0f, 0.0f, high * 0.4f, 0.9f, {0.0f, 0.0f});
    if (!s.fine) {
        const auto mid = point(0.0f, 0.60f, s.rise * 0.7f + high, 1.12f, {0.0f, 0.1f});
        face(al, bl, mid), face(bl, cl, mid), face(cl, tip, mid), face(tip, cr, mid), face(cr, br, mid), face(br, ar, mid);
        return;
    }
    const auto il = point(-0.72f, 0.54f, s.rise * 0.55f + high * 0.45f, 1.06f, {-0.35f, 0.05f}), ir = point(0.72f, 0.54f, s.rise * 0.55f + high * 0.45f, 1.02f, {0.35f, 0.05f});
    const auto low = point(0.0f, 0.86f, s.rise * 0.95f + high * 0.8f, 1.18f, {0.0f, 0.25f});
    face(al, bl, il), face(al, il, top), face(bl, cl, il), face(cl, low, il), face(cl, tip, low), face(tip, cr, low), face(cr, ir, low), face(cr, br, ir), face(br, ar, ir), face(ar, top, ir);
    face(top, il, low), face(top, low, ir);
}

// A spike on one of them
void thorn(const Shell& shell, Vec3 at, Vec3 normal, Vec3 down, f32 length, const Tie& tie) {
    const Vec3 way = normalize(normal + down * 0.5f);
    shell.shaper.cone(at - normal * 0.002f, at + way * length, length * 0.26f, 0.0f, shell.color * 1.1f, tie, 6);
}

// --- A field of them -------------------------------------------------------------------------------------------------------

struct Field {
    f32 from = 0.0f, to = 1.0f, angle = 0.0f; // along the core, and its middle line around it
    f32 width = 0.027f, least = 0.0075f;      // of those in the middle, and at the edge
    f32 reach = 0.17f;                        // meters to each side
    f32 ends = 0.25f;                         // the part of its length over which it fades above and below
    f32 keel = 0.30f;
    bool spiked = true;
    bool grown = true; // out of bare skin, and not out of the second one
};

// Columns of scutes down the body, each a little smaller than the one nearer to the middle, every second one half a step lower
void field(const Shell& shell, const Core& core, const Field& how, const Surface* linen) {
    const f32 long_ = distance(core.from, core.to);
    const Vec3 axis = (core.to - core.from) / long_;
    const u32 seed = shell.making.traits.seed();
    f32 far = 0.0f, width = how.width;
    for (u32 column = 0; far < how.reach && column < 40; ++column) {
        for (const f32 side : few(1.0f, -1.0f)) {
            if (column == 0 && side < 0.0f) continue;
            f32 t = how.from, around = 0.10f;
            u32 n = column * 977 + (side > 0.0f ? 0 : 511);
            t += (column % 2 ? 0.5f : 0.0f) * width * 0.8f / long_;
            while (t < how.to) {
                ++n;
                const f32 along = (t - how.from) / (how.to - how.from), end = smoothstep(0.0f, how.ends, along) * smoothstep(0.0f, how.ends, 1.0f - along), lost = saturate(1.0f - end * (1.0f - smoothstep(0.45f, 1.0f, far / how.reach)));
                const f32 w = max(width * lerp(0.42f, 1.0f, end), how.least);
                const f32 step = w * 0.82f / long_;
                // The middle line is straight; the others come closer to it where all are small
                Spot spot;
                const bool found = onCore(core, t, how.angle + side * far * lerp(0.62f, 1.0f, end) / max(around, 0.03f), spot);
                if (found) around = lerp(around, spot.far, 0.5f);
                t += step;
                // At the edge some are missing, and the skin is between them
                if (!found || lost > 0.28f + 0.70f * chance(seed + n, 61)) continue;
                Spot cloth;
                if (linen && !linen->empty() && linen->look(spot.at - spot.normal * 0.003f, spot.normal, 0.02f, cloth)) continue;
                const f32 luck = chance(seed + n, 62);
                Scute s;
                s.normal = spot.normal, s.down = axis, s.width = w * 1.06f, s.length = w * 1.26f, s.at = spot.at - axis * (w * 0.1f) + spot.normal * 0.0006f, s.tie = spot.tie;
                s.rise = (0.0008f + 0.065f * w) * (1.0f - 0.5f * lost), s.keel = how.keel * (1.0f - 0.7f * lost), s.fine = w > (how.grown ? 0.0165f : 0.0235f);
                s.color = mix(shell.color, how.grown ? shell.skin : shell.color * 0.95f, smoothstep(0.25f, 0.85f, lost)) * (0.90f + 0.18f * luck);
                put(shell.shaper, s);
                if (how.spiked && shell.spikes > 0.04f && w > 0.013f && column % 2 == 0 && n % 2 == 0) thorn(shell, s.at + s.down * (s.length * 0.6f) + s.normal * s.rise, s.normal, s.down, w * (0.5f + 1.5f * shell.spikes), s.tie);
            }
        }
        const f32 next = lerp(how.width, how.least, pow(saturate((far + width * 0.43f) / how.reach), 0.85f));
        far += (width + next) * 0.43f, width = next;
    }
}

// --- The second skin of an exoskeleton --------------------------------------------------------------------------------------------

// Where the second skin ends: a few rows of small ones, fewer and fewer, so that there is no seam
void fringe(const Shell& shell, const Core& core, f32 girth) {
    const u32 seed = shell.making.traits.seed(), count = static_cast<u32>(girth / 0.0088f);
    for (u32 row = 0; row < 4; ++row) {
        for (u32 i = 0; i < count; ++i) {
            const f32 lost = static_cast<f32>(row) / 3.0f, luck = chance(seed + row * 131 + i, 68);
            if (luck < 0.25f + 0.62f * abs(lost - 0.4f) * 1.4f) continue;
            Spot spot;
            if (!onCore(core, 0.15f + 0.20f * static_cast<f32>(row) + 0.05f * luck, kTwoPi * (static_cast<f32>(i) + (row % 2 ? 0.5f : 0.0f)) / static_cast<f32>(count), spot)) continue;
            Scute s;
            s.at = spot.at + spot.normal * 0.0012f, s.normal = spot.normal, s.down = normalize(core.to - core.from), s.width = 0.0094f, s.length = 0.0118f, s.rise = 0.0009f, s.keel = 0.12f, s.tie = spot.tie;
            s.color = mix(shell.color, shell.skin, 0.25f + 0.6f * lost) * (0.95f + 0.15f * luck);
            put(shell.shaper, s);
        }
    }
}

constexpr u32 kTile = 8, kTall = 8, kPixels = 256; // scutes across and down in the picture

struct Relief {
    asset::Image color, normal, drawn; // drawn: as drawn styles want it (MaterialDesc::tuftTexture), so that it stays clear from afar
};
// The same shields as above, as a picture that repeats: made once
const Relief& relief() {
    static UniquePtr<Relief> made;
    if (made) return *made;
    made = makeUnique<Relief>();
    Array<f32> high;
    high.resize(kPixels * kPixels);
    for (asset::Image* const image : few(&made->color, &made->normal, &made->drawn)) image->width = image->height = kPixels, image->channels = 4, image->pixels.resize(kPixels * kPixels * 4);
    // Two rows of one are all there is to it; the rest repeats them
    constexpr u32 kWide = kPixels / kTile, kHigh = kPixels / kTall * 2;
    for (u32 y = 0; y < kPixels; ++y) {
        for (u32 x = 0; x < kPixels; ++x) {
            if (x >= kWide || y >= kHigh) {
                const u32 a = x % kWide, b = y % kHigh;
                high[y * kPixels + x] = high[b * kPixels + a];
                for (asset::Image* const image : few(&made->color, &made->drawn)) for (u32 k = 0; k < 4; ++k) image->at(x, y)[k] = image->at(a, b)[k];
                continue;
            }
            const f32 u = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(kPixels) * static_cast<f32>(kTile), v = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(kPixels) * static_cast<f32>(kTall);
            f32 h = 0.0f, light = 0.35f;
            const i32 row = static_cast<i32>(floor(v));
            for (i32 r = row - 1; r <= row; ++r) { // the upper one lies on the lower one
                const f32 off = (r + 20) % 2 ? 0.5f : 0.0f, own = u - off, s = (own - floor(own)) * 2.0f - 1.0f, t = (v - static_cast<f32>(r)) / 1.55f;
                if (t < 0.0f || t >= 1.0f) continue;
                const f32 wide = t < 0.5f ? 1.0f : pow(max(1.0f - pow((t - 0.5f) * 2.0f, 2.4f), 0.0f), 0.55f), edge = min(wide - abs(s), (1.0f - t) * 2.2f);
                if (edge <= 0.0f) continue;
                const f32 inner = smoothstep(0.0f, 0.26f, edge), ridge = exp(-square(s * 4.0f)) * 0.22f;
                h = 0.35f * t + 0.45f * inner + ridge, light = (0.42f + 0.50f * inner + 0.5f * ridge) * (0.72f + 0.28f * smoothstep(0.05f, 0.45f, t));
                break;
            }
            high[y * kPixels + x] = h;
            const u8 c = static_cast<u8>(255.0f * linearToSrgb(saturate(light)));
            u8* const p = made->color.at(x, y);
            p[0] = p[1] = p[2] = c, p[3] = 255;
            u8* const d = made->drawn.at(x, y);
            d[0] = static_cast<u8>(255.0f * clamp((log2(max(light, 0.05f)) + 7.5f) / 8.0f, 0.0f, 1.0f)), d[1] = 128, d[2] = 0, d[3] = 128; // painted whole
        }
    }
    for (u32 y = 0; y < kPixels; ++y) {
        for (u32 x = 0; x < kPixels; ++x) {
            if (x >= kWide || y >= kHigh) {
                for (u32 k = 0; k < 4; ++k) made->normal.at(x, y)[k] = made->normal.at(x % kWide, y % kHigh)[k];
                continue;
            }
            const auto at = [&](u32 a, u32 b) { return high[b % kPixels * kPixels + a % kPixels]; };
            const Vec3 n = normalize(Vec3{(at(x + kPixels - 1, y) - at(x + 1, y)) * 2.6f, (at(x, y + 1) - at(x, y + kPixels - 1)) * 2.6f, 1.0f});
            u8* const p = made->normal.at(x, y);
            p[0] = static_cast<u8>(127.5f + 127.0f * n.x), p[1] = static_cast<u8>(127.5f + 127.0f * n.y), p[2] = static_cast<u8>(127.5f + 127.0f * n.z), p[3] = 255;
        }
    }
    return *made;
}

// The skin once more, a little farther out. At the hands, the feet and the head it sinks into it again
void hide(const Shell& shell, const Surface& skin, const Surface& linen, bool head) {
    if (skin.empty()) return;
    const Making& making = shell.making;
    struct Part {
        Vec3 from, along, z, x;
        f32 girth, flat;
    } parts[5];
    parts[0] = {{0, 1.6f, 0.008f}, {0, -1, 0}, {0, 0, 1}, {1, 0, 0}, 0.84f, 1.4f};
    for (u32 i = 0; i < 4; ++i) {
        const u32 joint = i == 0 ? kShoulderL : i == 1 ? kShoulderR : i == 2 ? kThighL : kThighR;
        const Mat4 frame = inverse(making.made.inverseBind[joint]);
        const Vec3 along = frame.transformVector({0, -1, 0}), z = frame.transformVector({0, 0, 1});
        parts[i + 1] = {frame.transformPoint({}), along, z, cross(along, z), i < 2 ? 0.25f : 0.42f, 1.0f};
    }
    shell.shaper.use(shell.hide);
    const f32 wide = 0.0125f * shell.size;
    const u32 count = static_cast<u32>(skin.points().size());
    Array<u32> index;
    index.resize(count * 15);
    const Span<const u32> corners = skin.corners();
    const auto partOf = [&](u32 i) {
        const Tie& tie = skin.tie(i);
        u32 best = 0;
        for (u32 k = 1; k < 4; ++k) best = tie.weight[k] > tie.weight[best] ? k : best;
        const u32 j = tie.joint[best];
        return j < kShoulderL ? 0u : j <= kWristL ? 1u : j <= kWristR ? 2u : j <= kAnkleL ? 3u : j <= kAnkleR ? 4u : 0u;
    };
    Array<f32> angles, whole;
    Array<u8> mine;
    angles.resize(count), whole.resize(count), mine.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const Vec3 p = skin.points()[i];
        mine[i] = static_cast<u8>(partOf(i));
        const Part& arm = parts[1 + (p.x > 0.0f)];
        const f32 hand = dot(p - arm.from, arm.along), foot = dot(p - parts[3 + (p.x > 0.0f)].from, parts[3 + (p.x > 0.0f)].along);
        whole[i] = (mine[i] == 1 || mine[i] == 2 ? 1.0f - smoothstep(0.44f, 0.525f, hand) : 1.0f) * (mine[i] >= 3 ? 1.0f - smoothstep(0.72f, 0.795f, foot) : 1.0f) * (1.0f - smoothstep(1.53f, 1.585f, p.y - 0.3f * max(p.z, 0.0f)));
    }
    // Under linen it lies close
    Array<f32> out_;
    out_.resize(count);
    for (u32 i = 0; i < count; ++i) {
        Spot cloth;
        const Vec3 p = skin.points()[i], n = skin.normals()[i];
        const bool covered = !head && !linen.empty() && linen.look(p - n * 0.003f, n, 0.02f, cloth);
        out_[i] = covered ? -0.0016f : lerp(-0.0016f, 0.0021f, smoothstep(0.0f, 0.5f, whole[i]));
    }
    for (u32 t = 0; t + 2 < corners.size(); t += 3) {
        const u32 c[3] = {corners[t], corners[t + 1], corners[t + 2]};
        if (whole[c[0]] + whole[c[1]] + whole[c[2]] <= 0.0f || (head && skin.points()[c[0]].y > 1.60f)) continue;
        // A triangle belongs to one part, and its picture does not turn back behind it
        const u32 part = mine[c[0]] == mine[c[1]] ? mine[c[0]] : mine[c[2]];
        const Part& on = parts[part];
        const u32 tiles = max(1u, static_cast<u32>(on.girth / (static_cast<f32>(kTile) * wide) + 0.5f));
        u32 out[3];
        f32 first = 0.0f;
        for (u32 k = 0; k < 3; ++k) {
            const Vec3 off = skin.points()[c[k]] - on.from;
            f32 a = atan2(dot(off, on.x) / on.flat, dot(off, on.z)) / kTwoPi;
            i32 turn = 0;
            if (k == 0) first = a;
            else if (a - first > 0.5f) turn = -1;
            else if (a - first < -0.5f) turn = 1;
            u32& known = index[c[k] * 15 + part * 3 + static_cast<u32>(turn + 1)];
            if (!known) {
                Point p;
                const f32 w = whole[c[k]];
                p.at = skin.points()[c[k]] + skin.normals()[c[k]] * out_[c[k]], p.tie = skin.tie(c[k]), p.color = mix(shell.skin * 1.5f, shell.color * 1.42f, w);
                p.uv = {(a + static_cast<f32>(turn)) * static_cast<f32>(tiles), dot(off, on.along) / on.girth * static_cast<f32>(tiles) * (static_cast<f32>(kTile) / (static_cast<f32>(kTall) * 0.82f))};
                known = shell.shaper.corner(p, skin.normals()[c[k]]) + 1;
            }
            out[k] = known - 1;
        }
        shell.shaper.join(out[0], out[1], out[2]);
    }
}

// --- A shell on the back ---------------------------------------------------------------------------------------------------------

// Close to the body, of many flat segments with deep seams, and a rim of small scutes that leads over to the skin
void carapace(const Shell& shell, const Core& core, f32 larger) {
    constexpr u32 kAcross = 50, kRows = 66, kColumns = kAcross + 1;
    const f32 from = 0.05f, to = 0.91f + 0.04f * larger, wide = 1.06f + 0.10f * larger, dome = 0.034f + 0.010f * larger;
    const f32 segments = 9.0f - 2.0f * larger; // from above to below
    Array<Point> points;
    Array<Vec3> normals;
    // How far out the body is, without its hollows and the gaps below the arms
    Array<Spot> under;
    const auto wider = [&](f32 t, f32 s) { return s * (pow(max(1.0f - pow(abs(2.0f * t - 1.0f), 3.2f), 0.0f), 0.5f) * 0.82f + 0.18f); };
    for (u32 r = 0; r <= kRows; ++r) {
        for (u32 k = 0; k <= kAcross; ++k) {
            const f32 t = static_cast<f32>(r) / static_cast<f32>(kRows), s = static_cast<f32>(k) / static_cast<f32>(kAcross) * 2.0f - 1.0f;
            Spot& spot = under.emplace();
            if (!onCore(core, lerp(from, to, t), wider(t, s) * wide, spot)) spot.far = -1.0f, spot.tie = under.size() > kColumns ? under[under.size() - 1 - kColumns].tie : tied(kChest);
        }
    }
    for (u32 pass = 0; pass < 6; ++pass) {
        for (u32 r = 0; r <= kRows; ++r) {
            for (u32 k = 0; k <= kAcross; ++k) {
                f32 sum = 0.0f, count = 0.0f;
                for (u32 b = r ? r - 1 : 0; b <= min(r + 1, kRows); ++b) {
                    for (u32 a = k ? k - 1 : 0; a <= min(k + 1, kAcross); ++a) {
                        if (const f32 far = under[b * kColumns + a].far; far > 0.0f) sum += far, count += 1.0f;
                    }
                }
                if (count > 0.0f) under[r * kColumns + k].far = sum / count;
            }
        }
    }
    for (u32 r = 0; r <= kRows; ++r) {
        const f32 t = static_cast<f32>(r) / static_cast<f32>(kRows);
        for (u32 k = 0; k <= kAcross; ++k) {
            const f32 s = static_cast<f32>(k) / static_cast<f32>(kAcross) * 2.0f - 1.0f, x = wider(t, s);
            const Spot& spot = under[r * kColumns + k];
            const f32 place = lerp(from, to, t);
            const Vec3 middle = lerp(core.from, core.to, place), way = normalize(spot.at - middle);
            // Six-sided ones in five columns, every second one half a segment lower
            f32 closest = 1e9f, column = 0.0f, number = 0.0f;
            for (i32 c = 0; c < 5; ++c) {
                const f32 off = c % 2 ? 0.0f : 0.5f, row = floor(t * segments - off + 0.5f), dx = abs((x + 1.0f) * 2.5f - 0.5f - static_cast<f32>(c)) * 1.5f, dy = abs(t * segments - off - row) * 1.7320508f;
                const f32 far = max(dy, dx * 0.8660254f + dy * 0.5f);
                if (far < closest) closest = far, column = static_cast<f32>(c), number = row;
            }
            const f32 near = max(0.8660254f - closest, 0.0f) * 0.5773503f; // 0 at a seam, a half in the middle
            const f32 plate = smoothstep(0.015f, 0.11f, near), rings = sin(near * 46.0f);
            const f32 edge = saturate(min((1.0f - abs(s)) * 6.0f, min(t, 1.0f - t) * 9.0f));
            const f32 vault = 0.112f + dome * sqrt(max((1.0f - square(s)) * sin(kPi * lerp(0.06f, 0.94f, t)), 0.0f));
            const f32 high = lerp(spot.far - 0.005f, max(spot.far + 0.006f, vault) + 0.0052f * plate + 0.0022f * smoothstep(0.1f, 0.5f, near) + 0.0005f * rings * plate, smoothstep(0.0f, 0.5f, edge));
            const f32 luck = chance(static_cast<u32>(column * 31.0f + number * 7.0f + 90.0f) + shell.making.traits.seed(), 64);
            Point p;
            p.at = middle + way * high, p.tie = spot.tie, p.uv = {x * 0.15f, t * 0.45f};
            p.color = mix(shell.skin * 0.8f, shell.color * (0.86f + 0.28f * luck), smoothstep(0.1f, 0.6f, edge)) * (0.34f + 0.66f * plate) * (1.0f + 0.10f * rings * plate);
            points.push(p), normals.push(way);
        }
    }
    const Vec3 a = points[30 * kColumns + 25].at;
    if (dot(cross(points[30 * kColumns + 26].at - a, points[31 * kColumns + 25].at - a), normals[30 * kColumns + 25]) < 0.0f) {
        for (u32 r = 0; r <= kRows; ++r) {
            for (u32 k = 0; k < kColumns / 2; ++k) swap(points[r * kColumns + k], points[r * kColumns + kAcross - k]);
        }
    }
    shell.shaper.sheet(points.span(), kAcross, false);
    // Around it three rows that become smaller, and look outwards
    for (u32 row = 0; row < 4; ++row) {
        const f32 w = lerp(0.0165f, 0.0085f, static_cast<f32>(row) / 3.0f) * lerp(0.9f, 1.1f, 0.5f + 0.5f * larger), out = 0.94f + 0.055f * static_cast<f32>(row);
        const u32 count = static_cast<u32>(1.38f / (w * 0.95f));
        for (u32 i = 0; i < count; ++i) {
            const f32 angle = kTwoPi * (static_cast<f32>(i) + (row % 2 ? 0.5f : 0.0f)) / static_cast<f32>(count);
            const auto place = [&](f32 o, Spot& spot) {
                const f32 c = cos(angle), s = sin(angle), y = 0.5f - 0.5f * sign(s) * pow(abs(s), 0.72f) * o, x = sign(c) * pow(abs(c), 0.72f) * o;
                return onCore(core, lerp(from, to, y), x * wide, spot);
            };
            Spot spot, beyond;
            if (!place(out, spot) || !place(out + 0.05f, beyond)) continue;
            const f32 lost = static_cast<f32>(row) / 3.0f;
            if (lost > 0.55f + 0.6f * chance(i * 5 + row, 66)) continue;
            Scute s;
            s.at = spot.at + spot.normal * (0.0016f * (1.0f - lost)), s.normal = spot.normal, s.down = beyond.at - spot.at, s.width = w * 1.1f, s.length = w * 1.3f, s.rise = 0.0017f * (1.0f - 0.5f * lost), s.keel = 0.2f, s.tie = spot.tie, s.fine = row == 0;
            s.color = mix(shell.color, shell.skin, 0.25f + 0.65f * lost) * (0.9f + 0.18f * chance(i + row * 91, 67));
            put(shell.shaper, s);
        }
    }
    if (shell.spikes < 0.05f) return;
    for (u32 column = 0; column < 5; ++column) {
        for (u32 i = 0; i < static_cast<u32>(segments); ++i) {
            const f32 t = (static_cast<f32>(i) + (column % 2 ? 0.0f : 0.5f)) / segments, x = (static_cast<f32>(column) + 0.5f) / 2.5f - 1.0f;
            if (t < 0.08f || t > 0.95f) continue;
            const Vec3 middle = lerp(core.from, core.to, lerp(from, to, t));
            Spot spot;
            if (!onCore(core, lerp(from, to, t), x * wide, spot)) continue;
            const Vec3 way = normalize(spot.at - middle);
            const f32 vault = 0.112f + dome * sqrt(max((1.0f - square(x)) * sin(kPi * lerp(0.06f, 0.94f, t)), 0.0f));
            thorn(shell, middle + way * (max(spot.far + 0.006f, vault) + 0.006f), way, normalize(core.to - core.from), (0.012f + 0.032f * shell.spikes) * (1.0f - 0.35f * abs(x)), spot.tie);
        }
    }
}

} // namespace

void growShell(const Making& making, Shaper& shaper) {
    const custom::Traits& traits = making.traits;
    const StringView id = traits.choice("species.shell");
    if (id.empty() || id == "none") return;
    const Seen& all = seen();
    const f32 sheen = traits.number("species.shellSheen"), larger = traits.share("species.shellSize");
    // As bright as the skin is drawn: the library's has a picture with shades of its own
    const Vec3 skin = skinColor(making) * (skinPainted(making) ? 0.92f : 0.78f);
    // Until a color is chosen they have that of the skin, darker
    Shell shell{making, shaper, traits.changed("species.shellColor") ? colorOf(traits.color("species.shellColor")) : skin * 0.80f, skin, larger > 0.0f ? 1.0f + 0.34f * larger : 1.0f + 0.36f * larger, traits.number("species.shellSpikes"), {}, {}};
    const bool whole = id == "exoskeleton";
    if (!making.engine.headless()) {
        render::Scene& scene = making.engine.scene();
        render::MaterialDesc desc;
        desc.roughness = lerp(0.82f, 0.16f, sheen), desc.metallic = 0.25f * smoothstep(0.6f, 1.0f, sheen);
        shell.horn = scene.addMaterial(desc), making.own.materials.push(shell.horn);
        if (whole) {
            desc.baseColorTexture = scene.addTexture(relief().color, true, "Scutes"), desc.normalTexture = scene.addTexture(relief().normal, false, "Scutes relief"), desc.tuftTexture = scene.addTexture(relief().drawn, false, "Scutes drawn");
            making.own.textures.push(desc.baseColorTexture), making.own.textures.push(desc.normalTexture), making.own.textures.push(desc.tuftTexture);
            shell.hide = scene.addMaterial(desc), making.own.materials.push(shell.hide);
            shell.horn = shell.hide; // where two materials meet there is a line in drawn styles
        }
    }
    const f32 k = whole ? max(shell.size, 0.85f) : shell.size; // (beside the second skin the finest ones are not seen)
    // (The flanks are cut off with the arms)
    const Core trunk{&all.trunk, &all.limbs, {0, 1.53f, 0.012f}, {0, 0.93f, 0.004f}, {0, 0, 1}, 0.19f};
    if (whole) hide(shell, all.trunk, all.under, false), hide(shell, all.limbs, all.under, false), hide(shell, all.head, all.under, true);
    shaper.use(shell.horn);
    if (whole && !all.trunk.empty()) fringe(shell, Core{&all.head, &all.trunk, {0, 1.515f, 0.005f}, {0, 1.60f, 0.000f}, {0, 0, 1}, 0.088f}, 0.34f);
    if (!all.trunk.empty()) {
        if (id == "back") field(shell, trunk, {.from = 0.01f, .to = 1.0f, .width = 0.0285f * k, .least = 0.0082f * k, .reach = 0.255f, .ends = 0.26f}, &all.under);
        if (id == "spine" || whole) {
            field(shell, trunk, {.from = 0.0f, .to = 1.0f, .width = 0.0235f * k, .least = 0.0085f * k, .reach = whole ? 0.068f : 0.125f, .ends = 0.16f, .spiked = false, .grown = !whole}, &all.under);
            // In the middle line each has a fin, the highest between the shoulders
            const f32 step = 0.0265f * k / 0.60f;
            for (f32 t = 0.01f; t < 0.97f; t += step) {
                Spot spot, cloth;
                if (!onCore(trunk, t, 0.0f, spot) || all.under.look(spot.at - spot.normal * 0.003f, spot.normal, 0.02f, cloth)) continue;
                const f32 high = k * (whole ? 0.014f : 0.021f) * (0.35f + 0.75f * sin(kPi * pow(lerp(0.10f, 0.97f, t), 0.75f))) * (1.0f + 1.3f * shell.spikes);
                Array<Ring> rings;
                sweep(spot.at - spot.normal * 0.003f, normalize(spot.normal + Vec3{0, -0.55f, 0}), {0, 1, 0}, high + 0.004f, Bends{{}, {0.4f, 0, 0}, {0.8f, 0, 0}}, 4, rings);
                for (Ring& ring : rings) ring.wide = 0.0036f * k * (1.0f - ring.t), ring.high = 0.0135f * k * pow(1.0f - ring.t, 0.7f), ring.color = shell.color * (0.6f + 0.6f * ring.t), ring.tie = spot.tie;
                shaper.tube(rings.span(), 4);
            }
        }
        if (id == "carapace") carapace(shell, trunk, larger);
    }
    if ((id != "shoulders" && !whole) || (all.limbs.empty() && all.trunk.empty())) return;
    for (const f32 side : few(1.0f, -1.0f)) {
        const bool right = side > 0.0f;
        const auto boneOf = [&](u32 joint, Vec3 a, Vec3 b, Vec3 back) {
            const Mat4 frame = inverse(making.made.inverseBind[joint]);
            return Core{&all.limbs, &all.trunk, frame.transformPoint(a), frame.transformPoint(b), frame.transformVector(back), 0.15f};
        };
        // From beside the neck over the shoulder down the arm
        field(shell, boneOf(right ? kShoulderR : kShoulderL, {-0.01f * side, 0.085f, 0}, {0, -0.25f, 0}, {side, 0.0f, 0.10f}), {.from = 0.0f, .to = whole ? 0.72f : 1.0f, .width = 0.0265f * k, .least = 0.0082f * k, .reach = whole ? 0.080f : 0.160f, .ends = 0.36f, .grown = !whole}, nullptr);
        if (!whole || all.limbs.empty()) continue;
        fringe(shell, boneOf(right ? kElbowR : kElbowL, {0, -0.17f, 0}, {0, -0.25f, 0}, {side, 0, 0}), 0.16f);
        fringe(shell, boneOf(right ? kKneeR : kKneeL, {0, -0.29f, 0}, {0, -0.385f, 0}, {0, 0, 1}), 0.22f);
        field(shell, boneOf(right ? kElbowR : kElbowL, {0, 0.055f, 0}, {0, -0.10f, 0}, {0.1f * side, 0.0f, 1.0f}), {.width = 0.0195f * k, .least = 0.0085f * k, .reach = 0.038f, .ends = 0.45f, .keel = 0.45f, .grown = false}, nullptr);
        field(shell, boneOf(right ? kKneeR : kKneeL, {0, 0.075f, 0}, {0, -0.33f, 0}, {0.1f * side, 0.0f, -1.0f}), {.width = 0.0225f * k, .least = 0.0090f * k, .reach = 0.046f, .ends = 0.35f, .keel = 0.45f, .grown = false}, nullptr);
    }
}

} // namespace nt::packs::models::beast
