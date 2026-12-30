#pragma once

#include <Game/Demo.h>
#include <Game/DemoSelector.h>

#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/UI/Panels.h>

namespace sandbox {

// The Sandbox application: owns the GPU device and renderer, shows the demo selector, and runs
// the chosen demo until the user presses Escape to return to the selector. Anywhere: the key below Escape opens the
// console and F1 the frame statistics. In a demo, P records a profile and shows the slowest zones (Ctrl+P in a demo that takes letters).
class SandboxApp final : public nt::platform::Application {
public:
    // Launch this demo immediately instead of showing the selector first.
    static constexpr nt::u32 kSelector = nt::kMaxU32 - 1; // for a smoke test of only the selector
    void setInitialDemo(nt::u32 index) { m_initialDemo = index; }
    // Runs the initial demo unattended for this long, then quits.
    void setAutorun(nt::u32 seconds) { m_autorunSeconds = seconds; }
    // Runs every demo and the selector (or just the initial one) unattended for this many frames of 1/60 s, then quits. With a
    // directory, saves a picture of each one's last frame there.
    void setSmokeTest(nt::u32 frames, nt::StringView pictures) {
        m_smokeFrames = frames;
        m_pictures = nt::String(pictures);
    }
    // (An unattended run exits with code 1 if a demo does not start or the GPU validation reports anything.)

    bool onInit(nt::platform::AppContext& context) override;
    void onEvent(nt::platform::AppContext& context, const nt::platform::Event& event) override;
    void onFrame(nt::platform::AppContext& context, nt::f64 deltaSeconds) override;
    void onShutdown(nt::platform::AppContext& context) override;

private:
    void startDemo(nt::u32 index);
    void stopDemo();
    void updateWindowTitle();
    bool unattended() const { return m_autorunSeconds > 0 || m_smokeFrames > 0; }
    void startUnattended(nt::u32 index);
    void finishSmokeRun();
    void toggleProfiling();
    void buildUi(nt::f64 deltaSeconds);

    nt::platform::AppContext* m_app = nullptr;
    nt::rhi::Device* m_device = nullptr;
    nt::rhi::ShaderReloader m_shaders;
    nt::render::ShapeRenderer2D m_shapes;
    nt::ui::Context m_ui;
    nt::ui::UiRenderer m_uiRenderer;
    nt::ui::Console m_console;
    nt::ui::StatsPanel m_stats;
    nt::ui::ProfilerPanel m_profiler;
    bool m_showStats = false;
    nt::f64 m_uiDelta = 0.0; // since the last frame shown
    DemoSelector m_selector;
    DemoContext m_context;

    Demo* m_demo = nullptr;
    nt::u32 m_demoIndex = 0;
    nt::u32 m_initialDemo = nt::kMaxU32;
    nt::u32 m_requestedDemo = nt::kMaxU32; // from the console
    nt::u32 m_autorunSeconds = 0;
    nt::f64 m_autorunRemaining = 0.0;
    nt::u32 m_smokeFrames = 0;
    bool m_smokeSelector = false; // it is its turn
    nt::u32 m_framesShown = 0; // of the running demo
    nt::u32 m_framesLoading = 0;
    nt::u32 m_framesRefused = 0;
    nt::Instant m_refusedSince;
    nt::String m_pictures;
    bool m_failed = false;
};

} // namespace sandbox
