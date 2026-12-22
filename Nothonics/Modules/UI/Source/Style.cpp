#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Style.h>

namespace nt::ui {

Style Style::light() {
    Style s;
    s.text = Color::hex(0x20242E);
    s.textDim = Color::hex(0x646C7E);
    s.window = Color::hex(0xF4F5F8, 250);
    s.title = Color::hex(0xDDE0E8, 252);
    s.titleActive = Color::hex(0xC9D3EA, 252);
    s.popup = Color::hex(0xFFFFFF, 254);
    s.border = Color::hex(0xB4BAC8);
    s.item = Color::hex(0xDFE2EA);
    s.itemHot = Color::hex(0xD0D5E1);
    s.itemDown = Color::hex(0xBDC4D5);
    s.field = Color::hex(0xFFFFFF);
    s.accent = Color::hex(0x2F6BDE);
    s.accentHot = Color::hex(0x4A82EC);
    s.selection = Color::hex(0x2F6BDE, 80);
    s.stripe = Color::hex(0xE9EBF0);
    s.focus = Color::hex(0xC46A00);
    s.veil = Color::hex(0x20242E, 110);
    s.shadowColor = Color::hex(0x000000, 60);
    s.warning = Color::hex(0x9A6200);
    s.error = Color::hex(0xC22F2F);
    return s;
}

Style Style::highContrast() {
    Style s;
    s.text = s.textDim = Color::hex(0xFFFFFF);
    s.window = s.popup = s.field = Color::hex(0x000000);
    s.title = Color::hex(0x202020);
    s.titleActive = Color::hex(0x003A8C);
    s.border = Color::hex(0xFFFFFF);
    s.item = Color::hex(0x2A2A2A);
    s.itemHot = Color::hex(0x505050);
    s.itemDown = Color::hex(0x707070);
    s.accent = Color::hex(0xFFD800);
    s.accentHot = Color::hex(0xFFE650);
    s.accentText = Color::hex(0x000000);
    s.selection = Color::hex(0x0068FF, 200);
    s.stripe = Color::hex(0x1E1E1E);
    s.focus = Color::hex(0x00FFFF);
    s.warning = Color::hex(0xFFD800);
    s.error = Color::hex(0xFF8080);
    s.borderWidth = 2.0f;
    return s;
}

Style Style::scaled(f32 scale) const {
    Style s = *this;
    f32* const sizes[] = {&s.fontSize, &s.headingSize, &s.windowPadding, &s.itemPadding.x, &s.itemPadding.y, &s.spacing, &s.indent, &s.radius,
                          &s.windowRadius, &s.borderWidth, &s.scrollbar, &s.shadow};
    for (f32* size : sizes) *size *= scale;
    // Whole pixels where lines and boxes meet
    f32* const whole[] = {&s.windowPadding, &s.itemPadding.x, &s.itemPadding.y, &s.spacing, &s.indent, &s.borderWidth, &s.scrollbar};
    for (f32* size : whole) *size = max(floor(*size + 0.5f), 1.0f);
    return s;
}

} // namespace nt::ui
