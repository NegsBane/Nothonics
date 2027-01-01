#pragma once

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Customization/Traits.h>
#include <Nothonics/Math/Color.h>

#include "SkinChart.h"
#include "Stamps.h"

// What is painted on somebody, and painting it. All of it is worked out from a Plan, which has everything that the picture depends
// on and nothing else: the same plan gives the same picture, and whoever has nothing painted has no picture. It may run on any
// thread, and does not know the engine.
namespace nt::packs::models::skin {

// Where eyes, lips and brows are; the right side, from the joint of the head. The same as the first part of face::Face (Head.h)
struct Marks {
    Vec3 eye;
    f32 ball = 0.0143f, lid = 0.0164f, half = 0.0161f, tilt = 0.07f, out = 0.0f;
    f32 up[9] = {}, low[9] = {};
    Vec3 brow[5];
    f32 browHalf[5] = {};
    Vec3 lips[7], lipTop[7], lipLow[7];
    Vec3 noseTip, wing, chin;
};
inline constexpr Vec3 kHeadJoint{0.0f, 1.58f, 0.005f};

// A design at a place. The colors are sRGB
struct Stamp {
    enum class Manner : u8 { Ink, Paint, Mark, Face };
    Manner manner = Manner::Ink;
    u32 design = kNoDesign, picture = kNoDesign; // one of the two: `picture` is one of Plan::pictures
    u32 place = 0;
    f32 x = 0, y = 0, size = 1, turn = 0; // turn in radians
    u8 follows = 0;                       // 0 the body, 1 the limb, 2 across the limb
    bool flip = false, carved = false;    // carved: scars that somebody made on purpose, in the color of skin
    u32 color = 0, color2 = 0;
    f32 opacity = 1, faded = 0, worn = 0, raised = 0, glow = 0;
    f32 wide = 1;                         // how much broader than tall the skin has become there, its root: a circle stays one
    u8 motion = 0;                        // of the glow: 0 still, 1 pulsing, 2 flowing, 3 flickering, 4 with the breath
    u32 mark = 0;                         // Manner::Mark: which kind, see kMarkKinds
};

// Hair that is too short to be made of hair: stubble, a shaved head, the fuzz on arms and legs. From those who make hair (paintStrokes)
struct Strokes {
    enum class Area : u8 { Scalp, Beard, Mustache, Sideburns, Chest, Belly, Back, Arms, Legs, Brows };
    Area area = Area::Beard;
    f32 density = 1.0f, length = 0.004f; // 0 to 1; meters
    u32 color = 0;
    f32 curl = 0.0f;
    // Where it grows, from 0 to 1, instead of what is usual for the area: a place in the rest pose, and what is given here
    f32 (*where)(Vec3 at, const void* with) = nullptr;
    const void* with = nullptr; // must be the same for the same person: it is not looked at to find out whether a picture is new
    u64 id = 0;                 // so this says so: another number for another shape
    // Of a scalp: where its hair begins. Radians above level as seen from the middle of the head (Skull::kMiddle), for each five
    // degrees from -180; and how high up it ends, 0: it does not
    bool lined = false;
    f32 line[73] = {}, top = 0.0f;
};

struct Makeup {
    enum : u32 { kNone = 0 };
    u32 foundation = 0, blush = 0, shadow = 0, liner = 0, mascara = 0, lips = 0, brows = 0, scale = 0; // the number of the choice in the catalog's order
    u32 foundationColor = 0, blushColor = 0, shadowColor = 0, shadowColor2 = 0, linerColor = 0, mascaraColor = 0, lipsColor = 0, lipsColor2 = 0, browsColor = 0, scaleColor = 0;
    f32 foundationMuch = 0, blushMuch = 0, blushSize = 0, shadowMuch = 0, shadowShine = 0, shadowSize = 0, linerMuch = 0, linerSize = 0, mascaraMuch = 0, lipsMuch = 0, lipsShine = 0, gloss = 0, lipTone = 0, browsMuch = 0, scaleMuch = 0, scaleShine = 0;
};

struct Plan {
    u32 seed = 0;
    Vec3 tone{0.6f, 0.4f, 0.25f}; // linear: what the skin looks like without anything on it
    bool female = false, scaly = false;
    f32 scaleCount = 150.0f; // on one of the tile
    Marks face;

