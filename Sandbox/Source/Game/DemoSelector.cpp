#include <Game/DemoSelector.h>

#include <Nothonics/Core/Format.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/BitmapFont.h>

namespace sandbox {

using namespace nt;

namespace {

const LinearColor kTitleColor = colorFromSrgb8(236, 238, 245);
const LinearColor kMutedColor = colorFromSrgb8(140, 146, 165);
const LinearColor kAccentColor = colorFromSrgb8(255, 196, 92);
const LinearColor kPanelColor = colorFromSrgb8(30, 34, 48);
const LinearColor kSelectedPanelColor = colorFromSrgb8(48, 56, 82);

void drawPanel(render::ShapeRenderer2D& shapes, f32 left, f32 top, f32 width, f32 height, LinearColor color) {
    shapes.drawRect(Vec2{left + width * 0.5f, top + height * 0.5f}, Vec2{width * 0.5f, height * 0.5f}, color);
}

} // namespace

DemoSelector::Layout DemoSelector::computeLayout(platform::Extent2D extent) {
    Layout layout;
    // Scale the UI with the window height, in whole steps so the pixel font stays crisp.
    layout.scale = max(1.0f, floor(static_cast<f32>(extent.height) / 450.0f));
    const f32 s = layout.scale;
    layout.entryWidth = min(static_cast<f32>(extent.width) - 40.0f * s, 560.0f * s);
    layout.entryHeight = 56.0f * s;
    layout.entryGap = 8.0f * s;
    layout.listLeft = (static_cast<f32>(extent.width) - layout.entryWidth) * 0.5f;
    layout.listTop = 150.0f * s;
    return layout;
}

u32 DemoSelector::entryAt(i32 x, i32 y) const {
    const f32 fx = static_cast<f32>(x);
    const f32 fy = static_cast<f32>(y);
    if (fx < m_layout.listLeft || fx > m_layout.listLeft + m_layout.entryWidth || fy < m_layout.listTop) {
        return kMaxU32;
    }
    const f32 stride = m_layout.entryHeight + m_layout.entryGap;
    const u32 index = static_cast<u32>((fy - m_layout.listTop) / stride);
    const f32 withinEntry = fy - m_layout.listTop - static_cast<f32>(index) * stride;
    return (index < demos().size() && withinEntry <= m_layout.entryHeight) ? index : kMaxU32;
}

void DemoSelector::select(u32 index) {
    if (index < demos().size()) {
        m_selected = index;
    }
}

DemoSelector::Action DemoSelector::onEvent(const platform::Event& event) {
    using platform::EventType;
    using platform::Key;
    const u32 count = demos().size();
    Action action;

    switch (event.type) {
    case EventType::KeyDown:
        switch (event.key.key) {
        case Key::Up:
        case Key::W:
            m_selected = (m_selected + count - 1) % count;
            break;
        case Key::Down:
        case Key::S:
            m_selected = (m_selected + 1) % count;
            break;
        case Key::Enter:
        case Key::Space:
            if (!event.key.repeat) {
                action = Action{Action::Type::Launch, m_selected};
            }
            break;
        case Key::Escape:
            action.type = Action::Type::Quit;
            break;
        default:
            if (event.key.key >= Key::Num1 && event.key.key <= Key::Num9) {
                const u32 index = static_cast<u32>(event.key.key) - static_cast<u32>(Key::Num1);
                if (index < count) {
                    action = Action{Action::Type::Launch, index};
                }
            }
            break;
        }
        break;
    case EventType::MouseMove: {
        const u32 hovered = entryAt(event.mouseMove.x, event.mouseMove.y);
        if (hovered != kMaxU32) {
            m_selected = hovered;
        }
        break;
    }
    case EventType::MouseButtonDown:
        if (event.mouseButton.button == platform::MouseButton::Left) {
            const u32 clicked = entryAt(event.mouseButton.x, event.mouseButton.y);
            if (clicked != kMaxU32) {
                action = Action{Action::Type::Launch, clicked};
            }
        }
        break;
    case EventType::MouseWheel:
        if (event.mouseWheel.delta > 0.0f) {
            m_selected = (m_selected + count - 1) % count;
        } else if (event.mouseWheel.delta < 0.0f) {
            m_selected = (m_selected + 1) % count;
        }
        break;
    default:
        break;
    }
    return action;
}

void DemoSelector::render(render::ShapeRenderer2D& shapes, rhi::CommandList* commands, platform::Extent2D extent) {
    m_layout = computeLayout(extent);
    const Layout& layout = m_layout;
    const f32 s = layout.scale;
    const f32 width = static_cast<f32>(extent.width);

    shapes.beginScreen(extent);

    // Title block.
    const char* title = "NOTHONICS SANDBOX";
    const f32 titleScale = 6.0f * s;
    const Vec2 titleSize = render::measureText(title, titleScale);
    render::drawText(shapes, Vec2{(width - titleSize.x) * 0.5f, 40.0f * s}, title, titleScale, kTitleColor);
    const char* subtitle = "Choose a demo";
    const Vec2 subtitleSize = render::measureText(subtitle, 2.0f * s);
    render::drawText(shapes, Vec2{(width - subtitleSize.x) * 0.5f, 40.0f * s + titleSize.y + 14.0f * s}, subtitle,
                     2.0f * s, kMutedColor);

    // Demo entries.
    const Span<const DemoInfo> all = demos();
    for (u32 i = 0; i < all.size(); ++i) {
        const f32 top = layout.listTop + static_cast<f32>(i) * (layout.entryHeight + layout.entryGap);
        const bool selected = i == m_selected;
        drawPanel(shapes, layout.listLeft, top, layout.entryWidth, layout.entryHeight,
                  selected ? kSelectedPanelColor : kPanelColor);
        if (selected) {
            drawPanel(shapes, layout.listLeft, top, 4.0f * s, layout.entryHeight, kAccentColor);
        }

        char number[8];
        formatString(number, sizeof(number), "%u", i + 1);
        const f32 textLeft = layout.listLeft + 14.0f * s;
        render::drawText(shapes, Vec2{textLeft, top + 9.0f * s}, number, 3.0f * s, selected ? kAccentColor : kMutedColor);
        render::drawText(shapes, Vec2{textLeft + 28.0f * s, top + 9.0f * s}, all[i].name, 3.0f * s, kTitleColor);
        // Largest whole-pixel scale (up to 2s) at which the description fits the panel.
        const f32 available = layout.listLeft + layout.entryWidth - (textLeft + 28.0f * s) - 12.0f * s;
        f32 descriptionScale = 2.0f * s;
        while (descriptionScale > 1.0f && render::measureText(all[i].description, descriptionScale).x > available) {
            descriptionScale -= 1.0f;
        }
        render::drawText(shapes, Vec2{textLeft + 28.0f * s, top + 9.0f * s + 28.0f * s}, all[i].description, descriptionScale,
                         kMutedColor);
    }

    // Controls.
    const char* help = "\xE2\x86\x91\xE2\x86\x93 select   ENTER launch   1-9 quick launch   ESC quit";
    const Vec2 helpSize = render::measureText(help, 2.0f * s);
    render::drawText(shapes, Vec2{(width - helpSize.x) * 0.5f, static_cast<f32>(extent.height) - helpSize.y - 24.0f * s},
                     help, 2.0f * s, kMutedColor);

    shapes.render(commands);
}

} // namespace sandbox
