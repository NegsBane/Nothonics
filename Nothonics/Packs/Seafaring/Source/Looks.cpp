#include <Nothonics/Packs/Seafaring/Looks.h>

#include <Nothonics/Packs/Seafaring/ShipModel.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Clay.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::seafaring {

using basics::Emblem;

Span<const WoodKind> woodKinds() {
    static constexpr WoodKind kKinds[] = {
        {"Dark oak", 0x7E5232, 0x4C3A2C, 0xC79F6E, 0xA9773F, 0x3A2A20, 0xE6CB98},
        {"Golden oak", 0xB8854A, 0x55604F, 0xD9B98A, 0xC08F55, 0x33302E, 0x8A5B36},
        {"Pale pine", 0xDDBE8E, 0x8C8468, 0xE9D3AA, 0xD8B27A, 0x8A6238, 0x9A6A40},
        {"Mahogany", 0x7A2F22, 0x43241E, 0xB0704A, 0x8C4630, 0x2E1714, 0xE2BE88},
        {"Ebony", 0x2E2826, 0x231F1E, 0x7C6654, 0x4A3C33, 0x171415, 0xD2AC74},
        {"Driftwood", 0x9A948A, 0x6B6E68, 0xB9B4A8, 0x8E877B, 0x55514B, 0xB07C48},
    };
    return kKinds;
}

Span<const SidePaint> sidePaints() {
    static constexpr SidePaint kPaints[] = {
        {"Blood red", Stripe::Plain, 0x7C211B, 0, 0xD9A53A},
        {"Royal blue", Stripe::Edged, 0x2B4C86, 0xE9DFC4, 0xE3B54C},
        {"Golden scrolls", Stripe::Scrolls, 0x17324A, 0xE0AE42, 0xE0AE42},
        {"Flames", Stripe::Flames, 0x1B1614, 0xE8590C, 0xB8772C},
        {"Harlequin", Stripe::Diamonds, 0x8E1F26, 0xE7C66A, 0xD9A53A},
        {"Waves", Stripe::Waves, 0xBFE3E0, 0x1C6E86, 0xC9D2D6},
        {"Shark's teeth", Stripe::Teeth, 0x1A1B1F, 0xEDE7D8, 0x9AA2AB},
        {"Checkers", Stripe::Checkers, 0x202226, 0xEFE8D6, 0xC79A3A},
        {"Bare wood", Stripe::Plain, 0xA98A66, 0, 0xB58A3C},
    };
    return kPaints;
}

Span<const SailDesign> sailDesigns() {
    static constexpr SailDesign kDesigns[] = {
        {"Weathered", Weave::Plain, 0x6A625C},
        {"White", Weave::Plain, 0xFFF6E2},
        {"The skull", Weave::Plain, 0x2A2829, 0, Emblem::Skull, 0xEDE6D6},
        {"Red stripes", Weave::Stripes, 0xF7EEDB, 0xB0352C},
        {"Blue bands", Weave::Bands, 0xF4EDDC, 0x2F5C94},
        {"The sun", Weave::Plain, 0xF3E4C0, 0, Emblem::Sun, 0xC8791E},
        {"The kraken", Weave::Plain, 0x2C6468, 0, Emblem::Kraken, 0xE9D9B0},
        {"The compass", Weave::Halves, 0xF1E6CC, 0xD9C59A, Emblem::Compass, 0x23456E},
        {"The cross", Weave::Cross, 0xF8F0DD, 0xB4272B},
        {"The eagle", Weave::Chevrons, 0xE9BE4B, 0xDBA935, Emblem::Eagle, 0x1C1A1E},
        {"Blood", Weave::Plain, 0x8E1D22},
        // Only for the smaller vessels: randomLook does not come to them, so that a ship keeps the sails it has always had
        {"Tanned", Weave::Plain, 0xA4603A},
        {"Red and ochre", Weave::Stripes, 0xD9B06A, 0x96301F},
        {"Undyed", Weave::Plain, 0xE3D3AE},
    };
    return kDesigns;
}

Span<const SailDesign> flagDesigns() {
    static constexpr SailDesign kDesigns[] = {
        {"Jolly Roger", Weave::Plain, 0x161416, 0, Emblem::Skull, 0xE1DAC8},
        {"Cross of the navy", Weave::Cross, 0x203A70, 0xC42C28},
        {"Red skull", Weave::Plain, 0x9C1B1E, 0, Emblem::Skull, 0xF0E9D9},
        {"Sun", Weave::Halves, 0x2A6F8E, 0x24607C, Emblem::Sun, 0xF2C24A},
        {"Star", Weave::Bands, 0x1F6B4A, 0xF2EBD8, Emblem::Star, 0xB02A2A},
        {"Anchor", Weave::Plain, 0xF2EBD8, 0, Emblem::Anchor, 0x1F3F73},
        {"Kraken", Weave::Plain, 0x123A3E, 0, Emblem::Kraken, 0xD8C68C},
    };
    return kDesigns;
}

