#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Render/Effects.h>

// Particle effects as text: .effect files. The members of an emitter are those of EffectEmitter; others have a name in
// place of a number:
//
//   {"loops": true, "emitters": [
//       {"name": "Rockets", "rate": 1, "speed": [12, 15], "size": 0.1, "draw": "Streaks",
//        "sub": [{"when": "Death", "emitter": "Stars", "count": 60}]},
//       {"name": "Stars", "shape": "Sphere", "size": [[0, 0.2], [1, 0]], "color": [[0, [1, 0.8, 0.4, 1]], [1, [1, 0, 0, 0]]],
//        "bursts": [[0.5, 20]], "texture": "@Textures/Star.png", "mesh": "@Models/Rock.glb", "material": "@Materials/Rock.material"}]}
//
// Curves are a number (or color), or keys: [part of the life, value].
namespace nt::render {

struct EffectFile {
    struct Emitter {
        String name;
        String texture, mesh, material; // "@Textures/Smoke.png", or beside the file; empty: none
        EffectEmitter values;           // without the numbers of those
    };
    Array<Emitter> emitters;
    bool loops = false;

    u32 find(StringView name) const; // the number of an emitter; that of none: how many there are
};

inline constexpr u32 kMostEmitters = 32;
bool readEffectFile(Span<const u8> file, EffectFile& effect, String* error = nullptr);
void writeEffectFile(const EffectFile& effect, String& text); // what differs from the defaults

} // namespace nt::render
