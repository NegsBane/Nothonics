#include "HairLook.h"

// All heads share one skull, but not one jaw: a beard is modeled around that of a human and is then drawn to the chin, the corners of the
// jaw and the lips of the head that somebody has (Head.h). What sliders do to a face comes after that, in face::apply.
#include "Head.h"

namespace nt::packs::models::hair {

void fit(Span<const Vec3> from, Span<const Vec3> to, Span<Vec3> points) {
    for (Vec3& p : points) {
        Vec3 sum{};
        f32 weights = 0.25f; // far from all of them nothing moves
        for (u32 i = 0; i < from.size(); ++i) {
            for (f32 side = -1.0f; side < 2.0f; side += 2.0f) {
                const Vec3 other{from[i].x * side, from[i].y, from[i].z}, d = p - other;
                const f32 w = exp(-lengthSquared(d) / (0.032f * 0.032f));
                sum += Vec3{(to[i].x - from[i].x) * side, to[i].y - from[i].y, to[i].z - from[i].z} * w, weights += w;
            }
        }
        p += sum / weights;
    }
}

void fitJaw(const Making& making, Span<Vec3> points) {
    // Of the heads that Skull has its numbers from: chin, below it, corner of the jaw, cheek, middle and corner of the mouth, below the nose
    static constexpr Vec3 kMan[] = {{0, 1.594f, -0.105f}, {0, 1.576f, -0.062f}, {0.077f, 1.618f, 0.000f}, {0.042f, 1.638f, -0.096f}, {0, 1.6261f, -0.1113f}, {0.0284f, 1.6259f, -0.1016f}, {0, 1.649f, -0.118f}};
    static constexpr Vec3 kWoman[] = {{0, 1.596f, -0.102f}, {0, 1.576f, -0.062f}, {0.070f, 1.624f, 0.002f}, {0.039f, 1.638f, -0.098f}, {0, 1.6275f, -0.1119f}, {0.0261f, 1.6274f, -0.1024f}, {0, 1.651f, -0.116f}};
    const face::Face face = face::faceOf(making.traits);
    const Vec3 own[] = {face.chin, face.chinLow, face.jaw, face.cheek, face.lips[0], face.lips[6], face.noseBase};
    if (face.snout < 0.5f) fit(making.traits.female() ? Span<const Vec3>(kWoman) : Span<const Vec3>(kMan), own, points);
}

} // namespace nt::packs::models::hair