Span<const CannonFinish> cannonFinishes() {
    static constexpr CannonFinish kFinishes[] = {
        {"Black iron", 0x2B2D31, 0.42f, 0.85f, 0xD9A53A, 0},
        {"Bronze", 0xB0793A, 0.3f, 1.0f, 0xE8C56A, 0x7C211B},
        {"Old bronze", 0x4F8A78, 0.6f, 0.55f, 0xB0793A, 0x5A3A24},
        {"Bright steel", 0xC3C8CE, 0.22f, 1.0f, 0x3A3D42, 0x2B4C86},
        {"Gilded", 0xE8B23E, 0.2f, 1.0f, 0xF6E3A0, 0x26211F},
        {"Red and black", 0x8C1A1C, 0.35f, 0.25f, 0xE0B24A, 0x1E1B1B},
    };
    return kFinishes;
}

Span<const FigureFinish> figureFinishes() {
    static constexpr FigureFinish kFinishes[] = {{"Gilded", 0xDDA83C, 0.3f, 1.0f}, {"Painted white", 0xEEE8DA, 0.45f, 0.0f}, {"Dark wood", 0x3E2A1D, 0.6f, 0.0f}, {"Verdigris", 0x5C9C88, 0.65f, 0.35f}, {"Red lacquer", 0x9A1C1E, 0.18f, 0.0f}};
    return kFinishes;
}

Span<const char* const> figureNames() {
    static constexpr const char* kNames[] = {"Eagle", "Dragon", "Lion", "Sea horse", "Serpent", "Swan", "Skull", "King of the sea", "Spirit", "None"};
    return kNames;
}

ShipLook pirateLook() { return {}; }
ShipLook navyLook() { return {.wood = 1, .paint = 1, .sails = 1, .flag = 1, .cannons = 0, .figure = static_cast<u32>(Figure::Lion), .finish = 0}; }
ShipLook randomLook(u32 seed) {
    Pcg32 random(seed);
    const auto any = [&](usize count) { return random.nextBelow(static_cast<u32>(count)); };
    ShipLook look;
    look.wood = any(woodKinds().size()), look.paint = any(sidePaints().size()), look.sails = any(sailDesigns().size() - 3), look.flag = any(flagDesigns().size());
    look.cannons = any(cannonFinishes().size()), look.figure = any(figureNames().size() - 1), look.finish = any(figureFinishes().size());
    return look;
}

ShipLook vesselLook(ShipKind kind, u32 seed) {
    if (kind == ShipKind::GreatShip) return randomLook(seed);
    Pcg32 random(seed);
    const auto one = [&]<usize N>(const u32 (&of)[N]) { return of[random.nextBelow(static_cast<u32>(N))]; };
    ShipLook look;
    look.figure = static_cast<u32>(Figure::None);
    look.flag = one({1, 3, 4, 5});
    switch (kind) {
    case ShipKind::FishingBoat: look.wood = one({0, 1, 5}), look.paint = one({0, 1, 8}), look.sails = one({11, 11, 13}); break;
    case ShipKind::Cog: look.wood = one({0, 1, 2, 5}), look.paint = one({0, 1, 2}), look.sails = one({3, 4, 8, 13, 7}); break;
    case ShipKind::Unireme: look.wood = one({0, 1, 2}), look.paint = one({0, 1, 4}), look.sails = one({12, 3, 5, 13}); break;
    case ShipKind::RowBoat:
    case ShipKind::Canoe: look.wood = one({0, 1, 5}), look.paint = one({0, 1, 2, 4, 8}), look.sails = 11; break;
    default: look.wood = one({0, 1}), look.paint = one({0, 1, 4}), look.sails = one({10, 12, 3, 9}); break;
    }
    return look;
}

// --- Painting ------------------------------------------------------------------------------------------------------------------------

