#include "HairLook.h"

namespace nt::packs::models::hair {

namespace {
const JsonValue& written(const custom::Traits& traits, const char* feature) {
    const custom::Option* const option = traits.feature(feature).option(Name(traits.choice(feature)));
    return option && option->data ? (*option->data)["hair"] : JsonValue::null();
}
Vec3 linear(u32 color) { return colorFromHex(color).rgb(); }
f32 stretched(f32 share, f32 least, f32 most) { return share < 0.0f ? lerp(1.0f, least, -share) : lerp(1.0f, most, share); }
} // namespace

// --- Colors -----------------------------------------------------------------------------------------------------------------

void Colors::hair(const custom::Traits& traits) {
    primary = linear(traits.color("hair.color")), second = linear(traits.color("hair.color2")), light = linear(traits.color("hair.highlightColor")), dark = linear(traits.color("hair.lowlightColor"));
    root = linear(traits.color("hair.rootColor")), tip = linear(traits.color("hair.tipColor")), skin = linear(traits.isSpecies("cinderscale") ? traits.color("skin.scaleColor") : traits.color("skin.tone"));
    share = traits.on("hair.twoColors") ? traits.number("hair.color2Share") : 0.0f;
    const StringView way = traits.choice("hair.color2Way");
    second_ = way == "streaks" ? Second::Streaks : way == "half" ? Second::Half : way == "under" ? Second::Under : way == "front" ? Second::Front : Second::Tips;
    lights = traits.number("hair.highlights"), darks = traits.number("hair.lowlights"), gradient = traits.number("hair.gradient");
    bright = pow(2.0f, traits.number("hair.intensity") * 0.9f), vivid = 1.0f + traits.number("hair.saturation") * (traits.number("hair.saturation") > 0.0f ? 0.8f : 1.0f);
    gray = max(traits.number("hair.gray"), smoothstep(0.30f, 0.95f, traits.aged()));
    grayed = Vec3{0.52f, 0.52f, 0.53f};
}

void Colors::beard(const custom::Traits& traits) {
    hair(traits);
    if (traits.on("hair.beardOwnColor")) primary = linear(traits.color("hair.beardColor"));
    share = darks = gradient = 0.0f;
    lights = traits.number("hair.beardHighlights"), light = linear(traits.color("hair.beardHighlightColor"));
    gray = min(gray * 1.15f, 1.0f); // beards turn gray first
}

Vec3 Colors::finished(Vec3 color, f32 much, f32 chance) const {
    color = lerp(color, grayed * (0.86f + 0.28f * chance), much);
    color = max(lerp(Vec3{luminance(color)}, color, vivid), Vec3{0.0f}) * bright;
    return min(color, Vec3{0.92f});
}

Vec3 Colors::at(const Shade& s) const {
    const auto roll = [&](f32 by) { return modulo(s.chance * by + s.chance * 0.37f + 0.13f, 1.0f); };
    Vec3 color = primary;
    if (gradient > 0.0f) color = lerp(color, lerp(root, tip, smoothstep(0.08f, 0.92f, s.along)), gradient);
    if (share > 0.0f) {
        const f32 side = sin(s.around);
        f32 much = 0.0f;
        switch (second_) {
            case Second::Tips: much = smoothstep(-0.10f, 0.10f, s.along - (1.0f - share) + (s.chance - 0.5f) * 0.12f); break;
            case Second::Streaks: much = !s.scalp && roll(31.7f) < share * 0.75f ? smoothstep(0.0f, 0.12f, s.along) * (1.0f - 0.45f * s.beside) : 0.0f; break;
            case Second::Half: much = side > 1.0f - 2.0f * share ? 1.0f : 0.0f; break;
            case Second::Under: much = s.up < share * 0.9f && abs(s.around) > 0.9f ? 1.0f : 0.0f; break;
            case Second::Front: much = abs(s.around) < 0.35f + share * 1.4f && !s.scalp ? smoothstep(0.0f, 0.1f, s.along) : 0.0f; break;
        }
        color = lerp(color, second, much);
    }
    if (!s.scalp) {
        // Only the middle of a lock: whole ones would be stripes
        const f32 thin = 1.0f - 0.85f * s.beside;
        if (lights > 0.0f && roll(17.3f) < 0.25f + lights * 0.5f) color = lerp(color, light, min(lights * 1.2f, 1.0f) * thin * (0.30f + 0.70f * smoothstep(0.02f, 0.4f, s.along)));
        if (darks > 0.0f && roll(23.9f) > 0.75f - darks * 0.5f) color = lerp(color, dark, min(darks * 1.2f, 1.0f) * thin);
        color = color * (0.90f + 0.20f * s.chance); // no two locks are the same
    }
    // Gray comes at the temples first, and lock by lock
    const f32 temples = smoothstep(1.7f, 0.9f, abs(s.around)) * smoothstep(0.35f, 0.9f, abs(s.around)) * 0.35f * gray * (1.0f - gray) * 4.0f;
    const f32 much = saturate((gray + temples - (s.scalp ? 0.5f : roll(11.1f)) * 0.8f) * 3.0f) * 0.75f * (1.0f - (1.0f - gray) * 0.7f * s.beside) + gray * 0.25f;
    color = finished(color, saturate(much), s.chance);
    if (!s.scalp) return color;
    // Under black hair no light skin may shine between the locks
    const f32 bare = scalp > 0.2f ? scalp : min(scalp, dot(color, Vec3{0.2126f, 0.7152f, 0.0722f}) * 0.5f);
    return s.along < 0.05f ? color * 0.8f : lerp(color, skin * 0.75f, bare);
}

// Nobody's hair is all in its place: short fine hairs along the hairline, a few strands that fall by the face, and some that stand off
// everywhere. They go where the style goes
static void loosen(Style& style, u32 seed) {
    const Piece* tied = nullptr;
    const Piece* first = nullptr;
    f32 bottom = 0.0f, longest = 0.0f;
    bool bound = false, stands = false;
    for (const Piece& piece : style.pieces) {
        if (piece.gathered && !tied) tied = &piece;
        if (!first && piece.what == Piece::What::Locks && piece.from < 30.0f) first = &piece;
        if (piece.bottom > 0.0f && piece.bottom < 1.66f) bottom = piece.bottom; // (bangs are not long hair)
        bound |= piece.what == Piece::What::Rows || piece.rope;
        stands |= piece.what == Piece::What::Locks && (piece.up > 0.4f || piece.spike > 0.0f);
        if (piece.what != Piece::What::Tail && piece.what != Piece::What::Braid) longest = max(longest, max(piece.length[0], piece.length[1]));
    }
    const bool shaved = style.shorn > 0.0f; // nothing comes loose from where there is none
    const auto many = [&](f32 count) { return static_cast<u32>(count * style.wisps + 0.5f); };
    Array<Piece> more;
    const auto loose = [&](f32 from, f32 to, f32 count, f32 row, f32 length, f32 wide, f32 lift) -> Piece& {
        Piece& one = more.emplace();
        if (first) one.back = first->back, one.down = first->down, one.up = first->up * 0.4f, one.out = first->out, one.side = first->side, one.part = first->part;
        else if (bottom > 0.0f) one.part = 1.4f, one.back = 0.5f, one.down = 0.5f;
        else one.back = 1.0f, one.down = 0.2f;
        one.loose = true, one.from = from, one.to = to, one.rowCount = 1, one.rows[0] = row, one.count = many(count), one.length[0] = one.length[1] = length, one.width[0] = one.width[1] = wide, one.lift[0] = one.lift[1] = lift;
        one.root = 1.0f, one.tip = 0.8f, one.uneven = 0.45f, one.mess = 0.35f, one.over = true, one.wave = 0.003f, one.waves = 12.0f;
        return one;
    };
    const auto after = [&](Piece& one, f32 reach) {
        if (tied) one.gathered = true, one.to_ = tied->to_, one.twin = tied->twin, one.reach = reach, one.mess = 0.0f, one.wave = 0.0f;
    };
    // (The hairline itself is painted, HairPaint.cpp: fine hairs there looked like a comb from near)
    if (!shaved && tied) { // (beside open hair they would come out from under it halfway down)
        // Beside the face: from the temples down the cheeks, more on one side
        const i32 side = mixLuck(seed, 71) % 2 ? 1 : -1;
        for (u32 i = 0; i < 2; ++i) {
            Piece& one = loose(46.0f, 72.0f, i ? 2.0f : 4.0f, 0.09f, tied ? i ? 0.13f : 0.20f : min(0.24f, 1.70f - bottom), 0.016f, 0.008f);
            one.part = 0.5f, one.back = -0.05f, one.down = 1.0f, one.out = 0.35f, one.up = 0.0f, one.side = 0.0f, one.fall = 1.0f, one.wave = 0.008f, one.waves = 7.0f, one.mess = 0.2f, one.guard = 36.0f, one.over = false;
            one.uneven = 0.6f, one.mess = 0.3f;
            if (i) one.only = side;
            if (i && tied) one.curl = 0.0055f, one.turns = 9.0f; // and on one side it curls
        }
        // (From the side of the forehead: it falls beside the eye, not across it)
        Piece& brow = loose(26.0f, 50.0f, 3.0f, 0.12f, 0.15f, 0.014f, 0.012f);
        brow.part = 1.0f, brow.back = -0.1f, brow.down = 0.55f, brow.out = 0.45f, brow.fall = 0.7f, brow.wave = 0.006f, brow.waves = 7.0f, brow.only = side, brow.up = 0.0f;
    }
    if (tied && !shaved) loose(125.0f, 180.0f, 14.0f, 0.02f, 0.06f, 0.014f, 0.006f).down = 1.0f;
    // Over all of it
    if (!bound && !shaved && !stands && (longest > 0.05f || bottom > 0.0f || tied)) {
        Piece& top = loose(0.0f, 180.0f, 20.0f, 0.2f, bottom > 0.0f ? 0.2f : tied ? 0.1f : min(longest * 1.15f, 0.12f), 0.022f, bottom > 0.0f ? 0.0125f : 0.014f);
        top.rowCount = 3, top.rows[1] = 0.45f, top.rows[2] = 0.75f, top.puff = 0.005f, top.up = 0.0f, top.fall = bottom > 0.0f ? 0.5f : 0.0f;
        if (bottom > 0.0f) top.part = 0.5f, top.back = 0.2f, top.down = 1.0f, top.bottom = bottom + 0.025f, top.over = false, top.guard = 42.0f; // no strand is longer than the cut
        else if (!tied) top.to = 105.0f, top.count = top.count * 2 / 3; // behind it would lie across the short hair
        after(top, 0.7f);
        if (tied) top.lift[0] = top.lift[1] = 0.0105f;
    }
    for (const Piece& one : more) style.pieces.push(one);
}

// --- The style --------------------------------------------------------------------------------------------------------------

Styled styled(const custom::Traits& traits, bool female, f32 detail, u32 worn, f32 under) {
    Styled out;
    const StringView named = traits.choice("hair.style");
    if (named == "none") return out;
    Style& style = out.style;
    style.read(written(traits, "hair.style"));
    if (style.pieces.empty() && style.shorn <= 0.0f && style.scalp <= 0.0f) return out;
    out.any = true;
    const bool shorn = style.shorn >= 1.0f;
    // Bangs belong to the front whatever the style is; without hair there are none
    if (!shorn && !traits.is("hair.bangs", "none")) {
        Style front;
        front.read(written(traits, "hair.bangs"));
        for (Piece& piece : style.pieces) {
            if (front.clears > 0.2f && piece.what == Piece::What::Locks && piece.from > 50.0f && piece.from < 72.0f) piece.from = 44.0f; // the temples would be bare
            if (piece.what == Piece::What::Part && piece.rowCount) piece.rows[0] = min(max(piece.rows[0], front.clears), piece.rows[piece.rowCount - 1]);
        }
        for (Piece& piece : front.pieces) style.pieces.push(piece);
    }
    if (!shorn && traits.is("hair.sideburns", "locks")) {
        Piece one;
        one.from = 60.0f, one.to = 76.0f, one.rowCount = 1, one.rows[0] = 0.02f, one.count = 4, one.length[0] = one.length[1] = female ? 0.21f : 0.13f, one.width[0] = one.width[1] = 0.011f;
        one.lift[0] = one.lift[1] = 0.007f, one.down = 1.0f, one.out = 0.12f, one.fall = 1.0f, one.wave = 0.004f, one.tip = 0.05f, one.uneven = 0.2f, one.over = true;
        style.pieces.push(one);
    }

    if (!shorn && (traits.is("hair.sideburns", "long") || traits.is("hair.sideburns", "pointed"))) {
        Piece one;
        one.from = 66.0f, one.to = 84.0f, one.rows[0] = 0.04f, one.rows[1] = 0.12f, one.rows[2] = 0.2f, one.count = 12, one.length[0] = 0.02f, one.length[1] = 0.03f, one.width[0] = one.width[1] = 0.013f;
        one.lift[0] = one.lift[1] = 0.0045f, one.down = 1.0f, one.tip = 0.2f, one.uneven = 0.2f, one.mess = 0.15f, one.over = true;
        style.pieces.push(one);
    }

    const StringView parting = traits.choice("hair.parting");
    if (parting == "left") style.parting = -0.030f, style.parted = true;
    else if (parting == "right") style.parting = 0.030f, style.parted = true;
    else if (parting == "middle") style.parting = 0.0f, style.parted = true;
    else if (parting == "zigzag") style.parted = true, out.wish.zigzag = true;
    else if (parting == "none") {
        style.parted = false;
        for (Piece& piece : style.pieces) {
            if (piece.part <= 0.0f) continue;
            if (piece.what == Piece::What::Locks && piece.from > 50.0f && piece.from < 72.0f) piece.from = 30.0f; // nothing falls there from the parting
            if (piece.what == Piece::What::Part) piece.down *= 0.2f;
            piece.back += piece.part * 0.9f, piece.part *= 0.2f;
        }
    }

    if (!shorn && style.wisps > 0.0f) loosen(style, traits.seed());

    Wish& wish = out.wish;
    const StringView texture = traits.choice("hair.texture");
    const f32 length = traits.share("hair.length"), volume = traits.share("hair.volume"), density = traits.share("hair.density"), thick = traits.number("hair.thickness");
    wish.length = stretched(length, 0.45f, 1.75f), wish.volume = stretched(volume, 0.45f, 2.0f);
    wish.width = stretched(thick, 0.72f, 1.3f), wish.count = stretched(density, 0.5f, 1.35f) * stretched(-thick, 0.82f, 1.25f);
    if (texture == "frizzy") wish.volume *= 1.35f;
    else if (texture == "mane") wish.volume *= 1.4f, wish.length *= 1.1f, wish.width *= 1.15f;
    else if (texture == "fine" || texture == "silky") wish.volume *= 0.9f;
    else if (texture == "coarse" || texture == "wiry") wish.volume *= 1.12f;
    wish.wave = traits.number("hair.wavy"), wish.curl = traits.number("hair.curly"), wish.straight = traits.number("hair.straight");
    if (texture == "frizzy") wish.curl = max(wish.curl, 0.28f), wish.wave = max(wish.wave, 0.35f);
    else if (texture == "wiry") wish.wave = max(wish.wave, 0.25f);
    wish.length *= 1.0f - 0.22f * wish.curl;
    wish.detail = detail;
    if (detail < 0.75f) wish.width *= 1.25f;
    style.cover = saturate(style.cover + max(-density, 0.0f) * 0.42f);
    style.scalp *= lerp(1.0f, stretched(volume, 0.7f, 1.5f), 0.7f);
    if (worn & (HidesHair | FlatHair)) wish.flat = 1.0f;
    if (worn & HidesHair) wish.under = under;
    return out;
}

Styled bearded(const custom::Traits& traits, f32 detail) {
    Styled out;
    Style& style = out.style;
    style.scalp = 0.0f;
    style.read(written(traits, "hair.beard")), style.read(written(traits, "hair.mustache")), style.read(written(traits, "hair.goatee"));
    if (style.pieces.empty()) return out;
    out.any = true;
    Wish& wish = out.wish;
    const f32 thick = traits.number("hair.beardThickness"), dense = traits.number("hair.beardDensity");
    wish.length = stretched(traits.share("hair.beardLength"), 0.45f, 1.7f), wish.volume = stretched(thick, 0.55f, 1.8f), wish.width = stretched(thick, 0.8f, 1.25f);
    wish.count = lerp(0.45f, 1.12f, dense), wish.broad = stretched(traits.share("hair.beardShape"), 0.45f, 1.6f);
    const StringView texture = traits.choice("hair.texture");
    if (texture == "frizzy" || texture == "wiry") wish.wave = 0.3f;
    wish.wave = max(wish.wave, traits.number("hair.wavy") * 0.6f), wish.curl = traits.number("hair.curly") * 0.7f;
    wish.detail = detail;
    return out;
}

void swingsOf(const custom::Traits& traits, const Styled& styled, const Styled& beard, const Skull& skull, const Hairline& line, Array<Swing>& swings) {
    if (!traits.on("hair.physics")) return;
    // Long beards hang from the chin on one chain, whatever they are made of
    f32 low = 0.0f;
    for (const Piece& piece : beard.style.pieces) {
        if (beard.any && piece.what != Piece::What::Patch && piece.what != Piece::What::Mustache) low = max(low, max(piece.length[0], piece.length[1]) * beard.wish.length);
    }
    const bool hangs = low > 0.11f;
    const u32 kMost = hangs ? low > 0.28f && !styled.style.open ? 5 : 6 : 8; // joints of all hair: eight at most
    u32 used = 0;
    if (hangs) {
        const Weaver tool(skull, line, beard.wish, {}, {}, [](const Shade&) { return Vec3{}; }, 0);
        Piece middle;
        middle.chin = true, middle.at = {0.0f, 0.9f}, middle.away = {0.5f, 0.3f}, middle.radius = 0.015f;
        Swing& one = swings.emplace();
        one.open = false, one.beard = true, one.count = low > 0.28f && !styled.style.open ? 3 : 2;
        tool.path(middle, 1.0f, low, {one.at, one.count});
    }
    if (!styled.any) return;
    const Weaver tool(skull, line, styled.wish, {}, {}, [](const Shade&) { return Vec3{}; }, 0);
    f32 longest = 0.0f;
    for (const Piece& piece : styled.style.pieces) {
        if ((piece.what == Piece::What::Tail || piece.what == Piece::What::Braid) && piece.sways) {
            const f32 length = piece.length[0] * styled.wish.length;
            const u32 sides = piece.twin ? 2 : 1, count = min(length > 0.42f ? 4u : length > 0.22f ? 3u : 2u, (kMost - used) / sides);
            if (length < 0.12f || count < 2) continue;
            for (i32 side = piece.twin ? -1 : 1; side <= 1; side += 2) {
                Swing& one = swings.emplace();
                one.open = false, one.count = count, used += count;
                tool.path(piece, static_cast<f32>(side), length, {one.at, count});
            }
        } else if (piece.what == Piece::What::Locks || piece.what == Piece::What::Part) longest = max(longest, piece.bottom > 0.0f ? 0.04f + (1.70f - piece.bottom) * styled.wish.length : max(piece.length[0], piece.length[1]) * styled.wish.length);
    }
    if (!styled.style.open || longest < 0.24f) return;
    // Open hair: a chain down the back and one before each shoulder
    const f32 end = 1.74f - longest; // it grows from somewhere above the ears
    for (u32 i = 0; i < 3; ++i) {
        const f32 around = i == 0 ? kPi : (i == 1 ? -1.0f : 1.0f) * 78.0f * kDegreesToRadians;
        const u32 count = i == 0 ? (longest > 0.45f && kMost - used > 6 ? 3u : 2u) : min(2u, (kMost - used) / (3 - i)); // as many on both sides
        if (count == 0) break;
        Swing& one = swings.emplace();
        one.around = around, one.count = count, used += count;
        for (u32 k = 0; k < count; ++k) {
            Vec3 p{sin(around) * 0.06f, lerp(1.565f, end, static_cast<f32>(k) / static_cast<f32>(count)), 0.02f - cos(around) * 0.06f};
            for (u32 step = 0; step < 4; ++step) {
                const Near near = skull.near(p);
                if (near.away < 0.012f) p += near.normal * (0.012f - near.away);
            }
            one.at[k] = p;
        }
    }
}

} // namespace nt::packs::models::hair
