#include <Nothonics/Input/Gestures.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::input {

GestureRecognizer::Touch* GestureRecognizer::find(u32 id) {
    for (u32 i = 0; i < m_count; ++i) {
        if (m_touches[i].id == id) return &m_touches[i];
    }
    return nullptr;
}

void GestureRecognizer::ignoreTouch(u32 id) {
    if (Touch* touch = find(id)) {
        touch->ignored = true;
        twoFingerTracking(true);
    }
}

void GestureRecognizer::reset() {
    m_count = 0;
    m_frame = GestureFrame{};
    m_pending = GestureFrame{};
    m_twoFinger = false;
    m_lastTapTime = -1.0;
}

void GestureRecognizer::twoFingerTracking(bool restart) {
    if (restart) m_twoFinger = false;
}

void GestureRecognizer::handleEvent(const platform::Event& event, f64 time) {
    using platform::EventType;
    const Vec2 position{event.touch.x, event.touch.y};
    switch (event.type) {
    case EventType::TouchBegin: {
        if (m_count >= kMaxTouches || find(event.touch.id)) return;
        m_touches[m_count++] = Touch{event.touch.id, position, position, time, false, false};
        m_twoFinger = false; // the finger set changed: restart two-finger tracking
        break;
    }
    case EventType::TouchMove:
        if (Touch* touch = find(event.touch.id)) touch->position = position;
        break;
    case EventType::TouchEnd:
    case EventType::TouchCancel: {
        Touch* touch = find(event.touch.id);
        if (!touch) return;
        touch->position = position;
        u32 active = 0;
        for (u32 i = 0; i < m_count; ++i) active += m_touches[i].ignored ? 0 : 1;
        if (event.type == EventType::TouchEnd && !touch->ignored && active == 1 && !touch->longPressed) {
            const f64 duration = time - touch->startTime;
            const Vec2 moved = touch->position - touch->start;
            const f32 distance = length(moved);
            if (duration <= settings.tapMaxDuration && distance <= settings.tapMaxMovement) {
                m_pending.tap = true;
                m_pending.tapPosition = touch->position;
                if (m_lastTapTime >= 0.0 && time - m_lastTapTime <= settings.doubleTapMaxInterval &&
                    length(touch->position - m_lastTapPosition) <= settings.doubleTapMaxDistance) {
                    m_pending.doubleTap = true;
                    m_lastTapTime = -1.0; // a third tap starts a new pair
                } else {
                    m_lastTapTime = time;
                    m_lastTapPosition = touch->position;
                }
            } else if (distance >= settings.swipeMinDistance && duration <= settings.swipeMaxDuration) {
                if (abs(moved.x) > abs(moved.y)) {
                    m_pending.swipe = moved.x > 0 ? SwipeDirection::Right : SwipeDirection::Left;
                } else {
                    m_pending.swipe = moved.y > 0 ? SwipeDirection::Down : SwipeDirection::Up; // y is down on screen
                }
                m_pending.swipeVector = moved;
                m_pending.swipeSpeed = static_cast<f32>(distance / (duration > 1e-6 ? duration : 1e-6));
            }
        }
        *touch = m_touches[--m_count];
        m_twoFinger = false;
        break;
    }
    default: break;
    }
}

const GestureFrame& GestureRecognizer::update(f64 time) {
    const Touch* active[2] = {};
    u32 activeCount = 0;
    for (u32 i = 0; i < m_count; ++i) {
        if (m_touches[i].ignored) continue;
        if (activeCount < 2) active[activeCount] = &m_touches[i];
        ++activeCount;
    }
    // Long press: one finger held still.
    if (activeCount == 1) {
        Touch* touch = find(active[0]->id);
        if (!touch->longPressed && time - touch->startTime >= settings.longPressDuration &&
            length(touch->position - touch->start) <= settings.tapMaxMovement) {
            touch->longPressed = true;
            m_pending.longPress = true;
            m_pending.longPressPosition = touch->position;
        }
    }
    // Pinch, rotate and pan: exactly two fingers.
    if (activeCount == 2) {
        const Vec2 a = active[0]->position;
        const Vec2 b = active[1]->position;
        const Vec2 d = b - a;
        const f32 distance = length(d);
        const f32 angle = atan2(d.y, d.x);
        const Vec2 center = (a + b) * 0.5f;
        if (m_twoFinger) {
            m_pending.pinchDelta = m_lastDistance > 1e-3f ? distance / m_lastDistance - 1.0f : 0.0f;
            // Screen y points down, so a counter-clockwise turn decreases the angle.
            m_pending.rotateDelta = -wrapAngle(angle - m_lastAngle);
            m_pending.pan = center - m_lastCenter;
        }
        m_twoFinger = true;
        m_lastDistance = distance;
        m_lastAngle = angle;
        m_lastCenter = center;
    } else {
        m_twoFinger = false;
    }
    m_pending.touchCount = activeCount;
    m_pending.primary = activeCount > 0 ? active[0]->position : m_frame.primary;
    m_frame = m_pending;
    m_pending = GestureFrame{};
    return m_frame;
}

} // namespace nt::input
