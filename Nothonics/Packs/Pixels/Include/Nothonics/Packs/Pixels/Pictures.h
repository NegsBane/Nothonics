#pragma once

#include <Nothonics/Render/Image.h>

namespace nt::packs::pixels {

// Little pictures for 2D games, drawn with letters.
enum class Picture : u32 { HeroStand, HeroStep, HeroPass, HeroJump, Slime, Coin, Crate, Torch, Flag, Door, Spring, Heart, Plank, Lamp, Wheel, Count };
render::Image drawPicture(Picture picture);

// Tiles of 16 x 16 pixels in a row.
enum class TilePicture : u32 { Grass, Earth, Stone, Brick, Plank, Spikes, Cave, Count };
render::Image drawTiles();

render::Image drawDot(u32 size); // white and round, with a soft edge
render::Image drawHills(u32 seed, u32 width, u32 height); // white below a line that goes up and down, and repeats

} // namespace nt::packs::pixels
