#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/Platform/Window.h>
#include <Nothonics/Render/ShapeRenderer2D.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/UiRenderer.h>

namespace sandbox {

// What the Sandbox gives a running demo. The Sandbox owns the window, GPU device and renderer;
// demos borrow them.
struct DemoContext {
    nt::platform::Window* window = nullptr;
    nt::rhi::Device* device = nullptr;
    nt::render::ShapeRenderer2D* shapes = nullptr;
    nt::ui::UiRenderer* uiRenderer = nullptr; // for images
    nt::f32 uiScale = 1.0f;                   // on top of the display's; back to 1 when the demo ends
    nt::platform::Extent2D extent{}; // framebuffer size in pixels (valid during onRender)

    bool exitRequested = false; // return to the demo selector
    bool quitRequested = false; // close the Sandbox

    void requestExit() { exitRequested = true; }
    void requestQuit() { quitRequested = true; }
};

// One Sandbox demo. Lifetime: created when launched from the selector, onStart, then per frame
// onUpdate and onRender, then onStop and destruction when the user returns to the selector.
// Escape is handled by the Sandbox (back to the selector) and never reaches the demo.
class Demo {
public:
    virtual ~Demo() = default;

    // Return false to abort the launch.
    virtual bool onStart(DemoContext& context) {
        NT_UNUSED(context);
        return true;
    }
    virtual void onStop(DemoContext& context) { NT_UNUSED(context); }
    virtual void onEvent(DemoContext& context, const nt::platform::Event& event) {
        NT_UNUSED(context);
        NT_UNUSED(event);
    }
    virtual void onUpdate(DemoContext& context, nt::f64 deltaSeconds) = 0;

    // For demos with passes of their own (3D scenes): called before onRender, outside any pass, with the swapchain
    // image in ColorAttachment before and after. onRender then draws over the result.
    virtual bool rendersScene() const { return false; }
    virtual void onRenderScene(DemoContext& context, nt::rhi::CommandList* commands, nt::rhi::Texture* target) {
        NT_UNUSED(context);
        NT_UNUSED(commands);
        NT_UNUSED(target);
    }

    // Called inside the frame's swapchain pass, after the shape renderer's beginFrame().
    virtual void onRender(DemoContext& context, nt::rhi::CommandList* commands) = 0;

    // Windows and widgets, over everything else. They get their events first: a click on a window or keys while
    // typing do not reach onEvent.
    virtual void onUi(DemoContext& context, nt::ui::Context& ui) {
        NT_UNUSED(context);
        NT_UNUSED(ui);
    }

    virtual nt::LinearColor clearColor() const { return nt::colorFromSrgb8(14, 16, 24); }

    // The Sandbox runs unattended for `seconds`, then ends the demo. Demos can script their input for it.
    virtual void setAutorun(nt::u32 seconds) { NT_UNUSED(seconds); }
    // While it waits for files, smoke runs do not count its frames.
    virtual bool loading() const { return false; }
    // Letters are typed into it, to find a name: P is then a letter, and Ctrl+P records the profile.
    virtual bool takesLetters() const { return false; }
};

struct DemoInfo {
    const char* name;        // short, unique; also used by --demo=<name>
    const char* description; // a line or two for the selector
    const char* group;       // its heading there
    Demo* (*create)();
    void (*destroy)(Demo* demo);
    const char* details = nullptr; // more for the selector's panel: what there is to see and to try. May be missing
};

template <typename T>
DemoInfo makeDemoInfo(const char* group, const char* name, const char* description, const char* details = nullptr) {
    return DemoInfo{name, description, group, [] { return static_cast<Demo*>(nt::newObject<T>(nt::heapAllocator())); },
                    [](Demo* demo) { nt::deleteObject(nt::heapAllocator(), static_cast<T*>(demo)); }, details};
}

// All demos, in selector order and group after group (see DemoRegistry.cpp).
nt::Span<const DemoInfo> demos();

// Index of the demo with this name (case-insensitive), or nt::kMaxU32.
nt::u32 findDemo(nt::StringView name);

} // namespace sandbox