namespace {
Vec3 rgb(u32 hex) { return Vec3{static_cast<f32>(hex >> 16 & 255), static_cast<f32>(hex >> 8 & 255), static_cast<f32>(hex & 255)} / 255.0f; }

void put(asset::Image& image, u32 x, u32 y, Vec3 color) {
    u8* const out = image.at(x, y);
    out[0] = static_cast<u8>(saturate(color.x) * 255.0f + 0.5f), out[1] = static_cast<u8>(saturate(color.y) * 255.0f + 0.5f), out[2] = static_cast<u8>(saturate(color.z) * 255.0f + 0.5f), out[3] = 255;
}
Vec3 pick(const asset::Image& image, f32 u, f32 v) { // the nearest pixel; repeats
    const u32 x = static_cast<u32>(fract(u) * static_cast<f32>(image.width)) % image.width, y = static_cast<u32>(fract(v) * static_cast<f32>(image.height)) % image.height;
    const u8* const p = image.at(x, y);
    return Vec3{static_cast<f32>(p[0]), static_cast<f32>(p[1]), static_cast<f32>(p[2])} / 255.0f;
}

// at: meters along the side, and up from the deck
Vec3 stripeAt(const SidePaint& paint, Vec2 at, f32 pixel) {
    const Vec3 ground = rgb(paint.ground), second = rgb(paint.second);
    const auto over = [&](Vec3 below, Vec3 color, f32 distance) { return nt::lerp(below, color, saturate(0.5f - distance / pixel)); };
    const f32 x = at.x, y = at.y, w = kTwoPi / kStripeLength;
    switch (paint.pattern) {
    case Stripe::Plain: return ground;
    case Stripe::Edged: return over(over(ground, second, abs(y - 0.34f) - 0.025f), second, abs(y - 0.94f) - 0.025f);
    case Stripe::Scrolls: {
        // Waves that roll up, one after the other
        constexpr f32 kCell = 0.5f;
        const f32 cell = floor(x / kCell);
        Vec3 color = over(over(ground, second, abs(y - 0.06f) - 0.014f), second, abs(y - 0.985f) - 0.014f);
        for (f32 i = cell - 1.0f; i <= cell + 1.0f; i += 1.0f) {
            const Vec2 q{x - (i + 0.5f) * kCell, y - 0.6f};
            const f32 r = length(q), a = modulo(atan2(q.y, q.x) + kPi, kTwoPi) / kTwoPi;
            const f32 arm = min(abs(r - 0.075f * a - 0.018f), min(abs(r - 0.075f * (a + 1.0f) - 0.018f), abs(r - 0.075f * (a + 2.0f) - 0.018f)));
            if (r < 0.19f) color = over(color, second, arm - 0.015f);
            // The stem, from below the last one
            const f32 t = saturate((q.x + kCell * 0.5f) / kCell);
            const f32 stem = -0.33f + 0.17f * t * t * t * t;
            if (q.x > -kCell * 0.5f && q.x < kCell * 0.5f) color = over(color, second, abs(q.y - stem) - 0.018f);
            color = over(color, second, length(q) - 0.026f);
            color = over(color, second, basics::toOval(q, {-0.12f, -0.24f}, {0.07f, 0.02f}, 0.6f));
        }
        return color;
    }
    case Stripe::Flames: {
        const f32 sway = 0.06f * sin(w * 3.0f * x + y * 7.0f);
        const f32 tall = 0.5f + 0.24f * sin(w * 5.0f * (x + sway)) + 0.16f * sin(w * 11.0f * (x + sway) + 1.0f) + 0.09f * sin(w * 23.0f * (x + sway) + y * 5.0f);
        const f32 heat = 1.0f - y / max(tall, 0.05f);
        const auto band = [&](Vec3 below, Vec3 color, f32 from) { return nt::lerp(below, color, saturate((heat - from) * 26.0f)); };
        return band(band(band(band(ground, {0.6f, 0.07f, 0.03f}, 0.0f), second, 0.2f), {0.98f, 0.72f, 0.16f}, 0.45f), {1.0f, 0.93f, 0.6f}, 0.72f);
    }
    case Stripe::Diamonds: {
        const Vec2 q{fract(x / 0.4f) - 0.5f, fract(y / 0.7f - 0.45f) - 0.5f};
        const Vec3 color = over(ground, second, (abs(q.x) + abs(q.y) - 0.5f) * 0.3f);
        return over(color, ground * 0.35f, abs(abs(q.x) + abs(q.y) - 0.5f) * 0.3f - 0.006f);
    }
    case Stripe::Waves: {
        Vec3 color = ground;
        for (u32 i = 0; i < 3; ++i) {
            const f32 k = static_cast<f32>(i), t = fract(x / 0.5f + k * 0.37f), crest = 0.86f - 0.25f * k + 0.1f * pow(1.0f - abs(2.0f * t - 1.0f), 1.6f);
            color = over(color, nt::lerp(second, Vec3{0.02f, 0.13f, 0.24f}, k * 0.38f), y - crest);
            color = over(color, {0.96f, 0.98f, 0.97f}, abs(y - crest + 0.014f) - 0.012f);
        }
        return color;
    }
    case Stripe::Teeth: {
        const f32 upper = abs(2.0f * fract(x / 0.25f) - 1.0f), lower = abs(2.0f * fract(x / 0.25f + 0.5f) - 1.0f);
        const Vec3 color = over(ground, second, (0.99f - 0.42f * upper - y) * 0.35f);
        return over(color, second, (y - 0.06f - 0.34f * lower) * 0.35f);
    }
    case Stripe::Checkers: {
        const f32 cell = kStripeHeight / 5.0f, along = kStripeLength / 20.0f;
        const bool odd = modulo(floor(x / along) + floor(y / cell), 2.0f) > 0.5f;
        return odd ? second : ground;
    }
    }
    return ground;
}

// at: -aspect..aspect across, -1..1 down
Vec3 clothAt(const SailDesign& design, Vec2 at, f32 aspect, f32 pixel, bool whole) {
    const Vec3 ground = rgb(design.cloth), second = rgb(design.second);
    const auto over = [&](Vec3 below, Vec3 color, f32 distance) { return nt::lerp(below, color, saturate(0.5f - distance / pixel)); };
    Vec3 color = ground;
    switch (design.pattern) {
    case Weave::Plain: break;
    case Weave::Stripes: color = over(ground, second, (abs(fract((at.x / aspect + 1.0f) * 4.5f) - 0.5f) - 0.25f) * aspect / 4.5f); break;
    case Weave::Bands: color = over(ground, second, (abs(fract((at.y + 1.0f) * 1.5f + 0.0f) - 0.5f) - 0.25f) / 1.5f); break;
    case Weave::Halves: color = over(ground, second, -at.x); break;
    case Weave::Cross:
        if (whole) color = over(over(ground, ground * 0.35f + second * 0.1f, min(abs(at.x), abs(at.y)) - 0.27f), second, min(abs(at.x), abs(at.y)) - 0.2f);
        break;
    case Weave::Chevrons: color = over(ground, second, (abs(fract((at.y - abs(at.x) * 0.6f) * 1.5f) - 0.5f) - 0.25f) / 1.5f); break;
    }
    if (whole && design.emblem != Emblem::None) {
        const f32 size = 0.84f;
        color = nt::lerp(color, rgb(design.ink), basics::emblemAt(design.emblem, at / size, pixel / size));
    }
    return color;
}
} // namespace

