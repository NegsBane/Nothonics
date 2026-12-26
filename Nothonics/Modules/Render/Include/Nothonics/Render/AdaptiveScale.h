#pragma once

#include <Nothonics/Core/Types.h>

namespace nt::render {

struct AdaptiveScaleDesc {
    f32 slow = 1.0f / 50.0f;  // seconds for a frame, on average: more are too many
    f32 good = 1.0f / 57.0f;  // as fast as many screens can show, or faster: maybe there is room for more
    f32 least = 0.5f, most = 1.0f, step = 0.1f;
};

// Finds the RendererSettings::renderScale that a computer can keep up with, by the time that frames take:
//
//   renderer.settings.renderScale = scale.update(deltaSeconds);
//
// Where fewer pixels do not help, because something else takes the time, it gives them back.
class AdaptiveScale {
public:
    explicit AdaptiveScale(const AdaptiveScaleDesc& desc = {}) : m_desc(desc), m_scale(desc.most) {}
    // Once per frame. `counts`: false while loading, or when the time says nothing.
    f32 update(f32 seconds, bool counts = true);
    f32 scale() const { return m_scale; }
    // The largest scale: another quality was chosen. Begins anew.
    void setMost(f32 most);

private:
    void change(f32 to);

    AdaptiveScaleDesc m_desc;
    f32 m_scale;
    f32 m_before = 0.0f;     // time of a frame before the first of some steps down; 0: they are judged already
    f32 m_from = 0.0f;       // the scale before them
    u32 m_steps = 0;
    f32 m_sum = 0.0f;
    u32 m_frames = 0, m_skip = 0;
    f32 m_patience = 8.0f, m_calm = 0.0f; // seconds that must go well before trying more; how many did
    bool m_tried = false;    // the last step was up
    f32 m_rest = 0.0f, m_doubt = 60.0f; // seconds without another try, after fewer pixels did not help
};

} // namespace nt::render
