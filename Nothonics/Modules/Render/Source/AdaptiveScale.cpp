#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/AdaptiveScale.h>

namespace nt::render {
namespace {

constexpr u32 kFrames = 45;     // for an average
constexpr u32 kSettling = 10;   // after a change
constexpr f32 kPause = 0.25f;   // seconds: not a frame, but something that stopped the program
constexpr f32 kMostPatience = 240.0f;

} // namespace

void AdaptiveScale::change(f32 to) { m_scale = clamp(to, m_desc.least, m_desc.most), m_skip = kSettling, m_sum = 0.0f, m_frames = 0, m_calm = 0.0f; }

void AdaptiveScale::setMost(f32 most) {
    AdaptiveScaleDesc desc = m_desc;
    desc.most = max(most, desc.least);
    *this = AdaptiveScale(desc);
}

f32 AdaptiveScale::update(f32 seconds, bool counts) {
    if (!counts || seconds > kPause) {
        m_sum = 0.0f, m_frames = 0;
        return m_scale;
    }
    m_rest = max(m_rest - seconds, 0.0f);
    if (m_skip > 0) return --m_skip, m_scale;
    m_sum += seconds;
    if (++m_frames < kFrames) return m_scale;
    const f32 average = m_sum / static_cast<f32>(m_frames), time = m_sum;
    m_sum = 0.0f, m_frames = 0;

    // Did the steps down help? One alone says little: with vertical sync, frames take two or three beats of the screen.
    if (m_before > 0.0f && (m_steps >= 3 || m_scale <= m_desc.least + 0.001f || average <= m_desc.slow)) {
        const bool helped = average < m_before * 0.94f;
        m_before = 0.0f, m_steps = 0;
        if (!helped) {
            m_rest = m_doubt, m_doubt = min(m_doubt * 4.0f, 3600.0f);
            change(m_from);
            return m_scale;
        }
    }
    if (average > m_desc.slow) {
        if (m_tried) m_patience = min(m_patience * 2.0f, kMostPatience); // that was too much
        m_tried = false;
        if (m_scale <= m_desc.least + 0.001f || m_rest > 0.0f) return m_scale;
        if (m_before <= 0.0f) m_before = average, m_from = m_scale;
        ++m_steps;
        // Far too slow: in larger steps
        change(m_scale - m_desc.step * (average > m_desc.slow * 1.5f ? 2.0f : 1.0f));
    } else if (average < m_desc.good && m_scale < m_desc.most) {
        if ((m_calm += time) < m_patience) return m_scale;
        m_tried = true;
        change(m_scale + m_desc.step);
    } else m_calm = 0.0f;
    return m_scale;
}

} // namespace nt::render
