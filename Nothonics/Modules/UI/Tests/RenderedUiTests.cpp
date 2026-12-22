#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Test/Golden.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/UiRenderer.h>

using namespace nt;
using namespace nt::ui;

namespace {

constexpr u32 kWidth = 1280, kHeight = 800;

struct Values {
    f32 volume = 0.65f, exposure = 1.2f, plot[120] = {};
    i32 count = 3;
    bool check = true, unchecked = false, toggle = true;
    u32 quality = 2, chosen = 1;
    Vec3 position{1.5f, -2.0f, 0.25f};
    LinearColor color = colorFromHex(0xE08A3C);
    String name{"Player one"}, notes{"A text area\nwith two lines"}, empty;
    TableSort sort;
    Values() {
        for (u32 i = 0; i < 120; ++i) plot[i] = sin(static_cast<f32>(i) * 0.15f) + 0.4f * sin(static_cast<f32>(i) * 0.7f);
    }
};

void widgets(Context& ui, Values& v, ImageId image) {
    constexpr StringView kQualities[] = {"Low", "Medium", "High", "Ultra"};
    if (ui.beginWindow("Widgets", {.position = {20, 20}, .size = {400, 740}})) {
        ui.beginMenuBar();
        if (ui.beginMenu("File")) ui.endMenu();
        if (ui.beginMenu("Edit")) ui.endMenu();
        ui.endMenuBar();
        ui.heading("Settings");
        ui.paragraph("Text that is longer than the window is wide continues on the next line. \xC3\x84\xC3\xB6\xC3\xBC \xE2\x82\xAC \xE2\x86\x92");
        ui.button("Button");
        ui.sameLine();
        ui.primaryButton("Primary");
        ui.sameLine();
        ui.beginDisabled();
        ui.button("Disabled");
        ui.endDisabled();
        ui.checkbox("Checked", v.check);
        ui.sameLine(20);
        ui.checkbox("Unchecked", v.unchecked);
        ui.radio("First", true);
        ui.sameLine(20);
        ui.radio("Second", false);
        ui.toggle("Toggle", v.toggle);
        ui.slider("Volume", v.volume, 0.0f, 1.0f);
        ui.slider("Count", v.count, 0, 10);
        ui.drag("Exposure", v.exposure);
        ui.drag("Position", v.position);
        ui.combo("Quality", v.quality, kQualities);
        ui.colorEdit("Color", v.color);
        ui.textField("Name", v.name);
        ui.textField("Empty", v.empty, "a hint");
        ui.textArea("Notes", v.notes, 56.0f);
        ui.progress(0.4f, "40%");
        ui.plotLines("Lines", v.plot);
        ui.plotBars("Bars", {v.plot, 40});
        ui.richText("[b]Bold[/b], [color=#FF8A3C]orange[/color] and a [link=x]link[/link].");
    }
    ui.endWindow();
    if (ui.beginWindow("Lists", {.position = {440, 20}, .size = {400, 520}})) {
        if (ui.beginTabs("tabs")) {
            ui.tab("Table");
            ui.tab("Another");
            ui.endTabs();
        }
        const TableColumn columns[] = {{"Name"}, {"Kind", 80.0f}, {"Size", 70.0f}};
        if (ui.beginTable("files", columns, {.height = 150.0f, .sort = &v.sort})) {
            for (u32 i = 0; i < 20; ++i) {
                ui.tableRow(i == 2);
                ui.tableCell();
                ui.labelFormat("texture_%02u.png", i);
                ui.tableCell();
                ui.label("Image", ui.style().textDim);
                ui.tableCell();
                ui.labelFormat("%u KB", 12 + i * 7);
            }
            ui.endTable();
        }
        if (ui.section("Scene")) {
            if (ui.beginTree("World", true)) {
                ui.beginTree("Camera", false, true);
                if (ui.beginTree("Player", true, false, true)) {
                    ui.beginTree("Sword", false, true);
                    ui.endTree();
                }
                ui.beginTree("Lights");
                ui.endTree();
            }
        }
        ui.listBox("Choices", v.chosen, kQualities, 3);
        ui.image(image, {48, 48});
        ui.sameLine();
        ui.imageButton("image", image, {40, 40});
    }
    ui.endWindow();
    if (ui.beginWindow("Colors", {.position = {860, 20}})) ui.colorPicker("Picker", v.color, true);
    ui.endWindow();
    ui.beginWindow("Overlay", {.position = {16, 16}, .anchored = true, .anchor = {1, 1}, .titleBar = false, .input = false});
    ui.label("60 fps");
    ui.endWindow();
    DrawList& over = ui.foreground();
    over.nineSlice(image, {{880, 560}, {1060, 620}}, {8, 8}, {2, 2, 2, 2}, 6.0f);
    // For the checks: solid, cut off, half transparent over white, a gradient and a line
    over.fill({{880, 640}, {940, 700}}, Color::hex(0xFF0000));
    over.pushClip({{960, 640}, {990, 700}});
    over.fill({{960, 640}, {1020, 700}}, Color::hex(0x00FF00));
    over.popClip();
    over.fill({{1040, 640}, {1100, 700}}, Color::hex(0xFFFFFF));
    over.fill({{1040, 640}, {1100, 700}}, Color::hex(0x000000, 128));
    over.box({{1120, 640}, {1180, 700}}, {.fill = Color::hex(0x0000FF), .fillBottom = Color::hex(0xFFFF00), .gradient = true});
    over.fill({{1200, 640}, {1260, 700}}, Color::hex(0xFFFFFF), 30.0f);
    over.line({880, 720}, {1260, 720}, Color::hex(0x00FFFF), 6.0f);
    over.text({1080, 545}, {ui.fontFamily(), 90.0f}, "Aa", Color::hex(0xFFFFFF)); // as distances
}

struct Stage {
    rhi::Device* device = nullptr;
    rhi::Texture* target = nullptr;
    rhi::Texture* picture = nullptr;
    UiRenderer renderer;
    Context ui;
    Values values;
    ImageId image = 0;
    render::TextureCapture capture;
    u32 frame = 0;