    f32 freckles = 0, frecklesBody = 0, moles = 0, wrinkles = 0, stretch = 0, blemishes = 0, acne = 0, circles = 0, discoloration = 0, veins = 0, sunDamage = 0, ageSpots = 0, sunburn = 0;
    u32 discolorationColor = 0;
    f32 dirt = 0, mud = 0, sweat = 0, bruises = 0, wounds = 0, blood = 0, soot = 0;
    u32 pattern = 0, patternColor = 0, patternGlowColor = 0; // in the order of the catalog, 0 none
    f32 patternMuch = 0, patternGlow = 0;
    f32 corruption = 0;
    u32 corruptionColor = 0;
    u32 marks = 0, marksColor = 0, marksMotion = 0; // glowing markings
    f32 marksMuch = 0;
    Makeup makeup;
    Array<Stamp> stamps; // in the order in which they lie over each other
    Array<asset::Image> pictures;
    Array<u64> pictureIds; // what they are known by
    Array<Strokes> strokes;

    u64 key(Sheet sheet) const; // 0: nothing is painted there
};

// Where scales are and what pattern they have; their colors are only numbers of the material
struct ScalePlan {
    u32 seed = 0;
    f32 cover = 0, head = 1, chest = 1, back = 1, arms = 1, legs = 1, hands = 1, face = 0; // face: scales of the face alone (fenhorn)
    u32 pattern = 0;
    bool dragon = false; // scales are the skin itself
    u64 key(Sheet sheet) const;
};

// --- Places ------------------------------------------------------------------------------------------------------------------

struct Place {
    const char* id;    // as in the catalog, without L and R
    u32 regions;       // on the right side
    Vec3 axis, out;    // the middle of the limb there, and which way the place looks
    f32 radius;        // of the limb
    f32 unit;          // meters: how wide a design of size 1 is
    f32 across, along; // meters: how far the sliders move it
    u8 limb;           // 0: upright in the world, 1: along the arm, 2: along the leg
};
u32 findPlace(StringView id); // "forearmL"; the left one is an odd number. kNoDesign: there is none
u32 mirroredPlace(u32 place);
const Place& placeOf(u32 place);
// Its middle on the skin, more or less, and the directions of a design there
struct Spread {
    Vec3 axis, middle, right, up, out;
};
Spread spreadOf(u32 place, u8 follows);
u32 findMark(StringView design); // Stamp::mark of "mole", "scarThin" …; kNoDesign: it is none
bool isScar(u32 mark);

// --- The picture --------------------------------------------------------------------------------------------------------------

class Canvas {
public:
    Canvas(Sheet sheet, u32 size, Span<const Layout* const> parts);
    const Claims& claims() const { return m_claims; }
    void only(u32 bit, u32 bits) { m_claims.only(bit, bits); }
    Sheet sheet() const { return m_sheet; }
    u32 size() const { return m_size; }

