#pragma once

#include <Nothonics/Math/Vector.h>
#include <Nothonics/Platform/Event.h>

// Touch gestures from raw touch events: tap, double tap, long press, swipe (one finger) and
// pinch, rotate, pan (two fingers). Distances are framebuffer pixels: scale the thresholds with
// the display's DPI.
namespace nt::input {

enum class SwipeDirection : u8 { None, Left, Right, Up, Down };

struct GestureSettings {
    f32 tapMaxDuration = 0.25f;     // seconds
    f32 tapMaxMovement = 20.0f;     // pixels
    f32 doubleTapMaxInterval = 0.3f;
    f32 doubleTapMaxDistance = 40.0f;
    f32 longPressDuration = 0.5f;
    f32 swipeMinDistance = 60.0f;
    f32 swipeMaxDuration = 0.4f;
};

// What happened in the last frame.
struct GestureFrame {
    bool tap = false;
    bool doubleTap = false; // also sets tap
    Vec2 tapPosition{};
    bool longPress = false;
    Vec2 longPressPosition{};
    SwipeDirection swipe = SwipeDirection::None;
    Vec2 swipeVector{};  // start to end, pixels
    f32 swipeSpeed = 0;  // pixels per second
    f32 pinchDelta = 0;  // relative change of the finger distance this frame
    f32 rotateDelta = 0; // radians this frame, counter-clockwise positive (y is down on screen)
    Vec2 pan{};          // two-finger center movement this frame
    u32 touchCount = 0;
    Vec2 primary{};      // the first finger's position
};

class GestureRecognizer {
public:
    static constexpr u32 kMaxTouches = 10;

    GestureSettings settings;

    void handleEvent(const platform::Event& event, f64 time);
    // Ends the frame: produces its GestureFrame and starts collecting the next.
    const GestureFrame& update(f64 time);
    const GestureFrame& frame() const { return m_frame; }
    // Touches owned by something else (a virtual control) are ignored.
    void ignoreTouch(u32 id);
    void reset();

private:
    struct Touch {
        u32 id;
        Vec2 start;
        Vec2 position;
        f64 startTime;
        bool longPressed;
        bool ignored;
    };
    Touch* find(u32 id);
    void twoFingerTracking(bool restart);

    Touch m_touches[kMaxTouches];
    u32 m_count = 0;
    GestureFrame m_frame;
    GestureFrame m_pending; // events of the current frame
    f64 m_lastTapTime = -1.0;
    Vec2 m_lastTapPosition{};
    // Two-finger tracking.
    bool m_twoFinger = false;
    f32 m_lastDistance = 0;
    f32 m_lastAngle = 0;
    Vec2 m_lastCenter{};
};

} // namespace nt::input
