#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Vector.h>

// The designs that are drawn on people: tattoos, war paint, scars. They are lines and areas, not pictures, and as sharp in any size.
// Assets/Customization/shapes.json has them; Packs/Models/Designs/make.cjs writes it. A design is a square from -50 to 50, with y
// down, drawn in layers one over the other:
//
//   "rose": "1s3 M-20 0 C-10 -20 10 -20 20 0;2f M…Z"
//
// 1 or 2: with the first or the second color, 0: takes away what is there; s3: a line three units wide, f: an area with holes where
// it lies over itself, n: one without them. Then a path as in SVG, with M, L, C, Q and Z, all in absolute numbers. The names in
// "around" are of designs that go on beside themselves, and are wound around a limb without a seam.
namespace nt::packs::models::skin {

// How much of both colors there is at each point, and smaller copies of it for where it is painted small
struct Mask {
    struct Level {
        u32 size = 0;
        Array<u8> both; // two numbers for each point
    };
    Array<Level> levels;
    // at: -1 to 1; step: how far it is from one point of what is painted to the next, on the same scale
    Vec2 sample(Vec2 at, f32 step, bool around) const;
    // As if seen without glasses: for relief, and ink that has run
    Vec2 soft(Vec2 at, f32 blur, bool around) const { return sample(at, blur, around); }
};

inline constexpr u32 kNoDesign = 0xFFFFFFFFu;

class Designs {
public:
    struct Drawing;
    Designs();
    ~Designs();
    // {"designs": {"rose": "…"}, "around": ["bands"]}. What a game adds comes after it, and replaces what has the same name
    bool add(const JsonValue& json);
    bool parse(StringView text);
    u32 find(StringView name) const;
    u32 count() const { return m_designs.size(); }
    StringView name(u32 design) const { return m_designs[design].name.view(); }
    bool around(u32 design) const { return m_designs[design].around; }
    // Drawn when it is first asked for; from any thread
    const Mask& mask(u32 design, u32 size) const;
    bool draw(u32 design, u32 size) const; // the same, a little at a time: true when it is there

private:
    struct Design {
        String name, path;
        bool around = false;
    };
    struct Drawn {
        u32 design, size;
        UniquePtr<Mask> mask;
    };
    Array<Design> m_designs;
    mutable Array<Drawn> m_drawn;
    mutable UniquePtr<Drawing> m_drawing;
    mutable jobs::JobMutex m_lock;
};

// False: the path is wrong; what was right until there is drawn
bool drawMask(StringView path, u32 size, bool around, Mask& mask);

} // namespace nt::packs::models::skin
