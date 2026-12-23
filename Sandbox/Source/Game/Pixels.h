#pragma once

#include <Nothonics/Render/Image.h>

namespace sandbox {

// Little pictures for the 2D demos, drawn with letters.
enum class Picture : nt::u32 { HeroStand, HeroStep, HeroPass, HeroJump, Slime, Coin, Crate, Torch, Flag, Door, Spring, Heart, Plank, Lamp, Wheel, Count };
nt::render::Image drawPicture(Picture picture);

// Tiles of 16 x 16 pixels in a row.
enum class TilePicture : nt::u32 { Grass, Earth, Stone, Brick, Plank, Spikes, Cave, Count };
nt::render::Image drawTiles();

nt::render::Image drawDot(nt::u32 size); // white and round, with a soft edge
nt::render::Image drawHills(nt::u32 seed, nt::u32 width, nt::u32 height); // white below a line that goes up and down, and repeats

} // namespace sandbox
