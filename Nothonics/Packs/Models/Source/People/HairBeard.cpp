#include "HairWeaver.h"

// Beards and mustaches: locks that grow from the jaw, the chin and the upper lip. The places are those of the face that all heads are
// modeled around; what a jaw looks like in the end the beard learns with the rest of the face (face::apply).
namespace nt::packs::models::hair {

namespace {
constexpr f32 kDegrees = kDegreesToRadians;
constexpr f32 kMouth = 1.6275f; // how high the lips meet

f32 along(const Vec2 (&line)[7], f32 x) {
    for (u32 i = 0; i + 1 < 7; ++i) {
        if (x < line[i + 1].x) return lerp(line[i].y, line[i + 1].y, saturate((x - line[i].x) / (line[i + 1].x - line[i].x)));
    }
    return line[6].y;
}
} // namespace

Vec3 Weaver::jaw(f32 around, f32 down) const {
    // By degrees from the middle: from below the lip up beside the mouth to the cheek and to the ear, and below the jaw
    static constexpr Vec2 kUpper[7] = {{0, 1.6125f}, {8, 1.6125f}, {16, 1.6300f}, {32, 1.6345f}, {50, 1.6420f}, {66, 1.6570f}, {78, 1.6800f}};
    static constexpr Vec2 kLower[7] = {{0, 1.5800f}, {10, 1.5800f}, {22, 1.5815f}, {36, 1.5850f}, {52, 1.5930f}, {66, 1.6050f}, {78, 1.6250f}};
    const f32 a = abs(around) / kDegrees, y = lerp(along(kUpper, a), along(kLower, a), down);
    f32 low = -1.45f, high = 0.4f;
    for (u32 i = 0; i < 16; ++i) {
        const f32 mid = 0.5f * (low + high);
        const Vec3 d = toward(around, mid);
        (Skull::kMiddle.y + d.y * m_skull.radius(d) < y ? low : high) = mid;
    }
    return toward(around, 0.5f * (low + high));
}

// Short hair, or its shadow, close to the skin
void Weaver::patch(const Piece& piece) {
    if (piece.shorn) return; // stubble is painted (HairPaint.cpp)
    const u32 columns = m_wish.detail > 0.74f ? 14 : 7, rows = 6;
    Lock none;
    const f32 upper = piece.rows[0], lower = piece.rows[max(piece.rowCount, 1u) - 1];
    for (i32 side = -1; side <= 1; side += 2) {
        for (u32 i = 0; i < columns; ++i) {
            u32 before = 0;
            for (u32 j = 0; j <= rows; ++j) {
                const f32 t = static_cast<f32>(j) / static_cast<f32>(rows);
                u32 at = 0;
                for (u32 k = 0; k < 2; ++k) {
                    const f32 place = static_cast<f32>(i + k) / static_cast<f32>(columns), a = lerp(piece.from, piece.to, place) * static_cast<f32>(side);
                    const Vec3 d = jaw(a * kDegrees, lerp(upper, lower, t)), n = m_skull.normal(d);
                    // (Both ends of a column are borders)
                    const f32 inside = t < 0.5f ? t : (1.0f - t) * 1.4f;
                    const Vec3 color = m_color({0.05f, 0.5f, a * kDegrees, 0.0f, true});
                    const u32 one = vertex(hair, m_skull.on(d, 0.0014f + piece.lift[0] * 0.4f * min(inside * 6.0f, 1.0f)), n, normalize(Vec3{0, -1, 0} - n * -n.y), {static_cast<f32>(64 + i) + (k ? 0.998f : 0.002f), 1.0f + clamp(inside * 1.6f, 0.002f, 0.998f)}, color, none);
                    if (!k) at = one;
                }
                if (j) {
                    if (side > 0) hair.indices.pushAll(before, before + 1, at), hair.indices.pushAll(before + 1, at + 1, at);
                    else hair.indices.pushAll(before, at, before + 1), hair.indices.pushAll(before + 1, at, at + 1);
                }
                before = at;
            }
        }
    }
}

void Weaver::beard(const Piece& piece) {
    const f32 crowd = m_wish.detail > 0.74f ? 1.0f : 0.5f;
    const u32 count = max(static_cast<u32>(static_cast<f32>(piece.count) * m_wish.count * crowd + 0.5f), 2u);
    for (u32 r = 0; r < piece.rowCount; ++r) {
        const f32 row = piece.rowCount > 1 ? static_cast<f32>(r) / static_cast<f32>(piece.rowCount - 1) : 0.0f;
        for (u32 i = 0; i < count; ++i) {
            const f32 place = (static_cast<f32>(i) + 0.5f + chance(-0.25f, 0.25f) + 0.5f * static_cast<f32>(r % 2)) / static_cast<f32>(count);
            // On both sides, unless it begins in the middle
            const f32 degrees = piece.from <= 0.0f ? lerp(-piece.to, piece.to, min(place, 1.0f)) : (place < 0.5f ? -lerp(piece.from, piece.to, place * 2.0f) : lerp(piece.from, piece.to, min(place * 2.0f - 1.0f, 1.0f)));
            const f32 aside = saturate(abs(degrees) / 76.0f);
            const Vec3 direction = jaw(degrees * kDegrees, saturate(piece.rows[r] + chance(-0.05f, 0.05f)));
            // Longest at the chin
            const f32 length = lerp(piece.length[0], piece.length[1], smoothstep(0.05f, 0.8f, aside)) * m_wish.length * (1.0f + piece.uneven * chance(-1.0f, 1.0f));
            const f32 lift = lerp(piece.lift[0], piece.lift[1], 1.0f - row) * m_wish.volume;
            Lock lock;
            lock.chance = chance(), lock.around = degrees * kDegrees, lock.up = row, lock.deep = piece.deep, lock.loose = piece.loose;
            lock.width = lerp(piece.width[0], piece.width[1], aside) * chance(0.75f, 1.25f), lock.root = piece.root, lock.tip = piece.tip;
            for (u32 s = 0; s < m_swings.size(); ++s) {
                if (m_swings[s].beard && length > 0.09f && aside < 0.6f) lock.swing = static_cast<i32>(s);
            }
            const u32 points = max(pointsFor(piece, length), 5u);
            constexpr u32 kSteps = 20;
            const f32 step = length / static_cast<f32>(kSteps - 1);
            Vec3 p = m_skull.on(direction, 0.0026f), v{};
            const f32 toSide = degrees < 0.0f ? -1.0f : 1.0f, x = p.x, turn = piece.mess * chance(-1.0f, 1.0f);
            lock.p[0] = p, lock.count = kSteps;
            for (u32 k = 1; k < kSteps; ++k) {
                const f32 t = static_cast<f32>(k) / static_cast<f32>(kSteps - 1), hangs = smoothstep(0.0f, 0.045f, static_cast<f32>(k) * step);
                const Vec3 out = m_skull.near(p).normal;
                // From the skin forward and down; then its own shape: to a point, or to two
                const f32 end = piece.fork > 0.0f ? toSide * piece.fork : x * (1.0f - piece.narrow) * m_wish.broad;
                Vec3 wanted = out * lerp(0.75f * square(saturate(length / 0.05f)) + piece.out, 0.0f, hangs) + Vec3{0, -piece.down - 0.4f, 0} + Vec3{turn, 0, 0} + Vec3{0, 0, -0.25f * (1.0f - hangs)};
                // Along the jaw to the chin, and under it to both sides
                wanted.x += toSide * (0.22f * smoothstep(0.7f, 1.0f, piece.rows[r]) * (1.0f - aside) - 0.75f * smoothstep(0.2f, 0.75f, aside)) * (1.0f - 0.7f * t), wanted.z -= 0.55f * smoothstep(0.35f, 0.9f, aside) * (1.0f - t);
                if (length > 0.03f) wanted.x += (end - p.x) / length * (piece.fork > 0.0f ? 3.5f : 1.6f) * t + (m_wish.broad - 1.0f) * toSide * aside * 0.8f;
                wanted = normalize(wanted);
                v = k == 1 ? wanted : normalize(v * 0.6f + wanted * 0.4f);
                p += v * step;
                const Near near = m_skull.near(p);
                const f32 off = lift * smoothstep(0.0f, 0.35f, t) + 0.0030f + (length < 0.035f ? 0.0045f * smoothstep(0.45f, 0.1f, aside) : 0.0f) + 0.010f * smoothstep(1.50f, 1.25f, p.y); // farther from the folds over a belly
                if (near.away < off) p += near.normal * (off - near.away);
                else if (length < 0.035f && near.away > off + 0.004f) p -= near.normal * ((near.away - off - 0.004f) * 0.6f); // a short one lies close, but chins differ
                lock.p[k] = p;
            }
            finish(lock, points, 0.0036f, false);
            // The flat side looks away from the head, not down as the skin below the chin does
            for (u32 k = 0; k < lock.count; ++k) lock.n[k] = normalize(lock.n[k] * 0.5f + normalize(Vec3{lock.p[k].x * 1.1f, 0.015f, lock.p[k].z - 0.02f}) * smoothstep(0.0f, 0.4f, static_cast<f32>(k) / static_cast<f32>(lock.count - 1)));
            wind(piece, lock, length);
            ribbon(lock);
        }
    }
}

void Weaver::mustache(const Piece& piece) {
    const f32 crowd = m_wish.detail > 0.74f ? 1.0f : 0.6f;
    const u32 count = max(static_cast<u32>(static_cast<f32>(piece.count) * m_wish.count * crowd + 0.5f), 3u);
    for (i32 side = -1; side <= 1; side += 2) {
        const f32 s = static_cast<f32>(side);
        for (u32 r = 0; r < piece.rowCount; ++r) {
            for (u32 i = 0; i < count; ++i) {
                // `from` and `to`: millimeters from the middle; rows: 0 at the lip, 1 below the nose
                const f32 place = (static_cast<f32>(i) + 0.5f + chance(-0.25f, 0.25f)) / static_cast<f32>(count), x = lerp(piece.from, piece.to, place) * 0.001f;
                const f32 y = kMouth + lerp(0.0095f, 0.0205f, piece.rows[r]) - 0.0045f * place;
                Vec3 p{x * s, y, -0.16f};
                for (u32 k = 0; k < 12; ++k) p.z += clamp(m_skull.away(p), -0.01f, 0.02f);
                const f32 length = lerp(piece.length[0], piece.length[1], place) * m_wish.length * (1.0f + piece.uneven * chance(-1.0f, 1.0f)), lift = lerp(piece.lift[0], piece.lift[1], piece.rows[r]) * m_wish.volume;
                Lock lock;
                lock.chance = chance(), lock.around = s * 0.2f, lock.up = 0.0f, lock.deep = 0, lock.width = lerp(piece.width[0], piece.width[1], place) * chance(0.85f, 1.15f), lock.root = piece.root, lock.tip = piece.tip;
                constexpr u32 kSteps = 18;
                const f32 step = length / static_cast<f32>(kSteps - 1), turn = piece.mess * chance(-1.0f, 1.0f);
                Vec3 v{};
                lock.p[0] = p, lock.count = kSteps;
                for (u32 k = 1; k < kSteps; ++k) {
                    const f32 t = static_cast<f32>(k) / static_cast<f32>(kSteps - 1);
                    Vec3 wanted{s * (piece.side + 0.35f * place) * m_wish.broad, -piece.down * lerp(0.5f, 1.0f, t) + piece.rise * smoothstep(0.15f, 0.75f, t) * 2.2f + turn, -0.35f * (1.0f - t) - piece.out};
                    if (piece.rise > 0.0f && t > 0.75f) wanted.x -= s * piece.rise * 1.3f; // the ends curl back in
                    wanted = normalize(wanted);
                    v = k == 1 ? wanted : normalize(v * 0.65f + wanted * 0.35f);
                    p += v * step;
                    const Near near = m_skull.near(p);
                    const f32 off = lift * smoothstep(0.0f, 0.3f, t) + 0.0012f;
                    if (near.away < off) p += near.normal * (off - near.away);
                    else if (piece.rise <= 0.0f && near.away > off) p -= near.normal * ((near.away - off) * 0.5f);
                    lock.p[k] = p;
                }
                finish(lock, max(pointsFor(piece, length), 5u), 0.0012f, false);
                for (u32 k = 0; k < lock.count; ++k) lock.n[k] = normalize(lock.n[k] + Vec3{0, 0.25f, -0.8f});
                wind(piece, lock, length);
                ribbon(lock);
            }
        }
    }
}

} // namespace nt::packs::models::hair