asset::Image paintStripe(const SidePaint& paint, const asset::Image& boards, u32 width) {
    asset::Image image;
    image.width = width, image.height = max(static_cast<u32>(static_cast<f32>(width) * kStripeHeight / kStripeLength), 1u);
    image.pixels.resize(image.width * image.height * 4);
    const f32 pixel = kStripeLength / static_cast<f32>(width);
    jobs::parallelFor(image.height, 16, [&](u32 begin, u32 end) {
        for (u32 y = begin; y < end; ++y) {
            for (u32 x = 0; x < image.width; ++x) {
                const Vec2 uv{(static_cast<f32>(x) + 0.5f) / static_cast<f32>(image.width), (static_cast<f32>(y) + 0.5f) / static_cast<f32>(image.height)};
                const Vec3 wood = pick(boards, uv.x, uv.y);
                // The boards show through as light and shade, and where the paint has gone.
                const f32 shade = saturate((wood.x + wood.y + wood.z) / 3.0f * 1.18f), worn = smoothstep(0.62f, 0.42f, shade) * 0.25f;
                put(image, x, y, nt::lerp(stripeAt(paint, uv * Vec2{kStripeLength, kStripeHeight}, pixel) * (0.3f + 0.75f * shade), wood * 0.6f, worn));
            }
        }
    });
    return image;
}

asset::Image paintSail(const SailDesign& design, const asset::Image& canvas, u32 width, u32 height, f32 aspect, bool whole) {
    asset::Image image;
    image.width = width, image.height = height;
    image.pixels.resize(width * height * 4);
    const f32 pixel = 2.0f / static_cast<f32>(height);
    jobs::parallelFor(height, 16, [&](u32 begin, u32 end) {
        for (u32 y = begin; y < end; ++y) {
            for (u32 x = 0; x < width; ++x) {
                const Vec2 uv{(static_cast<f32>(x) + 0.5f) / static_cast<f32>(width), (static_cast<f32>(y) + 0.5f) / static_cast<f32>(height)};
                const Vec3 cloth = pick(canvas, uv.x * aspect, uv.y);
                put(image, x, y, clothAt(design, {(uv.x * 2.0f - 1.0f) * aspect, uv.y * 2.0f - 1.0f}, aspect, pixel, whole) * cloth * 1.08f);
            }
        }
    });
    return image;
}

// --- Figureheads ---------------------------------------------------------------------------------------------------------------------

