#if !defined(__wasm__)

// What players see goes through a window. The other tests draw into textures only.

#include <Nothonics/Platform/Window.h>

#include "RenderTestUtil.h"

using namespace rendertest;

namespace {

// The test scene in a window that nobody sees.
struct RenderWindow {
    platform::Window* window = nullptr;
    rhi::Device* device = nullptr;
    TestScene t;
    Renderer renderer;

    void setUp(NT_TEST_CONTEXT) {
        platform::WindowDesc desc;
        desc.title = "Render tests";
        desc.mode = platform::WindowMode::Borderless; // can be of any size
        desc.visible = false;
        window = platform::createWindow(desc);
        NT_REQUIRE(window);
        platform::setWindowFramebufferSize(window, 640, 360);
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "RenderTests";
        deviceDesc.enableValidation = true;
        deviceDesc.window = window;
        Result<rhi::Device*> created = rhi::createDevice(deviceDesc);
        if (!created) NT_SKIP(String("no GPU: ") + created.error().message);
        device = created.value();
        NT_REQUIRE(t.build(device));
        NT_REQUIRE(static_cast<bool>(renderer.initialize(device, {rhi::swapchainFormat(device)})));
        renderer.settings.manualEv100 = 14.0f;
        renderer.settings.autoExposure = false;
    }
    void tearDown(NT_TEST_CONTEXT) {
        if (!device) return;
        rhi::waitIdle(device);
        NT_EXPECT_EQ(rhi::debugValidationMessageCount(device), 0u);
    }
    ~RenderWindow() {
        renderer.shutdown();
        t.scene.shutdown();
        if (device) rhi::destroyDevice(device);
        if (window) platform::destroyWindow(window);
    }

    void resize(u32 width, u32 height) {
        platform::setWindowFramebufferSize(window, width, height);
        platform::pumpEvents();
        platform::Event event;
        while (platform::pollWindowEvent(window, event)) {}
    }
    // Presents `frames` frames; `image` is the last one. False if the window does not take them.
    bool present(u32 frames, Image& image) {
        TextureCapture capture;
        for (u32 shown = 0, refused = 0; shown < frames;) {
            platform::pumpEvents();
            rhi::CommandList* cmd = rhi::beginFrame(device);
            if (!cmd) { // a new swapchain
                if (++refused > 20) return false;
                continue;
            }
            rhi::Texture* const target = rhi::swapchainTexture(device);
            renderer.render(cmd, t.scene, t.camera, target, rhi::ResourceState::ColorAttachment, 1.0 / 60.0);
            if (++shown == frames) capture.start(device, cmd, target, rhi::ResourceState::ColorAttachment);
            rhi::endFrame(device);
        }
        rhi::waitIdle(device);
        return capture.poll(image);
    }
};

} // namespace

NT_TEST_F(RenderWindow, PresentsWhatItDraws) {
    Image image;
    NT_REQUIRE(present(8, image));
    NT_EXPECT(image.width == 640 && image.height == 360);
    NT_EXPECT_GOLDEN(image, "scene");
}

NT_TEST_F(RenderWindow, FollowsItsSize) {
    Image image;
    NT_REQUIRE(present(3, image));
    const platform::Extent2D sizes[] = {{960, 540}, {320, 180}, {1280, 720}};
    for (const platform::Extent2D size : sizes) {
        resize(size.width, size.height);
        NT_REQUIRE(present(6, image));
        NT_EXPECT_EQ(image.width, size.width);
        NT_EXPECT_EQ(image.height, size.height);
        const platform::Extent2D extent = rhi::swapchainExtent(device);
        NT_EXPECT(extent.width == size.width && extent.height == size.height);
        NT_EXPECT_GOLDEN(image, "scene");
    }
}

NT_TEST_F(RenderWindow, ResizedBetweenFrames) {
    // As while somebody drags its edge: a new size for every frame.
    Image image;
    for (u32 i = 0; i < 12; ++i) {
        resize(480 + i * 32, 270 + i * 18);
        NT_REQUIRE(present(1, image));
    }
    NT_REQUIRE(present(4, image));
    NT_EXPECT(image.width == 832 && image.height == 468);
    NT_EXPECT_GOLDEN(image, "scene");
}

NT_TEST_F(RenderWindow, VsyncOnAndOff) {
    Image image;
    for (u32 i = 0; i < 3; ++i) {
        rhi::setVsync(device, i == 1);
        NT_REQUIRE(present(6, image));
        NT_EXPECT_GOLDEN(image, "scene");
    }
}

NT_TEST_F(RenderWindow, NothingToDrawTo) {
    Image image;
    NT_REQUIRE(present(2, image));
    resize(0, 0); // as when minimized
    if (platform::windowFramebufferSize(window).width == 0) {
        for (u32 i = 0; i < 5; ++i) NT_EXPECT(rhi::beginFrame(device) == nullptr);
        NT_EXPECT_EQ(rhi::swapchainExtent(device).width, 0u);
    }
    resize(640, 360);
    NT_REQUIRE(present(6, image));
    NT_EXPECT_GOLDEN(image, "scene");
}

#endif
