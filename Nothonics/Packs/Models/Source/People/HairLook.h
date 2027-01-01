#pragma once

#include "HairWeaver.h"

// What the traits say about hair, put together for the weaver: the style with everything that is added to it, how it is changed,
// what color each place of it has and where it swings.
namespace nt::packs::models::hair {

struct Colors {
    Vec3 primary, second, light, dark, root, tip, grayed, skin; // linear
    f32 share = 0.0f, lights = 0.0f, darks = 0.0f, gradient = 0.0f, gray = 0.0f;
    enum class Second : u8 { Tips, Streaks, Half, Under, Front } second_ = Second::Tips;
    f32 bright = 1.0f, vivid = 1.0f;
    f32 scalp = 0.0f; // how much of the skin shows on the scalp

    void hair(const custom::Traits& traits);
    void beard(const custom::Traits& traits);
    Vec3 at(const Shade& shade) const;

private:
    Vec3 finished(Vec3 color, f32 gray, f32 chance) const;
};

struct Styled {
    Style style;
    Wish wish;
    bool any = false;
};
// worn: bits of the hat; under: where it ends, meters above the ground
Styled styled(const custom::Traits& traits, bool female, f32 detail, u32 worn, f32 under);
// Beard, mustache and goatee together
Styled bearded(const custom::Traits& traits, f32 detail);
// Where they hang on joints of their own: a few for both
void swingsOf(const custom::Traits& traits, const Styled& hair, const Styled& beard, const Skull& skull, const Hairline& line, Array<Swing>& swings);

// HairFit.cpp: points that were made around one jaw, moved to another. `from` and `to`: the same places of the right half of both
void fit(Span<const Vec3> from, Span<const Vec3> to, Span<Vec3> points);
void fitJaw(const Making& making, Span<Vec3> points);

} // namespace nt::packs::models::hair
