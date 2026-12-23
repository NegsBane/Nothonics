#include <Nothonics/Packs/Pixels/Pictures.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::pixels {

using render::Image;

namespace {

u32 colorOf(char c) {
    switch (c) {
    case 'k': return 0x1B1C2B;
    case 's': return 0xF1B98C;
    case 'h': return 0x7A3B1E;
    case 'r': return 0xC8402B;
    case 'b': return 0x3556A0;
    case 'w': return 0xFFFFFF;
    case 'y': return 0xFFD23F;
    case 'o': return 0xD98A2B;
    case 'g': return 0x5AA843;
    case 'd': return 0x2F6B32;
    case 'n': return 0x9C6B3C;
    case 'm': return 0x6B4226;
    case 'e': return 0x9AA3AD;
    case 'f': return 0x5D6570;
    default: return 0xFF00FF;
    }
}

template <u32 N>
Image paint(const StringView (&rows)[N]) {
    Image image;
    image.width = static_cast<u32>(rows[0].size());
    image.height = N;
    image.pixels.resize(static_cast<usize>(image.width) * N * 4);
    for (u32 y = 0; y < N; ++y) {
        for (u32 x = 0; x < image.width; ++x) {
            u8* const pixel = image.at(x, y);
            const char c = x < rows[y].size() ? rows[y][x] : '.';
            const u32 color = c == '.' ? 0 : colorOf(c);
            pixel[0] = static_cast<u8>(color >> 16), pixel[1] = static_cast<u8>(color >> 8), pixel[2] = static_cast<u8>(color), pixel[3] = c == '.' ? 0 : 255;
        }
    }
    return image;
}

constexpr StringView kHero[] = {"....kkkkk...", "...khhhhhk..", "..khhhhhhhk.", "..khhssssk..", "..khsksksk..", "..khssssssk.", "...ksssssk..", "...krrrrk...", "..krrrrrrk..", "..ksrrrrsk..", "..kskrrksk..", "...kbbbbk..."};

template <u32 N>
Image hero(const StringView (&legs)[N]) {
    StringView rows[12 + N];
    for (u32 i = 0; i < 12; ++i) rows[i] = kHero[i];
    for (u32 i = 0; i < N; ++i) rows[12 + i] = legs[i];
    return paint(rows);
}

} // namespace

