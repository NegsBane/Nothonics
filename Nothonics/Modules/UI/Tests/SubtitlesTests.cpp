#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/Subtitles.h>

using namespace nt;
using namespace nt::ui;

NT_TEST(Subtitles, ComeAndGo) {
    Subtitles s;
    s.show("Guard", "Who goes there?", 2.0f, 7);
    s.show("", "Nobody.", 1.0f, 8);
    s.caption("a door creaks", 1.0f, 1.0f); // captions are off
    NT_REQUIRE(s.entries().size() == 2);
    NT_EXPECT(s.textOf(s.entries()[0]).view() == StringView("Guard: Who goes there?"));
    NT_EXPECT(s.textOf(s.entries()[1]).view() == StringView("Nobody."));
    s.speakers = false;
    NT_EXPECT(s.textOf(s.entries()[0]).view() == StringView("Who goes there?"));
    s.captions = true;
    s.caption("a door creaks", 5.0f, 1.0f, 7);
    s.caption("steps", 5.0f);
    NT_REQUIRE(s.entries().size() == 3); // the oldest had to go
    NT_EXPECT(s.textOf(s.entries()[1]).view() == StringView("[a door creaks >]"));
    NT_EXPECT(s.textOf(s.entries()[2]).view() == StringView("[steps]"));
    s.update(1.5f);
    NT_EXPECT_EQ(s.entries().size(), 2u);
    s.clear(7);
    NT_EXPECT_EQ(s.entries().size(), 1u);
    s.enabled = false;
    s.show("Guard", "Halt!");
    NT_EXPECT_EQ(s.entries().size(), 1u);
    // Longer texts stay longer, counted in letters rather than bytes.
    NT_EXPECT(Subtitles::readingTime("A long sentence that takes a while to read.") > 3.0f);
    NT_EXPECT_EQ(Subtitles::readingTime("\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4"), 2.0f);
}

NT_TEST(Subtitles, AreDrawnAtTheBottom) {
    Context ui;
    Subtitles s;
    const Rect screen{{0, 0}, {1920, 1080}};
    const auto draw = [&] {
        ui.beginFrame(screen.size(), 0.01);
        s.draw(ui.foreground(), *ui.fontFamily(), screen, 1.0f);
        ui.endFrame();
        Rect all{{1e9f, 1e9f}, {-1e9f, -1e9f}};
        for (const DrawList::Quad& q : ui.drawList().quads()) {
            all.min = {min(all.min.x, q.rect.x), min(all.min.y, q.rect.y)};
            all.max = {max(all.max.x, q.rect.z), max(all.max.y, q.rect.w)};
        }
        return all;
    };
    draw();
    NT_EXPECT(ui.drawList().quads().empty());
    s.show("Guard", "Who goes there?", 2.0f);
    const Rect one = draw();
    NT_EXPECT_NEAR((one.min.x + one.max.x) * 0.5f, 960.0f, 2.0f);
    NT_EXPECT(one.max.y <= 1080.0f * 0.95f && one.min.y > 900.0f);
    NT_EXPECT(one.width() > 150.0f && one.width() < 500.0f);
    // Long lines break; larger text takes more room.
    s.clear();
    s.show("Guard", "The bridge has been closed since the flood, and nobody but the miller knows another way over the river, which he only shows to those who bring him grain from the northern fields before winter comes and the snow closes the pass.", 5.0f);
    const Rect lines = draw();
    NT_EXPECT(lines.width() <= 1920.0f * 0.7f + 1.0f);
    NT_EXPECT(lines.height() > one.height() * 1.6f);
    s.size = 48.0f;
    const Rect large = draw();
    NT_EXPECT(large.height() > lines.height() * 2.5f);
    // Without the box, letters have an outline.
    const u32 with = ui.drawList().quads().size();
    s.background = 0.0f;
    draw();
    NT_EXPECT(ui.drawList().quads().size() > with * 7);
}