    bool start() {
        rhi::DeviceDesc desc;
        desc.applicationName = "UITests";
        desc.enableValidation = true;
        Result<rhi::Device*> created = rhi::createDevice(desc);
        if (!created) return false;
        device = created.value();
        return true;
    }

    bool build() {
        rhi::TextureDesc desc;
        desc.format = rhi::Format::RGBA8Srgb;
        desc.width = kWidth;
        desc.height = kHeight;
        desc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::CopySource;
        desc.debugName = "Page";
        target = rhi::createTexture(device, desc);
        // 8x8 pixels with a frame of 2
        desc.width = desc.height = 8;
        desc.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::CopyDest;
        desc.debugName = "Frame";
        picture = rhi::createTexture(device, desc);
        if (!target || !picture || !renderer.initialize(device, rhi::Format::RGBA8Srgb)) return false;
        u32 pixels[64];
        for (u32 i = 0; i < 64; ++i) {
            const u32 x = i % 8, y = i / 8;
            const bool edge = x < 2 || y < 2 || x > 5 || y > 5;
            pixels[i] = edge ? 0xFF30C0FFu : 0xFF603020u;
        }
        rhi::uploadTexture(device, picture, 0, 0, 1, pixels);
        image = renderer.addImage(rhi::textureView(picture), true);
        return image != 0;
    }

