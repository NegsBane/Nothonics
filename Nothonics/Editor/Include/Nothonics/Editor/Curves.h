#pragma once

#include <Nothonics/Render/Effects.h>
#include <Nothonics/UI/Context.h>

// Fields for values that change along a life: a click on the line adds a key, dragging moves it, and a right click takes it
// away.

namespace nt::editor {

// `selected`: the key whose value is below the picture; one for each field
bool curveField(ui::Context& ui, StringView label, render::LifeCurve<f32>& curve, u32& selected, const char* unit = "");
bool colorCurveField(ui::Context& ui, StringView label, render::LifeCurve<LinearColor>& curve, u32& selected);

} // namespace nt::editor