geometry::Mesh sculptFigure(Figure figure) {
    geometry::Clay clay;
    clay.mirrored = true;
    const auto about = [](Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); };
    constexpr Vec3 kX{1, 0, 0};
    // Feathers in a fan along the side of the bow
    const auto wing = [&](Vec3 root, f32 size, u32 count) {
        for (u32 i = 0; i < count; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(count - 1);
            const Vec3 from = root + Vec3{0.0f, -0.24f * t, 0.05f} * size, to = root + Vec3{lerp(0.25f, 0.5f, t * (1.6f - t)), 0.46f - 0.85f * t, 0.7f + 0.35f * t} * size, d = to - from;
            clay.egg(nt::lerp(from, to, 0.5f), {0.026f * size, length(d) * 0.55f, 0.092f * size}, 0.012f, Quat::fromTo({0, 1, 0}, normalize(d)));
        }
        clay.cone(root, 0.07f * size, root + Vec3{0.17f, 0.2f, 0.4f} * size, 0.035f * size, 0.05f);
    };
    switch (figure) {
    case Figure::None: return {};
    case Figure::SeaKing: return sculptFigure(Figure::Lion); // only the Models pack has these two
    case Figure::Spirit: return sculptFigure(Figure::Eagle);
    case Figure::Eagle: {
        clay.egg({0, 0, 0}, {0.18f, 0.36f, 0.21f}, 0.05f, about(kX, -0.55f));
        clay.cone({0, 0.22f, -0.13f}, 0.115f, {0, 0.46f, -0.29f}, 0.075f, 0.08f);
        clay.egg({0, 0.53f, -0.35f}, {0.088f, 0.085f, 0.115f}, 0.04f);
        clay.cone({0, 0.52f, -0.43f}, 0.05f, {0, 0.49f, -0.55f}, 0.032f, 0.025f), clay.cone({0, 0.49f, -0.55f}, 0.032f, {0, 0.405f, -0.585f}, 0.006f, 0.02f);
        clay.egg({0.055f, 0.585f, -0.39f}, {0.03f, 0.014f, 0.05f}, 0.015f, about(kX, 0.3f)); // a stern look
        clay.ball({0.076f, 0.55f, -0.405f}, 0.017f, -0.006f), clay.ball({0.066f, 0.55f, -0.403f}, 0.016f, 0.0f);
        for (u32 row = 0; row < 4; ++row) { // feathers on its breast
            for (u32 i = 0; i < 3; ++i) {
                const f32 a = 0.28f + 0.5f * static_cast<f32>(i) - (row % 2 ? 0.25f : 0.0f), y = 0.14f - 0.11f * static_cast<f32>(row);
                clay.egg({sin(a) * 0.165f, y, -0.13f + 0.6f * -y * 0.35f - cos(a) * 0.085f}, {0.04f, 0.06f, 0.022f}, 0.008f, about(kX, -0.7f));
            }
        }
        wing({0.1f, 0.18f, 0.02f}, 1.12f, 8);
        break;
    }
    case Figure::Dragon: {
        const Vec3 neck[] = {{0, -0.42f, 0.42f}, {0, -0.3f, 0.14f}, {0, -0.06f, -0.06f}, {0, 0.18f, -0.17f}, {0, 0.38f, -0.33f}, {0, 0.46f, -0.5f}};
        clay.tube(neck, 0.21f, 0.1f, 0.03f);
        clay.egg({0, 0.46f, -0.6f}, {0.115f, 0.1f, 0.17f}, 0.05f);
        clay.cone({0, 0.45f, -0.7f}, 0.08f, {0, 0.4f, -0.97f}, 0.05f, 0.05f);   // the snout
        clay.ball({0.034f, 0.435f, -1.0f}, 0.03f, 0.02f), clay.ball({0.036f, 0.44f, -1.03f}, 0.012f, -0.006f);
        clay.cone({0, 0.36f, -0.6f}, 0.06f, {0, 0.225f, -0.87f}, 0.032f, 0.035f); // the jaw
        for (u32 i = 0; i < 4; ++i) {
            const f32 z = -0.74f - 0.07f * static_cast<f32>(i);
            clay.cone({0.044f, 0.375f + 0.02f * static_cast<f32>(i) - 0.02f, z}, 0.013f, {0.046f, 0.325f + 0.012f * static_cast<f32>(i) - 0.02f, z - 0.01f}, 0.002f, 0.005f);
        }
        clay.cone({0.0f, 0.3f, -0.68f}, 0.022f, {0, 0.3f, -0.98f}, 0.006f, 0.02f); // a tongue
        clay.egg({0.082f, 0.515f, -0.66f}, {0.035f, 0.022f, 0.06f}, 0.02f, about(kX, 0.35f));
        clay.ball({0.092f, 0.485f, -0.675f}, 0.022f, 0.006f);
        clay.cone({0.06f, 0.53f, -0.52f}, 0.036f, {0.13f, 0.66f, -0.3f}, 0.024f, 0.02f), clay.cone({0.13f, 0.66f, -0.3f}, 0.024f, {0.14f, 0.7f, -0.08f}, 0.004f, 0.01f); // horns
        clay.cone({0.1f, 0.43f, -0.5f}, 0.028f, {0.2f, 0.45f, -0.36f}, 0.006f, 0.02f);
        for (u32 i = 0; i < 7; ++i) { // a crest down the neck
            const f32 t = static_cast<f32>(i) / 6.0f;
            const Vec3 at = nt::lerp(Vec3{0, 0.52f, -0.4f}, Vec3{0, 0.02f, 0.16f}, t) + Vec3{0, 0.03f, 0.05f} * sin(t * kPi);
            clay.cone(at, 0.03f, at + Vec3{0, 0.1f, 0.12f}, 0.005f, 0.015f);
        }
        for (u32 i = 0; i < 8; ++i) { // plates below it
            const f32 t = static_cast<f32>(i) / 7.0f;
            clay.egg(nt::lerp(nt::lerp(Vec3{0, 0.3f, -0.42f}, Vec3{0, -0.05f, -0.24f}, min(t * 2.0f, 1.0f)), Vec3{0, -0.36f, 0.0f}, max(t * 2.0f - 1.0f, 0.0f)), {0.07f + 0.07f * t, 0.035f, 0.035f}, 0.008f, about(kX, 0.6f));
        }
        // Wings, folded back
        clay.cone({0.13f, 0.02f, 0.08f}, 0.06f, {0.3f, 0.5f, 0.5f}, 0.028f, 0.05f);
        for (u32 i = 0; i < 4; ++i) {
            const f32 t = static_cast<f32>(i) / 3.0f;
            const Vec3 to{0.42f + 0.1f * t, 0.42f - 0.62f * t, 1.05f - 0.12f * t};
            clay.cone({0.3f, 0.5f, 0.5f}, 0.024f, to, 0.008f, 0.012f);
            const Vec3 middle = nt::lerp(nt::lerp(Vec3{0.13f, 0.05f, 0.1f}, Vec3{0.3f, 0.5f, 0.5f}, 0.55f), to, 0.42f), way = normalize(to - Vec3{0.3f, 0.5f, 0.5f});
            clay.egg(middle, {0.024f, 0.36f, 0.12f}, 0.02f, Quat::fromTo({0, 1, 0}, way));
        }
        break;
    }
    case Figure::Lion: {
        clay.egg({0, -0.08f, 0.1f}, {0.2f, 0.36f, 0.26f}, 0.05f, about(kX, -0.6f));
        for (u32 ring = 0; ring < 3; ++ring) { // the mane, in locks
            const u32 count = ring == 0 ? 6 : 7;
            for (u32 i = 0; i < count; ++i) {
                const f32 a = kPi * (static_cast<f32>(i) + 0.25f * static_cast<f32>(ring)) / static_cast<f32>(count - 1), r = 0.13f + 0.05f * static_cast<f32>(ring);
                const Vec3 root{sin(a) * r, 0.3f + cos(a) * r * 1.1f, -0.3f + 0.1f * static_cast<f32>(ring)}, way{sin(a) * 0.1f, cos(a) * 0.08f - 0.07f, 0.13f};
                clay.cone(root, 0.058f, root + way, 0.018f, 0.018f);
            }
        }
        clay.egg({0, 0.3f, -0.3f}, {0.13f, 0.15f, 0.15f}, 0.05f);
        clay.egg({0, 0.245f, -0.44f}, {0.075f, 0.062f, 0.085f}, 0.04f); // muzzle
        clay.cone({0, 0.33f, -0.42f}, 0.036f, {0, 0.285f, -0.52f}, 0.03f, 0.03f);
        clay.egg({0, 0.285f, -0.535f}, {0.03f, 0.018f, 0.018f}, 0.008f);
        clay.egg({0.035f, 0.232f, -0.495f}, {0.042f, 0.034f, 0.045f}, 0.012f); // cheeks with whiskers
        clay.cone({0, 0.165f, -0.4f}, 0.045f, {0, 0.155f, -0.47f}, 0.036f, 0.02f);
        clay.egg({0, 0.19f, -0.52f}, {0.06f, 0.012f, 0.06f}, -0.008f); // it roars, a little
        clay.egg({0.055f, 0.365f, -0.41f}, {0.034f, 0.016f, 0.03f}, 0.014f), clay.ball({0.054f, 0.335f, -0.422f}, 0.017f, 0.004f);
        clay.egg({0.115f, 0.44f, -0.27f}, {0.04f, 0.045f, 0.022f}, 0.015f);
        clay.cone({0.13f, -0.12f, -0.05f}, 0.095f, {0.17f, -0.3f, -0.22f}, 0.065f, 0.05f), clay.cone({0.17f, -0.3f, -0.22f}, 0.065f, {0.15f, -0.22f, -0.46f}, 0.05f, 0.03f);
        clay.egg({0.15f, -0.21f, -0.51f}, {0.06f, 0.045f, 0.07f}, 0.02f); // paws
        for (u32 i = 0; i < 3; ++i) clay.ball({0.117f + 0.033f * static_cast<f32>(i), -0.222f, -0.565f}, 0.021f, 0.008f);
        clay.cone({0.1f, -0.25f, 0.3f}, 0.13f, {0.06f, -0.4f, 0.75f}, 0.05f, 0.08f);
        break;
    }
    case Figure::Horse: {
        const Vec3 neck[] = {{0, -0.3f, 0.3f}, {0, -0.14f, 0.05f}, {0, 0.12f, -0.12f}, {0, 0.38f, -0.24f}, {0, 0.52f, -0.32f}};
        clay.tube(neck, 0.21f, 0.088f, 0.03f);
        clay.egg({0, 0.52f, -0.38f}, {0.085f, 0.1f, 0.12f}, 0.04f);
        clay.cone({0, 0.49f, -0.43f}, 0.076f, {0, 0.3f, -0.63f}, 0.048f, 0.04f);
        clay.egg({0, 0.275f, -0.65f}, {0.05f, 0.045f, 0.055f}, 0.025f);
        clay.ball({0.032f, 0.29f, -0.69f}, 0.013f, -0.008f);
        clay.egg({0.052f, 0.485f, -0.49f}, {0.02f, 0.026f, 0.026f}, 0.01f);
        clay.cone({0.045f, 0.6f, -0.36f}, 0.026f, {0.062f, 0.72f, -0.35f}, 0.004f, 0.012f); // ears
        for (u32 i = 0; i < 9; ++i) { // the mane flies back
            const f32 t = static_cast<f32>(i) / 8.0f;
            const Vec3 at = nt::lerp(Vec3{0.015f, 0.62f, -0.31f}, Vec3{0.03f, 0.04f, 0.14f}, t);
            clay.cone(at, 0.036f, at + Vec3{0.04f, 0.05f - 0.06f * t, 0.17f}, 0.022f, 0.014f), clay.cone(at + Vec3{0.04f, 0.05f - 0.06f * t, 0.17f}, 0.022f, at + Vec3{0.05f, 0.09f - 0.1f * t, 0.28f}, 0.004f, 0.008f);
        }
        clay.cone({0.1f, -0.12f, -0.08f}, 0.085f, {0.15f, -0.02f, -0.36f}, 0.052f, 0.05f), clay.cone({0.15f, -0.02f, -0.36f}, 0.05f, {0.14f, -0.27f, -0.42f}, 0.03f, 0.02f); // galloping
        clay.cone({0.14f, -0.27f, -0.42f}, 0.032f, {0.14f, -0.35f, -0.36f}, 0.046f, 0.012f);
        // And behind, a fish
        const Vec3 tail[] = {{0, -0.28f, 0.28f}, {0.02f, -0.42f, 0.55f}, {0.04f, -0.36f, 0.85f}, {0.05f, -0.16f, 1.0f}};
        clay.tube(tail, 0.18f, 0.045f, 0.04f);
        clay.egg({0.12f, -0.03f, 1.08f}, {0.12f, 0.03f, 0.1f}, 0.03f, about({0, 0, 1}, 0.7f));
        clay.egg({0.24f, -0.22f, 0.32f}, {0.03f, 0.13f, 0.16f}, 0.02f, about({0, 0, 1}, 0.6f));
        break;
    }
    case Figure::Serpent: {
        const Vec3 body[] = {{0, -0.55f, 0.75f}, {0, -0.42f, 0.42f}, {0, -0.12f, 0.24f}, {0, 0.12f, 0.02f}, {0, 0.02f, -0.2f}, {0, -0.16f, -0.36f}, {0, -0.12f, -0.56f}, {0, 0.1f, -0.68f}, {0, 0.3f, -0.7f}, {0, 0.43f, -0.78f}};
        clay.tube(body, 0.17f, 0.075f, 0.03f);
        clay.egg({0, 0.44f, -0.88f}, {0.1f, 0.062f, 0.15f}, 0.04f);
        clay.cone({0, 0.43f, -0.94f}, 0.06f, {0, 0.4f, -1.1f}, 0.034f, 0.03f);
        clay.cone({0, 0.37f, -0.88f}, 0.044f, {0, 0.29f, -1.06f}, 0.022f, 0.02f);
        clay.cone({0.03f, 0.395f, -1.08f}, 0.011f, {0.032f, 0.31f, -1.09f}, 0.002f, 0.004f); // fangs
        clay.egg({0.07f, 0.475f, -0.93f}, {0.024f, 0.02f, 0.034f}, 0.01f);
        for (u32 i = 0; i < 5; ++i) { // a frill
            const f32 a = 0.25f + 0.55f * static_cast<f32>(i);
            clay.cone({sin(a) * 0.06f, 0.4f + cos(a) * 0.05f, -0.77f}, 0.026f, {sin(a) * 0.25f, 0.41f + cos(a) * 0.22f, -0.62f}, 0.006f, 0.012f);
            clay.egg({sin(a + 0.2f) * 0.13f, 0.4f + cos(a + 0.2f) * 0.115f, -0.71f}, {0.055f, 0.055f, 0.011f}, 0.012f, about(kX, 0.7f));
        }
        for (u32 i = 0; i < 12; ++i) { // spines
            const f32 t = static_cast<f32>(i) / 11.0f * 8.2f;
            const u32 k = min(static_cast<u32>(t), 8u);
            const Vec3 at = nt::lerp(body[k], body[k + 1], t - static_cast<f32>(k)), way = normalize(body[k + 1] - body[k]), back = normalize(cross(Vec3{1, 0, 0}, way));
            const f32 r = lerp(0.17f, 0.075f, t / 9.0f);
            clay.cone(at + back * (r * 0.8f), 0.028f, at + back * (r + 0.085f) - way * 0.05f, 0.004f, 0.012f);
        }
        clay.egg({0.2f, -0.28f, 0.42f}, {0.025f, 0.12f, 0.2f}, 0.02f, about({0, 0, 1}, 0.8f));
        break;
    }
    case Figure::Swan: {
        clay.egg({0, -0.16f, 0.2f}, {0.21f, 0.24f, 0.4f}, 0.05f, about(kX, 0.3f));
        const Vec3 neck[] = {{0, -0.12f, -0.08f}, {0, 0.0f, -0.32f}, {0, 0.2f, -0.4f}, {0, 0.4f, -0.3f}, {0, 0.58f, -0.3f}, {0, 0.63f, -0.42f}};
        clay.tube(neck, 0.15f, 0.052f, 0.03f);
        clay.egg({0, 0.62f, -0.47f}, {0.056f, 0.056f, 0.082f}, 0.025f);
        clay.cone({0, 0.61f, -0.53f}, 0.034f, {0, 0.545f, -0.67f}, 0.016f, 0.02f), clay.ball({0, 0.64f, -0.545f}, 0.021f, 0.01f);
        clay.ball({0.047f, 0.63f, -0.5f}, 0.012f, 0.003f);
        wing({0.15f, 0.04f, 0.02f}, 1.12f, 9);
        // A crown around the neck
        for (u32 i = 0; i < 5; ++i) {
            const f32 a = kPi * static_cast<f32>(i) / 4.0f;
            clay.cone({sin(a) * 0.1f, 0.08f + 0.02f * cos(a), -0.36f - cos(a) * 0.09f}, 0.022f, {sin(a) * 0.12f, 0.15f, -0.38f - cos(a) * 0.12f}, 0.012f, 0.012f);
        }
        break;
    }
    case Figure::Skull: {
        clay.egg({0, 0.22f, -0.34f}, {0.23f, 0.24f, 0.27f}, 0.05f);
        clay.egg({0, 0.04f, -0.47f}, {0.135f, 0.11f, 0.12f}, 0.06f);
        clay.cone({0.13f, 0.1f, -0.42f}, 0.05f, {0.17f, 0.12f, -0.28f}, 0.03f, 0.04f); // cheekbones
        clay.egg({0.09f, 0.195f, -0.57f}, {0.068f, 0.062f, 0.09f}, -0.02f);
        clay.cone({0.0f, 0.12f, -0.6f}, 0.014f, {0.018f, 0.075f, -0.62f}, 0.02f, -0.012f);
        clay.cone({0.1f, -0.06f, -0.38f}, 0.045f, {0.0f, -0.125f, -0.52f}, 0.05f, 0.03f), clay.cone({0.15f, 0.06f, -0.27f}, 0.034f, {0.1f, -0.06f, -0.38f}, 0.044f, 0.03f);
        for (u32 i = 0; i < 4; ++i) { // teeth
            const f32 x = 0.017f + 0.033f * static_cast<f32>(i), z = -0.585f + 3.6f * x * x;
            clay.cone({x, 0.0f, z}, 0.0155f, {x, -0.036f, z - 0.004f}, 0.0135f, 0.004f), clay.cone({x, -0.062f, z + 0.008f}, 0.0135f, {x, -0.085f, z + 0.012f}, 0.0145f, 0.004f);
        }
        // Bones, crossed behind it, and a scarf that flies back
        clay.cone({-0.02f, -0.02f, -0.1f}, 0.042f, {0.5f, 0.38f, 0.05f}, 0.036f, 0.02f), clay.cone({-0.02f, -0.02f, -0.1f}, 0.042f, {0.44f, -0.36f, 0.05f}, 0.036f, 0.02f);
        clay.ball({0.55f, 0.36f, 0.06f}, 0.056f, 0.02f), clay.ball({0.49f, 0.44f, 0.05f}, 0.056f, 0.02f), clay.ball({0.43f, -0.42f, 0.05f}, 0.056f, 0.02f), clay.ball({0.51f, -0.35f, 0.06f}, 0.056f, 0.02f);
        clay.egg({0, 0.36f, -0.3f}, {0.225f, 0.06f, 0.265f}, 0.012f, about(kX, 0.18f));
        clay.cone({0.05f, 0.3f, -0.08f}, 0.055f, {0.1f, 0.24f, 0.25f}, 0.04f, 0.03f), clay.cone({0.1f, 0.24f, 0.25f}, 0.04f, {0.16f, 0.3f, 0.5f}, 0.012f, 0.02f);
        clay.cone({0, -0.05f, -0.2f}, 0.15f, {0, -0.35f, 0.25f}, 0.12f, 0.08f);
        break;
    }
    }
    return clay.toMesh(0.018f);
}

} // namespace nt::packs::seafaring