    void drawFrame(rhi::CommandList* commands) {
        ui.beginFrame({static_cast<f32>(kWidth), static_cast<f32>(kHeight)}, 1.0 / 60.0);
        widgets(ui, values, image);
        ui.endFrame();
        renderer.prepare(commands, ui.atlas());
        if (frame == 0) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        const rhi::ColorAttachment color{rhi::textureView(target), rhi::LoadOp::Clear, rhi::StoreOp::Store, colorFromHex(0x39506B)};
        rhi::RenderingDesc pass;
        pass.colors = {&color, 1};
        pass.debugName = "UI";
        rhi::cmdBeginRendering(commands, pass);
        renderer.render(commands, ui.drawList(), {kWidth, kHeight});
        rhi::cmdEndPass(commands);
    }

    ~Stage() {
        if (!device) return;
#if !defined(__wasm__)
        rhi::waitIdle(device);
#endif
        renderer.removeImage(image);
        renderer.shutdown();
        if (picture) rhi::destroyTexture(device, picture);
        if (target) rhi::destroyTexture(device, target);
        rhi::destroyDevice(device);
    }
};

} // namespace

NT_ASYNC_TEST(UiRendered, Page) {
    static Stage* stage = nullptr;
    if (step == 0) {
        stage = newObject<Stage>(heapAllocator());
        if (!stage->start()) {
            test::skipTest("no GPU");
            deleteObject(heapAllocator(), stage);
            return true;
        }
        NT_REQUIRE_ASYNC(stage->build());
        return false;
    }
    Stage& s = *stage;
    if (s.frame < 4) {
        rhi::CommandList* commands = rhi::beginFrame(s.device);
        if (!commands) return false;
        s.drawFrame(commands);
        if (++s.frame == 4) s.capture.start(s.device, commands, s.target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(s.device);
#if !defined(__wasm__)
        rhi::waitIdle(s.device);
#endif
        return false;
    }
    render::Image page;
    if (!s.capture.poll(page)) {
        if (step < test::kAsyncTestPatience) return false;
        NT_EXPECT(!"the picture did not arrive");
        return true;
    }
#if !defined(__wasm__)
    platform::createDirectory("RenderTestOutput");
    render::writePng("RenderTestOutput/ui_page.png", page);
#endif
    NT_EXPECT_GOLDEN(page, "page");
    const auto near = [&](u32 x, u32 y, u32 rgb, u32 tolerance = 3) {
        const u8* p = page.pixels.data() + (y * kWidth + x) * 4;
        bool same = true;
        for (u32 c = 0; c < 3; ++c) {
            const i32 off = static_cast<i32>(p[c]) - static_cast<i32>(rgb >> (16 - 8 * c) & 0xFF);
            same = same && abs(off) <= static_cast<i32>(tolerance);
        }
        if (!same) NT_LOG_WARNING("UITests", "(%u, %u) is #%02X%02X%02X, not #%06X", x, y, static_cast<u32>(p[0]), static_cast<u32>(p[1]), static_cast<u32>(p[2]), rgb);
        return same;
    };
    constexpr u32 kBackground = 0x39506B;
    NT_EXPECT(near(1270, 790, kBackground));
    NT_EXPECT(near(880, 640, 0xFF0000) && near(939, 699, 0xFF0000) && near(879, 640, kBackground) && near(940, 699, kBackground)); // to the pixel
    NT_EXPECT(near(989, 670, 0x00FF00) && near(990, 670, kBackground)); // cut off
    NT_EXPECT(near(1070, 670, 0xBBBBBB, 4)); // half in linear light
    NT_EXPECT(near(1150, 641, 0x1E1EFE, 34) && near(1150, 698, 0xFEFE1E, 34));
    NT_EXPECT(near(1230, 670, 0xFFFFFF) && near(1201, 641, kBackground)); // round
    NT_EXPECT(near(1000, 720, 0x00FFFF) && near(1000, 715, kBackground));
    NT_EXPECT(near(885, 565, 0xFFC030) && near(1055, 615, 0xFFC030) && near(970, 590, 0x203060)); // the frame around, stretched in the middle
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.device), 0u);
    deleteObject(heapAllocator(), stage);
    return true;
}
