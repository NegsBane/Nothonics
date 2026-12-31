#include <Nothonics/Characters/Towed.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

Transform Towed::follow(Vec3 hitch, Vec3 ahead, FunctionRef<Vec3(Vec3)> ground) {
    ahead.y = 0.0f;
    ahead = length(ahead) > 0.01f ? normalize(ahead) : Vec3{0, 0, 1};
    Vec3 way{hitch.x - m_middle.x, 0, hitch.z - m_middle.z};
    // New, or far away at once: right behind
    if (!m_known || length(way) > 4.0f * reach + 4.0f) m_middle = hitch - ahead * reach, way = ahead * reach, m_known = true;
    way = length(way) > 0.05f ? normalize(way) : ahead;
    const Vec3 before = m_middle, to = hitch - way * reach;
    m_rolled += dot(Vec3{to.x - before.x, 0, to.z - before.z}, way);
    const Vec3 front = ground(to + way * half), back = ground(to - way * half);
    m_middle = Vec3{to.x, (front.y + back.y) * 0.5f, to.z};
    const Vec3 along = normalize(front - back);
    return Transform{m_middle, Quat::fromAxisAngle({0, 1, 0}, atan2(way.x, way.z)) * Quat::fromAxisAngle({1, 0, 0}, -asin(clamp(along.y, -0.7f, 0.7f))), Vec3{1.0f}};
}

} // namespace nt::characters