Image drawPicture(Picture picture) {
    switch (picture) {
    case Picture::HeroStand: {
        constexpr StringView legs[] = {"...kbbbbk...", "...kbkkbk...", "...kbkkbbk..", "...kkkkkkk.."};
        return hero(legs);
    }
    case Picture::HeroStep: {
        constexpr StringView legs[] = {"...kbbbbbk..", "..kbbkkbbk..", ".kbbk..kbbk.", ".kkk....kkk."};
        return hero(legs);
    }
    case Picture::HeroPass: {
        constexpr StringView legs[] = {"...kbbbbk...", "...kbbbbk...", "....kbbk....", "....kkkk...."};
        return hero(legs);
    }
    case Picture::HeroJump: {
        constexpr StringView legs[] = {"..kbbbbbbk..", ".kbbkkkbbk..", ".kkk..kbk...", "......kk...."};
        return hero(legs);
    }
    case Picture::Slime: {
        constexpr StringView rows[] = {"....kkkkkk....", "..kkggggggkk..", ".kggggggggggk.", ".kgwkggggwkgk.", "kggkkggggkkggk", "kggggggggggggk", "kggggkkkkggggk", "kddggggggggddk", "kddddddddddddk", ".kkkkkkkkkkkk."};
        return paint(rows);
    }
    case Picture::Coin: {
        constexpr StringView rows[] = {"..kkkkkk..", ".kyyyyyyk.", "kyywyyyyok", "kywyooyyok", "kyyyooyyok", "kyyyooyyok", "kyyyooyyok", "kyyyyyyook", ".kyyyyook.", "..kkkkkk.."};
        return paint(rows);
    }
    case Picture::Crate: {
        constexpr StringView rows[] = {"kkkkkkkkkkkkkkkk", "knnnnnnnnnnnnnnk", "knmmmmmmmmmmmmnk", "knmnnnnnnnnnmmnk", "knmnnnnnnnnmmmnk", "knmnnnnnnnmmnmnk", "knmnnnnnnmmnnmnk", "knmnnnnnmmnnnmnk", "knmnnnnmmnnnnmnk", "knmnnnmmnnnnnmnk", "knmnnmmnnnnnnmnk", "knmnmmnnnnnnnmnk", "knmmmnnnnnnnnmnk", "knmmmmmmmmmmmmnk", "knnnnnnnnnnnnnnk", "kkkkkkkkkkkkkkkk"};
        return paint(rows);
    }
    case Picture::Torch: {
        constexpr StringView rows[] = {"...y....", "..yyo...", "..ywyo..", ".oywyo..", ".oyyyo..", "..ooo...", "..kkk...", "..knk...", "...n....", "...n....", "...n....", "...n....", "...n....", "...k...."};
        return paint(rows);
    }
    case Picture::Flag: {
        constexpr StringView rows[] = {".k..........", ".krrrrr.....", ".krrrrrrrr..", ".krrrrrrrrr.", ".krrrrrrrr..", ".krrrrr.....", ".kr.........", ".k..........", ".k..........", ".k..........", ".k..........", ".k..........", ".k..........", ".k..........", ".k..........", "kkk........."};
        return paint(rows);
    }
    case Picture::Door: {
        constexpr StringView rows[] = {"....kkkkkkkk....", "..kkmmmmmmmmkk..", ".kmmnnnnnnnnmmk.", ".kmnnnnmmnnnnmk.", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnyymnnnnnmk", "kmnnnnyymnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kmnnnnnmmnnnnnmk", "kkkkkkkkkkkkkkkk"};
        return paint(rows);
    }
    case Picture::Spring: {
        constexpr StringView rows[] = {"kkkkkkkkkkkkkk", "krrrrrrrrrrrrk", "kkkkkkkkkkkkkk", "..kee....eek..", "....eeeeee....", "..kee....eek..", "....eeeeee....", ".kkkkkkkkkkkk."};
        return paint(rows);
    }
    case Picture::Heart: {
        constexpr StringView rows[] = {".kkk...kkk.", "krrrk.krrrk", "krwrrkrrrrk", "krwrrrrrrrk", "krrrrrrrrrk", ".krrrrrrrk.", "..krrrrrk..", "...krrrk...", "....krk....", ".....k....."};
        return paint(rows);
    }
    case Picture::Plank: {
        constexpr StringView rows[] = {"kkkkkkkkkkkkkkkkkkkkkkkk", "knnnnnnnnknnnnnnnnnnknnk", "knnnnnmnnknnnnmmnnnnknnk", "kmmmmmmmmkmmmmmmmmmmkmmk", "kkkkkkkkkkkkkkkkkkkkkkkk"};
        return paint(rows);
    }
    case Picture::Lamp: {
        constexpr StringView rows[] = {"..kkk..", ".k...k.", ".kkkkk.", "kyyyyyk", "kywwwyk", "kywwwyk", "kyyyyyk", ".kkkkk."};
        return paint(rows);
    }
    case Picture::Wheel: {
        constexpr StringView rows[] = {"....kkkkkk....", "..kkffffffkk..", ".kffkkkkkkffk.", ".kfkeeeeeekfk.", "kfkeeekkeeekfk", "kfkeekkkkeekfk", "kfkekkyykkekfk", "kfkekkyykkekfk", "kfkeekkkkeekfk", "kfkeeekkeeekfk", ".kfkeeeeeekfk.", ".kffkkkkkkffk.", "..kkffffffkk..", "....kkkkkk...."};
        return paint(rows);
    }
    case Picture::Count: break;
    }
    return {};
}

Image drawTiles() {
    constexpr u32 kSize = 16, kCount = static_cast<u32>(TilePicture::Count);
    Image image;
    image.width = kSize * kCount;
    image.height = kSize;
    image.pixels.resize(static_cast<usize>(image.width) * kSize * 4);
    Pcg32 random(7);
    for (u32 tile = 0; tile < kCount; ++tile) {
        for (u32 y = 0; y < kSize; ++y) {
            for (u32 x = 0; x < kSize; ++x) {
                const f32 grain = random.nextFloat();
                u32 color = 0;
                f32 light = 0.92f + 0.16f * grain;
                u8 alpha = 255;
                switch (static_cast<TilePicture>(tile)) {
                case TilePicture::Grass:
                case TilePicture::Earth: {
                    color = 0x8A5A34;
                    if ((x * 7 + y * 13) % 23 == 0) light *= 0.72f;
                    const u32 blades = 4 + (x * 5 % 7) % 3;
                    if (static_cast<TilePicture>(tile) == TilePicture::Grass && y < blades) color = y == 0 ? 0x8FD15A : 0x5AA843;
                    break;
                }
                case TilePicture::Stone:
                case TilePicture::Cave: {
                    color = static_cast<TilePicture>(tile) == TilePicture::Stone ? 0x7D8792 : 0x54506B;
                    const u32 row = y / 8, across = (x + row * 5) % 16;
                    if (y % 8 == 7 || across == 9) light *= 0.62f;
                    else if (y % 8 == 0) light *= 1.14f;
                    break;
                }
                case TilePicture::Brick: {
                    color = 0x4A3B4E;
                    const u32 row = y / 4, across = (x + (row % 2) * 4) % 8;
                    if (y % 4 == 3 || across == 7) light *= 0.7f;
                    break;
                }
                case TilePicture::Plank:
                    color = y == 0 || y == 4 ? 0x3E2614 : 0x9C6B3C;
                    if (x == 0 || x == 15) color = 0x6B4226;
                    if (y > 4) alpha = 0;
                    break;
                case TilePicture::Spikes: {
                    const u32 from = x % 8 < 4 ? x % 8 : 7 - x % 8;
                    alpha = 15 - y <= from * 4 ? 255 : 0;
                    color = x % 8 < 4 ? 0xD5DAE0 : 0x8C95A0;
                    break;
                }
                case TilePicture::Count: break;
                }
                u8* const pixel = image.at(tile * kSize + x, y);
                for (u32 c = 0; c < 3; ++c) pixel[c] = static_cast<u8>(clamp(static_cast<f32>(color >> (16 - 8 * c) & 255) * light, 0.0f, 255.0f));
                pixel[3] = alpha;
            }
        }
    }
    return image;
}

Image drawDot(u32 size) {
    Image image;
    image.width = image.height = size;
    image.pixels.resize(static_cast<usize>(size) * size * 4);
    const f32 middle = static_cast<f32>(size) * 0.5f;
    for (u32 y = 0; y < size; ++y) {
        for (u32 x = 0; x < size; ++x) {
            const f32 away = length(Vec2{static_cast<f32>(x) + 0.5f - middle, static_cast<f32>(y) + 0.5f - middle});
            u8* const pixel = image.at(x, y);
            pixel[0] = pixel[1] = pixel[2] = 255;
            pixel[3] = static_cast<u8>(saturate(middle - away) * 255.0f);
        }
    }
    return image;
}

Image drawHills(u32 seed, u32 width, u32 height) {
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<usize>(width) * height * 4);
    Pcg32 random(seed);
    const f32 a = random.nextFloat() * kTwoPi, b = random.nextFloat() * kTwoPi, c = random.nextFloat() * kTwoPi;
    for (u32 x = 0; x < width; ++x) {
        const f32 t = kTwoPi * static_cast<f32>(x) / static_cast<f32>(width);
        const f32 top = static_cast<f32>(height) * (0.42f + 0.2f * sin(t + a) + 0.13f * sin(3.0f * t + b) + 0.06f * sin(7.0f * t + c));
        for (u32 y = 0; y < height; ++y) {
            u8* const pixel = image.at(x, y);
            const f32 shade = 1.0f - 0.35f * static_cast<f32>(y) / static_cast<f32>(height);
            pixel[0] = pixel[1] = pixel[2] = static_cast<u8>(255.0f * shade);
            pixel[3] = static_cast<u8>(saturate(static_cast<f32>(y) - top) * 255.0f);
        }
    }
    return image;
}

} // namespace nt::packs::pixels
