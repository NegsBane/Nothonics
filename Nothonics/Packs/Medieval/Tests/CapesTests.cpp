#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Medieval/Capes.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::medieval;

NT_TEST(Capes, EveryCutAndDesignIsPainted) {
    for (const CapeStyle& style : capeStyles()) {
        const asset::Image cloth = paintCape(style, capeDesigns()[0], 96), lining = paintLining(style, capeDesigns()[0], 96);
        NT_EXPECT(cloth.width == lining.width && cloth.height == lining.height);
        // Cloth at the neck and in the middle, and something is cut away.
        u32 there = 0;
        for (u32 i = 0; i < cloth.width * cloth.height; ++i) there += cloth.pixels[i * 4 + 3] > 127;
        const f32 share = static_cast<f32>(there) / static_cast<f32>(cloth.width * cloth.height);
        NT_EXPECT(share > 0.3f && share < 0.98f);
        const Vec2 places[] = {style.cut.picture(0.5f, 0.02f), style.cut.picture(0.5f, 0.3f)};
        for (const Vec2 at : places) NT_EXPECT(cloth.at(static_cast<u32>(at.x * static_cast<f32>(cloth.width)), static_cast<u32>(at.y * static_cast<f32>(cloth.height)))[3] > 127);
    }
    // No two designs look the same.
    Array<asset::Image> all;
    for (const CapeDesign& design : capeDesigns()) all.push(paintCape(capeStyles()[0], design, 96));
    for (u32 a = 0; a < all.size(); ++a) {
        for (u32 b = a + 1; b < all.size(); ++b) NT_EXPECT(asset::compareImages(all[a], all[b]).changed > 0.02f);
    }
}

NT_TEST(Capes, APictureOnTheBack) {
    asset::Image picture;
    picture.width = 8, picture.height = 8, picture.channels = 3;
    for (u32 i = 0; i < 64; ++i) picture.pixels.pushAll(static_cast<u8>(20), static_cast<u8>(i % 8 < 4 ? 40 : 220), static_cast<u8>(240));
    const CapeStyle& style = capeStyles()[0];
    const asset::Image cloth = paintCape(style, {.name = "", .motif = Motif::Picture, .cloth = 0x802020, .trim = 0}, 128, &picture);
    const Vec2 middle = style.cut.picture(0.5f, 0.48f);
    const u32 y = static_cast<u32>(middle.y * 128.0f), x = static_cast<u32>(middle.x * static_cast<f32>(cloth.width));
    const u8 *const left = cloth.at(x - 8, y), *const right = cloth.at(x + 8, y), *const side = cloth.at(static_cast<u32>(style.cut.picture(0.04f, 0.8f).x * static_cast<f32>(cloth.width)), static_cast<u32>(style.cut.picture(0.04f, 0.8f).y * 128.0f));
    NT_EXPECT(left[2] > 200 && left[1] < 70);
    NT_EXPECT(right[2] > 200 && right[1] > 180);
    NT_EXPECT(side[0] > 100 && side[2] < 60);
    // None yet: only the cloth
    const asset::Image none = paintCape(style, {.name = "", .motif = Motif::Picture, .cloth = 0x802020, .trim = 0}, 128);
    NT_EXPECT(none.at(x, y)[0] > 100);
}

NT_TEST(Capes, CollarsAndClasps) {
    Array<Vec3> line;
    for (u32 i = 0; i < 20; ++i) {
        const f32 a = -1.8f + 3.6f * static_cast<f32>(i) / 19.0f;
        line.push({0.15f * sin(a), 0.2f, 0.09f * cos(a)});
    }
    geometry::Mesh mesh;
    buildCollar(Collar::None, line.span(), mesh);
    NT_EXPECT(mesh.indices.empty());
    const Collar collars[] = {Collar::Rolled, Collar::Fur};
    for (const Collar collar : collars) {
        buildCollar(collar, line.span(), mesh);
        NT_EXPECT(mesh.validate() && mesh.triangleCount() > 500 && mesh.normals.size() == mesh.positions.size());
    }
    buildClasps(line.span(), false, {}, mesh);
    const u32 clasps = mesh.triangleCount();
    buildClasps(line.span(), true, {}, mesh);
    NT_EXPECT(mesh.validate() && mesh.triangleCount() > clasps);
}
