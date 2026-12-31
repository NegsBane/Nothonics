#pragma once

// The art style: how a picture is drawn, apart from what is in it. An object has a shape and materials; the style says how
// both are put on the screen, for the whole world at once, as a web page has a light and a dark mode. Models, textures and
// sizes stay as they are, and a game can switch at any time:
//
//   engine.renderer().settings.style = render::ArtStyle::Anime;
//
// A camera can have a style of its own, with RenderSettings of its own (RenderView::settings).
//
//   Realistic  physically based light and materials. The standard.
//   Anime      drawn like a detailed, half realistic anime: ink lines around things and along their inner edges, light in a
//              few flat tones with hard borders, shadows in a deeper color of the thing itself, and textures as shapes of a
//              few colors. AnimeLook says how much of each.
//   PixelArt   built of visible squares of one size, like a modern game in pixels: dark lines one square wide, light in clear
//              steps, and few colors. Things are laid down in the shapes of Anime. PixelLook says how large and how many.

#include <Nothonics/Core/StringView.h>
#include <Nothonics/Core/Types.h>

namespace nt::render {

enum class ArtStyle : u8 { Realistic, Anime, PixelArt };
inline constexpr u32 kArtStyles = 3;

const char* artStyleName(ArtStyle style); // "Realistic"
// The style with this name, in capital or small letters. False when there is none; `out` then stays as it is.
bool findArtStyle(StringView name, ArtStyle& out);

struct AnimeLook {
    // Ink
    f32 lineWidth = 3.0f;     // of the line around a thing, in pixels of a picture 1080 high; at most 4. 0: no lines
    f32 innerWidth = 0.55f;   // of the lines inside of it (edges, seams, where two materials meet), as a part of lineWidth
    f32 lineDarkness = 0.93f; // 1: black; below it a dark tone of what the line is drawn on
    f32 creaseAngle = 32.0f;  // degrees: an edge that turns by more than this gets a line
    f32 lineDistance = 60.0f; // meters: inner lines are gone here, and those around things are thin

    // Light
    f32 shadowTone = 0.38f;     // brightness of what the sun does not reach, 1: as bright as in the sun
    f32 middleTone = 0.72f;     // and of the band between them
    f32 deepTone = 0.52f;       // of corners and undersides, as a part of shadowTone
    f32 shadowSaturation = 1.0f; // of shadows: above 1 deeper colors, below it grayer ones
    f32 edgeSoftness = 0.008f;  // of the borders between tones. 0: as hard as they can be
    f32 highlight = 0.5f;       // strength of the few highlights; 0: none

    // Surfaces
    f32 simplify = 1.0f;    // textures: 0 as they are, 1 as a few flat shapes
    f32 brushSize = 1.0f;   // of those shapes
    f32 tufts = 1.0f;       // hair with a picture of tufts (MaterialDesc::tuftTexture): how far their points fray the borders
                            // of light and shadow. 0: hair is drawn like anything else
    f32 bumps = 0.3f;       // how much of the normal maps is left
    f32 saturation = 1.06f; // of all colors

    // Sky, distance and water
    f32 clouds = 0.5f;     // painted ones in the computed sky, 0 none to 1 nearly everywhere. A skybox has its own
    f32 hazeLayers = 1.0f; // how much of the fog lies in flat layers, one behind the other. 0: evenly
    f32 glitter = 1.0f;    // of the sun on water, as small hard strokes; 0: none
};

struct PixelLook {
    f32 rows = 250.0f;      // about how many squares a picture is high. A square is a whole number of the display's pixels
    f32 shades = 13.0f;     // steps from black to white
    f32 hues = 36.0f;       // colors around the wheel
    f32 strengths = 0.030f; // how far the steps from gray to a full color are apart; smaller: more colors
    f32 contrast = 1.10f;
    f32 colorful = 1.22f;   // strength of colors, their hue unchanged
    f32 shift = 1.0f;       // shadows lean to blue, light to yellow, as pixel artists choose them; 0: not
    f32 outline = 0.88f;    // darkness of the line around a thing; 0: none
    f32 inner = 0.62f;      // and of those inside
    // How surfaces, light, sky and water are laid down before that. Its lines are not used
    AnimeLook drawn{.creaseAngle = 34.0f, .lineDistance = 45.0f, .shadowTone = 0.44f, .middleTone = 0.72f, .deepTone = 0.62f, .edgeSoftness = 0.002f, .highlight = 0.8f, .brushSize = 1.8f, .saturation = 1.0f};
};

} // namespace nt::render
