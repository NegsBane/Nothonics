#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/ColorFilter.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::render;

NT_TEST(ColorFilter, MovesWhatIsNotSeenToWhatIs) {
    const ColorVision visions[] = {ColorVision::Protanopia, ColorVision::Deuteranopia, ColorVision::Tritanopia};
    NT_EXPECT(correctColorVision(ColorVision::Normal) * Vec3(0.2f, 0.5f, 0.9f) == Vec3(0.2f, 0.5f, 0.9f));
    for (const ColorVision vision : visions) {
        const Mat3 seen = simulateColorVision(vision), corrected = correctColorVision(vision);
        // Greys stay
        for (f32 grey = 0.0f; grey <= 1.0f; grey += 0.25f) {
            NT_EXPECT(length(seen * Vec3{grey} - Vec3{grey}) < 1e-4f);
            NT_EXPECT(length(corrected * Vec3{grey} - Vec3{grey}) < 1e-4f);
        }
        // Two colors that such a person can hardly tell apart: they differ in what is lost.
        const Vec3 lost = vision == ColorVision::Protanopia ? Vec3{0.25f, -0.03f, 0.0f} : vision == ColorVision::Deuteranopia ? Vec3{0.2f, -0.085f, 0.02f} : Vec3{0.012f, -0.035f, 0.22f};
        const Vec3 a = Vec3{0.5f} + lost, b = Vec3{0.5f} - lost;
        const f32 before = length(seen * a - seen * b), after = length(seen * (corrected * a) - seen * (corrected * b));
        NT_EXPECT(before < 0.35f * length(a - b));
        NT_EXPECT(after > before * 1.5f);
    }
}
