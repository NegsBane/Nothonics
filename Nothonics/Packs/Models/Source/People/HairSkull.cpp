#include "HairSkull.h"

namespace nt::packs::models::hair {

namespace {
#include "HairSkull.inl"
static_assert(kAround == Skull::kAround && kLevels == Skull::kLevels && kMiddle == Skull::kMiddle);

f32 read(const u16 (*rows)[kAround], u32 count, f32 row, f32 around) {
    row = clamp(row, 0.0f, static_cast<f32>(count) - 1.001f);
    f32 a = around * (static_cast<f32>(kAround) / kTwoPi);
    if (a < 0.0f) a += static_cast<f32>(kAround);
    const u32 r = static_cast<u32>(row), c = static_cast<u32>(a) % kAround, d = (c + 1) % kAround;
    const f32 fr = row - static_cast<f32>(r), fa = a - floor(a);
    return lerp(lerp(static_cast<f32>(rows[r][c]), static_cast<f32>(rows[r][d]), fa), lerp(static_cast<f32>(rows[r + 1][c]), static_cast<f32>(rows[r + 1][d]), fa), fr) * 1e-4f;
}
} // namespace

Skull::Skull(bool female) : m_head(female ? kSkullF : kSkullM), m_trunk(female ? kTrunkF : kTrunkM) {}

Vec3 toward(f32 around, f32 up) {
    const f32 level = cos(up);
    return {sin(around) * level, sin(up), -cos(around) * level};
}
f32 aroundOf(Vec3 direction) { return atan2(direction.x, -direction.z); }

f32 Skull::radius(Vec3 direction) const {
    return read(m_head, kUp, (asin(clamp(direction.y, -1.0f, 1.0f)) / kPi + 0.5f) * static_cast<f32>(kUp - 1), aroundOf(direction));
}
Vec3 Skull::on(Vec3 direction, f32 lift) const {
    const Vec3 p = kMiddle + direction * radius(direction);
    return lift == 0.0f ? p : p + normal(direction) * lift;
}
Vec3 Skull::normal(Vec3 direction) const {
    Vec3 aside, beside;
    orthonormalBasis(direction, aside, beside);
    constexpr f32 kStepAside = 0.09f;
    const auto at = [&](Vec3 d) { return d = normalize(d), d * radius(d); };
    return normalize(cross(at(direction + aside * kStepAside) - at(direction - aside * kStepAside), at(direction + beside * kStepAside) - at(direction - beside * kStepAside)) * sign(dot(cross(aside, beside), direction)));
}

f32 Skull::trunk(f32 around, f32 y) const {
    const f32 row = (y - kLow) / kStep;
    const f32 more = room * smoothstep(1.5f, 1.44f, y);
    if (!m_own) return read(m_trunk, kLevels, row, around) + more;
    const f32 at = clamp(row, 0.0f, static_cast<f32>(kLevels) - 1.001f), a = (around < 0.0f ? around + kTwoPi : around) * (static_cast<f32>(kAround) / kTwoPi);
    const u32 r = static_cast<u32>(at), c = static_cast<u32>(a) % kAround, d = (c + 1) % kAround;
    const f32 fr = at - static_cast<f32>(r), fa = a - floor(a);
    return lerp(lerp(m_columns[r][c], m_columns[r][d], fa), lerp(m_columns[r + 1][c], m_columns[r + 1][d], fa), fr) + more;
}

void Skull::begin() {
    m_own = true;
    // (From the chin up it is the head that one meets, whoever it is)
    for (u32 r = 0; r < kLevels; ++r) {
        for (u32 c = 0; c < kAround; ++c) m_columns[r][c] = kLow + kStep * static_cast<f32>(r) > 1.555f ? static_cast<f32>(m_trunk[r][c]) * 1e-4f : 0.0f;
    }
}
void Skull::add(Vec3 p) {
    const f32 row = (p.y - kLow) / kStep, z = p.z - kAxisZ, far = sqrt(p.x * p.x + z * z);
    if (row < -0.5f || row > static_cast<f32>(kLevels) - 0.5f || far > 0.30f) return;
    f32 a = atan2(p.x, -z) * (static_cast<f32>(kAround) / kTwoPi) + 0.5f;
    if (a < 0.0f) a += static_cast<f32>(kAround);
    f32& most = m_columns[min(static_cast<u32>(row + 0.5f), kLevels - 1)][static_cast<u32>(a) % kAround];
    most = max(most, far);
}
void Skull::end() {
    for (u32 r = 0; r < kLevels; ++r) {
        f32 had[kAround];
        bool any = false;
        for (u32 c = 0; c < kAround; ++c) had[c] = m_columns[r][c], any |= had[c] > 0.0f;
        for (u32 c = 0; c < kAround; ++c) {
            if (had[c] > 0.0f) continue;
            if (!any) { // nothing is there: what the rows beside it say
                m_columns[r][c] = r ? m_columns[r - 1][c] : static_cast<f32>(m_trunk[r][c]) * 1e-4f;
                continue;
            }
            u32 left = 1, right = 1;
            while (had[(c + kAround - left) % kAround] <= 0.0f) ++left;
            while (had[(c + right) % kAround] <= 0.0f) ++right;
            m_columns[r][c] = (had[(c + kAround - left) % kAround] * static_cast<f32>(right) + had[(c + right) % kAround] * static_cast<f32>(left)) / static_cast<f32>(left + right);
        }
    }
    // Folds and buckles are no hills for hair
    for (u32 r = 0; r < kLevels; ++r) {
        f32 had[kAround];
        for (u32 c = 0; c < kAround; ++c) had[c] = m_columns[r][c];
        for (u32 c = 0; c < kAround; ++c) m_columns[r][c] = max(0.5f * had[c] + 0.25f * (had[(c + 1) % kAround] + had[(c + kAround - 1) % kAround]), had[c] - 0.002f);
    }
    m_shoulder = kLow + kStep * static_cast<f32>(kLevels - 1);
    for (u32 r = kLevels; r-- > 0;) {
        m_shoulder = kLow + kStep * static_cast<f32>(r);
        if (min(m_columns[r][kAround / 4], m_columns[r][kAround * 3 / 4]) > 0.125f) break;
    }
}

f32 Skull::away(Vec3 p) const {
    // From above the head is a ball, and from the chin down everything is a column
    constexpr f32 kColumn = 1.59f, kBall = 1.65f;
    f32 ball = 0.0f, column = 0.0f;
    if (p.y > kColumn) {
        const Vec3 from = p - kMiddle;
        const f32 r = length(from);
        ball = r < 1e-4f ? -0.1f : r - radius(from / r);
        if (p.y >= kBall) return ball;
    }
    const f32 z = p.z - kAxisZ;
    column = sqrt(p.x * p.x + z * z) - trunk(atan2(p.x, -z), p.y);
    return lerp(column, ball, smoothstep(kColumn, kBall, p.y));
}

Near Skull::near(Vec3 p) const {
    constexpr f32 e = 0.007f;
    const f32 a = away({p.x + e, p.y - e, p.z - e}), b = away({p.x - e, p.y - e, p.z + e}), c = away({p.x - e, p.y + e, p.z - e}), d = away({p.x + e, p.y + e, p.z + e});
    const Vec3 slope = Vec3{a - b - c + d, c + d - a - b, b + d - a - c} * (0.25f / e);
    const f32 steep = length(slope);
    return {away(p) / max(steep, 1.0f), steep > 1e-4f ? slope / steep : Vec3{0, 1, 0}};
}

} // namespace nt::packs::models::hair