    void lay(u32 at, Vec3 color, f32 a) { // linear
        a = a < 1.0f ? a : 1.0f;
        if (a <= 0.002f) return;
        f32* const p = &m_color[at * 4];
        const f32 stays = 1.0f - a;
        p[0] = p[0] * stays + color.x * a, p[1] = p[1] * stays + color.y * a, p[2] = p[2] * stays + color.z * a, p[3] = p[3] * stays + a;
        m_painted = true;
        // What lies over something that glows covers it
        if (m_data[at * 4 + 1]) m_data[at * 4 + 1] = static_cast<u8>(static_cast<f32>(m_data[at * 4 + 1]) * stays);
    }
    void rough(u32 at, f32 more, f32 a) { mix(at, 0, 0.5f + more * 0.5f, a); }  // more: -1 as smooth as can be, 1 dull
    void rise(u32 at, f32 meters) { add(at, 2, meters * 160.0f); }              // up to 3 mm
    void glow(u32 at, f32 much, u32 motion) {
        u8* const p = &m_data[at * 4];
        const u8 v = static_cast<u8>((much < 1.0f ? much : 1.0f) * 255.0f);
        if (v < 2) return;
        m_glows = true;
        if (v > p[1]) p[1] = v, p[3] = static_cast<u8>(motion * 64 < 255 ? motion * 64 : 255);
        m_told = true;
    }
    bool painted() const { return m_painted || m_told; }
    bool told() const { return m_told; } // the second picture says something
    // As the material wants them: sRGB, premultiplied; and the numbers
    void finish(asset::Image& color, asset::Image& data) const;

private:
    void mix(u32 at, u32 channel, f32 to, f32 a) {
        if (a <= 0.004f) return;
        u8& v = m_data[at * 4 + channel];
        const f32 was = static_cast<f32>(v) / 255.0f, now = was + (to - was) * (a < 1.0f ? a : 1.0f);
        v = static_cast<u8>((now < 0.0f ? 0.0f : now > 1.0f ? 1.0f : now) * 255.0f + 0.5f);
        m_told = true;
    }
    void add(u32 at, u32 channel, f32 much) {
        const f32 now = static_cast<f32>(m_data[at * 4 + channel]) + much * 255.0f + (much < 0.0f ? -0.5f : 0.5f);
        m_data[at * 4 + channel] = static_cast<u8>(now < 0.0f ? 0.0f : now > 255.0f ? 255.0f : now);
        m_told = true;
    }
    Sheet m_sheet;
    u32 m_size;
    Claims m_claims;
    Array<f32> m_color;
    Array<u8> m_data;
    bool m_painted = false, m_told = false, m_glows = false;
};

// All parts of somebody's skin that are in this picture. They do not share a point, so each may be painted by a job of its own.
void paint(const Plan& plan, const Designs& designs, const Layout& part, Canvas& canvas);
// The same in steps, one after the other: where there is only one thread, a picture is painted over several frames
u32 stepsOf(const Plan& plan);
bool isHairs(const Plan& plan, u32 step); // single hairs, one after the other
void paint(const Plan& plan, const Designs& designs, const Layout& part, Canvas& canvas, u32 step);
// r: the pattern, g: the belly, b: lighter or darker, a: how much of the skin is scales
void paintScales(const ScalePlan& plan, const Layout& part, const Claims& claims, asset::Image& image);
// Lips, eyes and brows (SkinFace.cpp)
void paintMakeup(const Plan& plan, const Layout& part, Canvas& canvas);
void paintFaceLines(const Plan& plan, const Layout& part, Canvas& canvas);

// A picture while it is painted. On one thread it is done in bits, a few in each frame, and comes out the same
class Easel {
public:
    // One of the two plans. What is given here stays where it is until the picture is done
    Easel(const Plan* plan, const ScalePlan* scales, const Designs& designs, Span<const Layout* const> parts, Sheet sheet, u32 size);
    bool step();  // true: it is done
    void whole(); // all of it, with the help of other threads if there are some
    void stop() { m_stopped.store(true, MemoryOrder::Relaxed); } // nobody wants it anymore: whole() ends soon
    asset::Image color, data;

private:
    void begin();
    void finish();
    const Plan* m_plan;
    const ScalePlan* m_scales;
    const Designs& m_designs;
    Array<const Layout*> m_parts;
    Sheet m_sheet;
    u32 m_size, m_part = 0, m_stage = 0, m_bit = 0, m_ready = 0, m_stamp = 0;
    Atomic<bool> m_stopped{false};
    UniquePtr<Canvas> m_canvas;
    UniquePtr<Claims> m_claims;
};

// --- Points of a part ----------------------------------------------------------------------------------------------------------

struct Point {
    u32 at;    // in the picture
    Vec3 p, n; // the rest pose
    Vec2 tile;
    Region region;
};
// Goes through all points of the triangles that `wanted` lets through: wanted(region, corner, corner, corner)
template <typename Wanted, typename Do>
void eachPoint(const Layout& part, const Claims& claims, Wanted&& wanted, Do&& todo) {
    const u32 size = claims.size;
    const u8 me = claims.of(part);
    const Layout::Points& points = part.points(size);
    if (points.owner.empty()) return;
    const f32 wide = static_cast<f32>(size);
    const Array<Vec2>& tiles = part.tiles;
    for (u32 t = 0; t < part.regions.size(); ++t) {
        if (part.regions[t] == Region::Other) continue;
        const u32 i0 = part.indices[t * 3], i1 = part.indices[t * 3 + 1], i2 = part.indices[t * 3 + 2];
        const Vec3 p0 = part.places[i0], p1 = part.places[i1], p2 = part.places[i2];
        if (!wanted(part.regions[t], p0, p1, p2)) continue;
        const Vec2 a = part.charts[i0] * wide, b = part.charts[i1] * wide, c = part.charts[i2] * wide;
        const f32 area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (area < 1e-6f && area > -1e-6f) continue;
        const f32 over = 1.0f / area;
        const Vec3 n0 = part.normals[i0], n1 = part.normals[i1] - n0, n2 = part.normals[i2] - n0;
        const Vec2 t0 = tiles[i0], t1 = tiles[i1] - t0, t2 = tiles[i2] - t0;
        const f32 left = min(a.x, min(b.x, c.x)) - 3.0f, right = max(a.x, max(b.x, c.x)) + 3.0f, top = min(a.y, min(b.y, c.y)) - 3.0f, bottom = max(a.y, max(b.y, c.y)) + 3.0f;
        const u32 x0 = max(static_cast<u32>(max(left, 0.0f)), points.x), x1 = min(static_cast<u32>(max(right, 0.0f)), points.x + points.wide - 1);
        const u32 y0 = max(max(static_cast<u32>(max(top, 0.0f)), points.y), claims.from), y1 = min(min(static_cast<u32>(max(bottom, 0.0f)), points.y + points.high - 1), claims.to - 1);
        const u16 mine = static_cast<u16>(t + 1);
        Point point;
        point.region = part.regions[t];
        for (u32 y = y0; y <= y1; ++y) {
            const u16* const row = &points.owner[(y - points.y) * points.wide];
            const u8* const who = &claims.who[y * size];
            for (u32 x = x0; x <= x1; ++x) {
                if ((row[x - points.x] & 0x7FFFu) != mine || who[x] != me) continue;
                const f32 px = static_cast<f32>(x) + 0.5f - a.x, py = static_cast<f32>(y) + 0.5f - a.y;
                const f32 u = (px * (c.y - a.y) - (c.x - a.x) * py) * over, v = ((b.x - a.x) * py - px * (b.y - a.y)) * over;
                point.at = y * size + x;
                point.p = p0 + (p1 - p0) * u + (p2 - p0) * v;
                point.n = n0 + n1 * u + n2 * v;
                point.tile = t0 + t1 * u + t2 * v;
                todo(point);
            }
        }
    }
}
inline bool everything(Region, Vec3, Vec3, Vec3) { return true; }
// Triangles that touch a ball
struct Within {
    Vec3 middle;
    f32 radius;
    u32 regions = kEverywhere;
    bool operator()(Region region, Vec3 a, Vec3 b, Vec3 c) const {
        if (!(regions & bit(region))) return false;
        const Vec3 m = (a + b + c) * (1.0f / 3.0f);
        const f32 r = sqrt(max(dot(a - m, a - m), max(dot(b - m, b - m), dot(c - m, c - m)))) + radius;
        return dot(m - middle, m - middle) < r * r;
    }
};

// Chance by place: from -1 to 1
f32 chance3(Vec3 p, u32 seed);
f32 rough3(Vec3 p, u32 seed, u32 octaves); // several sizes of it

} // namespace nt::packs::models::skin
