#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/Crosshair.h>

using namespace nt;
using namespace nt::ui;

NT_TEST(Crosshair, IsTheSameOnAllSides) {
    Context ui;
    const f32 scales[] = {1.0f, 1.5f, 2.0f};
    for (const f32 scale : scales) {
        ui.beginFrame({1600, 900}, 1.0 / 60.0);
        Crosshair cross;
        cross.draw(ui.foreground(), {800, 450}, scale);
        NT_EXPECT_EQ(ui.foreground().quads().size(), 10u); // four lines and a dot, and their edges
        cross.dot = 0.0f, cross.edge = 0.0f, cross.spread = 10.0f;
        cross.draw(ui.foreground(), {800, 450}, scale);
        NT_EXPECT_EQ(ui.foreground().quads().size(), 14u);
        cross.length = 0.0f;
        cross.draw(ui.foreground(), {800, 450}, scale);
        NT_EXPECT_EQ(ui.foreground().quads().size(), 14u);
        ui.endFrame();
    }
}
