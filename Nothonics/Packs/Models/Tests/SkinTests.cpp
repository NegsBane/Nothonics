#include "../Source/People/Skin.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::models;
using namespace nt::packs::models::skin;

NT_TEST(Skin, DesignsAreDrawnInLayers) {
    Mask mask;
    NT_REQUIRE(drawMask("1f M-25 -25 L25 -25 L25 25 L-25 25 Z;2n M-10 -10 L10 -10 L10 10 L-10 10 Z;0s4 M-50 0 L50 0", 128, false, mask));
    const f32 fine = 0.01f;
    NT_EXPECT_NEAR(mask.sample({0.35f, 0.35f}, fine, false).x, 1.0f, 0.02f);  // the first color
    NT_EXPECT_NEAR(mask.sample({0.1f, 0.1f}, fine, false).y, 1.0f, 0.02f);    // the second one lies over it
    NT_EXPECT_NEAR(mask.sample({0.1f, 0.1f}, fine, false).x, 0.0f, 0.02f);
    NT_EXPECT_NEAR(mask.sample({0.35f, 0.0f}, fine, false).x, 0.0f, 0.02f);   // and a line was taken away
    NT_EXPECT_NEAR(mask.sample({0.8f, 0.5f}, fine, false).x, 0.0f, 0.02f);
    // Half a point of each: smaller copies keep how much there is
    NT_EXPECT_NEAR(mask.sample({0.35f, 0.35f}, 0.1f, false).x, 1.0f, 0.1f);
    Mask wrong;
    NT_EXPECT(!drawMask("1f M0 0 L5", 32, false, wrong) && !drawMask("3f M0 0", 32, false, wrong) && !drawMask("1f L0 0", 32, false, wrong));
    // What goes around meets itself on the other side
    Mask band;
    NT_REQUIRE(drawMask("1s10 M40 0 L60 0", 64, true, band));
    NT_EXPECT_NEAR(band.sample({-0.98f, 0.0f}, 0.02f, true).x, band.sample({0.98f, 0.0f}, 0.02f, true).x, 0.02f);
    NT_EXPECT(band.sample({-0.9f, 0.0f}, 0.02f, true).x > 0.9f);
}

NT_TEST(Skin, PlacesAreMirrored) {
    const char* const names[] = {"cheek", "shoulder", "forearm", "thigh", "foot", "chest", "calf", "hand", "neck"};
    for (const char* const name : names) {
        const u32 right = findPlace(String::format("%sR", name).view()), left = findPlace(String::format("%sL", name).view());
        NT_REQUIRE(right != kNoDesign && left != kNoDesign);
        NT_EXPECT(mirroredPlace(right) == left && mirroredPlace(left) == right);
        for (u8 follows = 0; follows < 3; ++follows) {
            const Spread a = spreadOf(right, follows), b = spreadOf(left, follows);
            NT_EXPECT_NEAR(a.middle.x, -b.middle.x, 1e-5f), NT_EXPECT_NEAR(a.middle.y, b.middle.y, 1e-5f), NT_EXPECT_NEAR(a.middle.z, b.middle.z, 1e-5f);
            NT_EXPECT_NEAR(dot(a.up, a.out), 0.0f, 1e-4f), NT_EXPECT_NEAR(length(a.right), 1.0f, 1e-4f);
        }
    }
    NT_EXPECT(findPlace("chest") != findPlace("chestL") && findPlace("elsewhere") == kNoDesign);
}

NT_TEST(Skin, ColorsOfPackedNumbersAreWhole) {
    // A data URL with a picture of two by one points: red, and half of green
    asset::Image image;
    NT_EXPECT(!pictureIn("nonsense", image) && !pictureIn("data:image/png;base64,AAAA", image));
    asset::Image small;
    small.width = 200, small.height = 100, small.channels = 4, small.pixels.resize(200 * 100 * 4);
    for (u32 i = 0; i < small.pixels.size(); ++i) small.pixels[i] = i % 4 == 0 || i % 4 == 3 ? 255 : 0;
    Array<u8> file;
    asset::encodePng(small, file);
    String url("data:image/png;base64,");
    constexpr char kLetters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (u32 i = 0; i < file.size(); i += 3) {
        const u32 v = static_cast<u32>(file[i]) << 16 | (i + 1 < file.size() ? static_cast<u32>(file[i + 1]) << 8 : 0u) | (i + 2 < file.size() ? static_cast<u32>(file[i + 2]) : 0u);
        for (u32 k = 0; k < 4; ++k) url += i + k > file.size() ? '=' : kLetters[v >> (18 - 6 * k) & 63];
    }
    NT_REQUIRE(pictureIn(url.view(), image));
    NT_EXPECT(image.width == 128 && image.height == 64 && image.pixels[0] == 255 && image.pixels[1] == 0);
}

#if defined(NT_PACK_FOLDER) // there are no files on the Web
namespace {

// The catalog, the designs, and the skin of one body
struct Studied {
    custom::Catalog catalog;
    Designs designs;
    Array<UniquePtr<Layout>> body;
    UniquePtr<Layout> head;
    Marks face;
    bool ready = false;

    Studied() {
        constexpr const char* kFiles[] = {"people", "lists", "general", "body", "face", "hair", "skin", "eyes", "makeup", "deco", "species", "expression", "rules", "presets"};
        for (const char* const name : kFiles) {
            String text;
            if (platform::readTextFile(String::format("%s/Customization/%s.json", NT_PACK_FOLDER, name).cStr(), text) != platform::FileError::None || !catalog.add(text.view())) return;
        }
        catalog.finish();
        String shapes;
        if (platform::readTextFile(String::format("%s/Customization/shapes.json", NT_PACK_FOLDER).cStr(), shapes) != platform::FileError::None || !designs.parse(shapes.view())) return;
        if (!engine.initialize(nullptr)) return;
        if (!library.create(engine)) return;
        constexpr const char* kParts[] = {"People/BodyM", "People/HandsOpenM", "People/HeadM"};
        for (const char* const name : kParts) {
            const asset::AssetHandle<runtime::Model> model = library.load(findKind(name), 1);
            engine.assets().finishLoading();
            if (!model.get()) return;
            const bool isHead = StringView(name).endsWith("HeadM");
            model.get()->forEachSkinnedPart([&](StringView, u32, const geometry::Mesh& mesh, Span<const render::MaterialId>) {
                Array<Stuff> stuff;
                for (const geometry::Submesh& one : mesh.resolvedSubmeshes()) stuff.push(stuffOf(model.get()->materialName(one.material), isHead));
                UniquePtr<Layout> layout = makeUnique<Layout>();
                lay(mesh, stuff.span(), isHead, *layout);
                if (layout->sheet == Sheet::Body) body.push(move(layout));
                else if (layout->sheet == Sheet::Head) head = move(layout);
            });
        }
        Evened evened;
        evened.even(parts().span());
        for (const UniquePtr<Layout>& part : body) evened.apply(*part);
        face.eye = {0.0337f, 0.1129f, -0.0755f};
        for (u32 i = 0; i < 7; ++i) face.lips[i] = {0.0045f * static_cast<f32>(i), 0.047f, -0.11f}, face.lipTop[i] = face.lips[i] + Vec3{0, 0.006f, 0}, face.lipLow[i] = face.lips[i] - Vec3{0, 0.008f, 0};
        for (u32 i = 0; i < 5; ++i) face.brow[i] = {0.013f + 0.011f * static_cast<f32>(i), 0.134f, -0.10f}, face.browHalf[i] = 0.003f;
        face.noseTip = {0, 0.080f, -0.12f}, face.wing = {0.017f, 0.080f, -0.10f}, face.chin = {0, 0.013f, -0.10f};
        ready = body.size() >= 5 && head;
    }
    Plan plan(const char* config) {
        custom::Config c;
        Plan p;
        if (!c.parse(config, catalog)) return p;
        planOf(custom::Traits(catalog, c), &designs, face, p);
        return p;
    }
    Array<const Layout*> parts(bool backwards = false) {
        Array<const Layout*> all;
        for (u32 i = 0; i < body.size(); ++i) all.push(body[backwards ? body.size() - 1 - i : i].get());
        return all;
    }
    void paintBody(const Plan& p, u32 size, asset::Image& color, asset::Image& data, bool backwards = false) {
        Canvas canvas(Sheet::Body, size, parts(backwards).span());
        for (const Layout* const part : parts(backwards)) paint(p, designs, *part, canvas);
        canvas.finish(color, data);
    }
    // The point of the picture that is nearest to a place on the body
    u32 pointAt(Vec3 place, u32 size) {
        f32 best = 9.0f;
        u32 at = 0;
        const Claims claims(parts().span(), size);
        for (const UniquePtr<Layout>& part : body) {
            eachPoint(*part, claims, Within{place, 0.05f}, [&](const Point& q) {
                if (const f32 d = length(q.p - place); d < best) best = d, at = q.at;
            });
        }
        return at;
    }

    runtime::Engine engine;
    ModelLibrary library;
};

} // namespace

NT_TEST(Skin, EveryDesignAndPlaceOfTheCatalogIsThere) {
    Studied s;
    NT_REQUIRE(s.ready);
    String text;
    NT_REQUIRE(platform::readTextFile(String::format("%s/Customization/lists.json", NT_PACK_FOLDER).cStr(), text) == platform::FileError::None);
    JsonDocument lists;
    NT_REQUIRE(lists.parse(text.view()));
    for (const JsonValue& place : lists.root()["lists"]["places"].items()) NT_EXPECT(findPlace(place["id"].asString()) != kNoDesign);
    Array<u64> seen;
    for (const JsonValue& design : lists.root()["lists"]["designs"].items()) {
        const StringView id = design["id"].asString();
        if (id == "own") continue;
        const u32 mark = findMark(id), drawn = s.designs.find(id);
        NT_EXPECT(mark != kNoDesign || drawn != kNoDesign);
        if (drawn == kNoDesign) continue;
        Mask mask;
        String path;
        const Mask& whole = s.designs.mask(drawn, 64);
        f32 much = 0.0f;
        u64 hash = 0;
        for (const u8 v : whole.levels[0].both) much += static_cast<f32>(v) / 255.0f, hash = hash * 31u + v;
        if (much < 12.0f) NT_LOG_ERROR("Skin", "%s is next to nothing", String(id).cStr());
        NT_EXPECT(much >= 12.0f);
        for (const u64 other : seen) NT_EXPECT(other != hash);
        seen.push(hash);
    }
}

NT_TEST(Skin, ChartsDoNotOverlap) {
    Studied s;
    NT_REQUIRE(s.ready);
    Array<u8> taken;
    constexpr u32 kSize = 512;
    taken.resize(kSize * kSize);
    for (u8& t : taken) t = 0;
    u32 twice = 0, all = 0, hidden = 0, triangles = 0;
    for (const UniquePtr<Layout>& part : s.body) {
        for (const Vec2 c : part->charts) NT_EXPECT(c.x >= 0.0f && c.y >= 0.0f && c.x <= 1.0f && c.y <= 1.0f);
        const Layout::Points& points = part->points(kSize);
        for (u32 y = 0; y < points.high; ++y) {
            for (u32 x = 0; x < points.wide; ++x) {
                if (!points.owner[y * points.wide + x]) continue;
                u8& t = taken[(points.y + y) * kSize + points.x + x];
                ++all, twice += t ? 1u : 0u, t = 1;
            }
        }
        for (u32 t = 0; t < part->regions.size(); ++t) {
            if (part->regions[t] == Region::Other) continue;
            const Vec2 m = (part->charts[part->indices[t * 3]] + part->charts[part->indices[t * 3 + 1]] + part->charts[part->indices[t * 3 + 2]]) * (static_cast<f32>(kSize) / 3.0f);
            const u32 owner = points.owner[(static_cast<u32>(m.y) - points.y) * points.wide + static_cast<u32>(m.x) - points.x];
            ++triangles, hidden += owner == 0 ? 1u : 0u;
        }
    }
    // Where two parts meet, both reach a little over the border: one of them gets the point, the same one whatever their order is
    const Claims one(s.parts().span(), kSize), other(s.parts(true).span(), kSize);
    u32 differ = 0;
    for (u32 i = 0; i < one.who.size(); ++i) differ += one.who[i] != other.who[i] ? 1u : 0u;
    NT_EXPECT(differ == 0);
    NT_EXPECT(all > kSize * kSize / 2 && twice < all / 20);
    NT_EXPECT(hidden < triangles / 100);
}

NT_TEST(Skin, ScalesAreAboutAsLargeEverywhere) {
    Studied s;
    NT_REQUIRE(s.ready);
    // How wide and how long one of 48 scales around a limb is, in the space of the model
    Array<f32> sizes;
    f32 whole = 0.0f, odd = 0.0f;
    for (const UniquePtr<Layout>& part : s.body) {
        for (u32 t = 0; t < part->regions.size(); ++t) {
            const Region region = part->regions[t];
            if (region > Region::LegR || (region == Region::Trunk && part->places[part->indices[t * 3]].y < 0.92f)) continue;
            const u32* const i = &part->indices[t * 3];
            const Vec3 a = part->places[i[1]] - part->places[i[0]], b = part->places[i[2]] - part->places[i[0]];
            const Vec2 u = part->tiles[i[1]] - part->tiles[i[0]], v = part->tiles[i[2]] - part->tiles[i[0]];
            const f32 det = u.x * v.y - v.x * u.y, area = 0.5f * length(cross(a, b));
            constexpr f32 kScale = kAround / 96.0f;
            const Vec3 x = (a * v.y - b * u.y) * (kScale / det), y = (b * u.x - a * v.x) * (kScale / det);
            const f32 wide = length(x), high = length(y);
            whole += area;
            const Vec3 m = (part->places[i[0]] + part->places[i[1]] + part->places[i[2]]) * (1.0f / 3.0f);
            const bool bad = abs(det) < 1e-12f || wide > 0.0135f || high > 0.0135f || wide < 0.0030f || high < 0.0030f;
            if (bad) odd += area;
            if (bad && area > 2e-5f) NT_LOG_INFO("Skin", "%u (%.3f %.3f %.3f) %.1f x %.1f mm", static_cast<u32>(region), static_cast<f64>(m.x), static_cast<f64>(m.y), static_cast<f64>(m.z), static_cast<f64>(wide * 1000.0f), static_cast<f64>(high * 1000.0f));
        }
    }
    NT_LOG_INFO("Skin", "odd %.4f of %.4f", static_cast<f64>(odd), static_cast<f64>(whole));
    NT_EXPECT(odd < whole * 0.04f);
}

NT_TEST(Skin, TheSamePersonIsPaintedTheSame) {
    Studied s;
    NT_REQUIRE(s.ready);
    const char* const config = R"({"v":1,"species":"human","sex":"male","seed":71,"set":{"skin.frecklesBody":0.7,"skin.moles":0.5,"skin.veins":0.5,"skin.mud":0.4,"skin.wounds":0.6,"deco.tattoos":[{"design":"rose","place":"chest"},{"design":"skull","place":"forearmR"}]}})";
    asset::Image a, b, c, da, db, dc;
    const Plan plan = s.plan(config);
    const f64 begin = platform::secondsNow();
    s.paintBody(plan, 512, a, da);
    NT_LOG_INFO("Skin", "a body with many marks, 512: %.1f ms on one thread", (platform::secondsNow() - begin) * 1000.0);
    s.paintBody(s.plan(config), 512, b, db, true);
    NT_EXPECT(a.pixels.size() == b.pixels.size() && __builtin_memcmp(a.pixels.data(), b.pixels.data(), a.pixels.size()) == 0);
    NT_EXPECT(da.pixels.size() == db.pixels.size() && __builtin_memcmp(da.pixels.data(), db.pixels.data(), da.pixels.size()) == 0);
    Plan other = plan;
    other.seed = 72;
    s.paintBody(other, 512, c, dc);
    NT_EXPECT(__builtin_memcmp(a.pixels.data(), c.pixels.data(), a.pixels.size()) != 0);
    NT_EXPECT(plan.key(Sheet::Body) == s.plan(config).key(Sheet::Body) && plan.key(Sheet::Body) != other.key(Sheet::Body));
}

NT_TEST(Skin, BitByBitItBecomesTheSamePicture) {
    Studied s;
    NT_REQUIRE(s.ready);
    Plan plan = s.plan(R"({"v":1,"species":"human","sex":"male","seed":1,"set":{"skin.freckles":0.6,"skin.frecklesBody":0.6,"skin.moles":0.4,"skin.wrinkles":0.5,"skin.veins":0.5,"skin.dirt":0.5,"skin.blood":0.5,"skin.wounds":0.5,"skin.patternStyle":"marbled","makeup.shadow":"smoky","makeup.lips":"full","makeup.liner":"cat","deco.tattoos":[{"design":"dragon","place":"back","size":1.2},{"design":"knotwork","place":"upperArmL"}],"makeup.paint":[{"design":"skullFace"}]}})");
    constexpr Strokes::Area kAreas[] = {Strokes::Area::Chest, Strokes::Area::Legs, Strokes::Area::Scalp};
    for (const Strokes::Area area : kAreas) {
        Strokes& hair = plan.strokes.emplace();
        hair.area = area, hair.length = area == Strokes::Area::Scalp ? 0.002f : 0.02f, hair.curl = 0.6f;
    }
    ScalePlan scales;
    scales.cover = 0.7f;
    const Layout* const head[1] = {s.head.get()};
    for (u32 what = 0; what < 3; ++what) {
        const Array<const Layout*> body = s.parts();
        const Span<const Layout* const> parts = what == 1 ? Span<const Layout* const>(head, 1) : body.span();
        const Sheet sheet = what == 1 ? Sheet::Head : Sheet::Body;
        const Plan* const marks = what < 2 ? &plan : nullptr;
        const ScalePlan* const scaled = what < 2 ? nullptr : &scales;
        Easel whole(marks, scaled, s.designs, parts, sheet, 512), bits(marks, scaled, s.designs, parts, sheet, 512);
        f64 longest = 0.0, all = 0.0;
        for (bool done = false; !done;) {
            const f64 begin = platform::secondsNow();
            done = bits.step();
            const f64 took = platform::secondsNow() - begin;
            longest = max(longest, took), all += took;
        }
        whole.whole(); // (after it, so that the designs are drawn bit by bit, too)
        NT_LOG_INFO("Skin", "%s in bits: %.1f ms, the longest one %.2f ms", what == 0 ? "a body" : what == 1 ? "a head" : "scales", all * 1000.0, longest * 1000.0);
        NT_EXPECT(whole.color.pixels.size() == 512u * 512u * 4u && bits.color.pixels.size() == whole.color.pixels.size() && __builtin_memcmp(whole.color.pixels.data(), bits.color.pixels.data(), whole.color.pixels.size()) == 0);
        NT_EXPECT(whole.data.pixels.size() == bits.data.pixels.size() && (whole.data.pixels.empty() || __builtin_memcmp(whole.data.pixels.data(), bits.data.pixels.data(), whole.data.pixels.size()) == 0));
    }
}

NT_TEST(Skin, LaterLayersLieOverEarlierOnes) {
    Studied s;
    NT_REQUIRE(s.ready);
    const auto colorAt = [&](const char* first, const char* second, f32 opacity) {
        const Plan plan = s.plan(String::format(R"({"v":1,"species":"human","sex":"male","seed":1,"set":{"deco.tattoos":[{"design":"bands","place":"chest","size":1,"color":"%s","opacity":1,"faded":0},{"design":"bands","place":"chest","size":1,"color":"%s","opacity":%.1f,"faded":0}]}})", first, second, static_cast<f64>(opacity)).cStr());
        asset::Image color, data;
        s.paintBody(plan, 512, color, data);
        const u8* const p = &color.pixels[s.pointAt({0.02f, 1.345f, -0.12f}, 512) * 4];
        return Vec3{static_cast<f32>(p[0]), static_cast<f32>(p[1]), static_cast<f32>(p[2])};
    };
    const Vec3 blue = colorAt("#ff0000", "#0000ff", 1.0f), red = colorAt("#0000ff", "#ff0000", 1.0f), both = colorAt("#ff0000", "#0000ff", 0.5f);
    NT_EXPECT(blue.z > 200.0f && blue.x < 30.0f && red.x > 200.0f && red.z < 30.0f);
    NT_EXPECT(both.x > 100.0f && both.z > 100.0f);
}

NT_TEST(Skin, TwinsAreMirrorImages) {
    Studied s;
    NT_REQUIRE(s.ready);
    const Plan plan = s.plan(R"({"v":1,"species":"human","sex":"male","seed":1,"set":{"deco.tattoos":[{"design":"anchor","place":"forearmR","size":1.2,"x":0.3,"y":0.2,"turn":20,"twin":true,"faded":0}]}})");
    NT_REQUIRE(plan.stamps.size() == 2);
    NT_EXPECT(plan.stamps[1].place == findPlace("forearmL") && plan.stamps[1].flip && plan.stamps[1].x == -plan.stamps[0].x);
    Canvas canvas(Sheet::Body, 512, s.parts().span());
    for (const UniquePtr<Layout>& part : s.body) paint(plan, s.designs, *part, canvas);
    asset::Image color, data;
    canvas.finish(color, data);
    // The same much of it on both arms, at the same places
    f32 sum[2] = {}, high[2] = {}, far[2] = {};
    for (const UniquePtr<Layout>& part : s.body) {
        eachPoint(*part, canvas.claims(), everything, [&](const Point& q) {
            const f32 a = static_cast<f32>(color.pixels[q.at * 4 + 3]) / 255.0f;
            const u32 side = q.p.x < 0.0f ? 1 : 0;
            sum[side] += a, high[side] += a * q.p.y, far[side] += a * q.p.z;
        });
    }
    NT_EXPECT(sum[0] > 100.0f && abs(sum[0] - sum[1]) < 0.12f * sum[0]);
    NT_EXPECT_NEAR(high[0] / sum[0], high[1] / sum[1], 0.003f), NT_EXPECT_NEAR(far[0] / sum[0], far[1] / sum[1], 0.003f);
}

NT_TEST(Skin, NobodyPaysForWhatTheyDoNotHave) {
    Studied s;
    NT_REQUIRE(s.ready);
    const Plan plain = s.plan(R"({"v":1,"species":"human","sex":"female","seed":5,"set":{"skin.tone":"#855032","skin.blush":1,"skin.oil":1,"skin.sunburn":0.3,"eyes.color":"#2f6b3a","skin.texture":"rough"}})");
    NT_EXPECT(plain.key(Sheet::Body) == 0 && plain.key(Sheet::Head) == 0);
    const Plan face = s.plan(R"({"v":1,"species":"human","sex":"female","seed":5,"set":{"makeup.lips":"full"}})");
    NT_EXPECT(face.key(Sheet::Body) == 0 && face.key(Sheet::Head) != 0);
    const Plan arm = s.plan(R"({"v":1,"species":"human","sex":"female","seed":5,"set":{"deco.tattoos":[{"design":"rose","place":"forearmL"}]}})");
    NT_EXPECT(arm.key(Sheet::Body) != 0 && arm.key(Sheet::Head) == 0);
    // Ink alone needs no second picture
    asset::Image color, data;
    s.paintBody(arm, 256, color, data);
    NT_EXPECT(!color.pixels.empty() && data.pixels.empty());
    // Dragging what is only a number of the material paints nothing anew
    const Plan dull = s.plan(R"({"v":1,"species":"human","sex":"female","seed":5,"set":{"skin.oil":0.7,"skin.sheen":1,"deco.tattoos":[{"design":"rose","place":"forearmL"}]}})");
    NT_EXPECT(dull.key(Sheet::Body) == arm.key(Sheet::Body));
    // Scales: their colors are numbers, too
    custom::Config one, two;
    NT_REQUIRE(one.parse(R"({"v":1,"species":"cinderscale","sex":"male","seed":5,"set":{"skin.scaleColor":"#2c5a7a"}})", s.catalog) && two.parse(R"({"v":1,"species":"cinderscale","sex":"male","seed":5,"set":{"skin.scaleSize":1}})", s.catalog));
    ScalePlan a, b;
    planOf(custom::Traits(s.catalog, one), a), planOf(custom::Traits(s.catalog, two), b);
    NT_EXPECT(a.key(Sheet::Body) != 0 && a.key(Sheet::Body) == b.key(Sheet::Body));
    // At most this much for somebody seen from near: 1024 for the body, 512 for the face, each color and numbers, and scales half as fine
    constexpr u64 kBytes = (1024ull * 1024 * 2 + 512ull * 512 * 2 + 512ull * 512 + 256ull * 256) * 4 * 4 / 3;
    NT_EXPECT(kBytes < 16ull << 20);
}

NT_TEST(Skin, TonesGoWhereTheySay) {
    Studied s;
    NT_REQUIRE(s.ready);
    const auto tone = [&](const char* set) {
        custom::Config c;
        c.parse(String::format(R"({"v":1,"species":"human","sex":"male","seed":1,"set":{"skin.tone":"#cf8f63"%s}})", set).cStr(), s.catalog);
        return toneOf(custom::Traits(s.catalog, c));
    };
    const auto colorful = [](Vec3 c) { return (max(c.x, max(c.y, c.z)) - min(c.x, min(c.y, c.z))) / max(c.x, max(c.y, c.z)); };
    const Vec3 plain = tone(""), wanted = colorFromHex(0xCF8F63).rgb();
    NT_EXPECT(length(plain - wanted) < 0.01f);
    NT_EXPECT(luminance(tone(R"(,"skin.brightness":1)")) > luminance(plain) * 1.3f && luminance(tone(R"(,"skin.brightness":-1)")) < luminance(plain) * 0.7f);
    NT_EXPECT(colorful(tone(R"(,"skin.saturation":-1)")) < colorful(plain) * 0.5f && colorful(tone(R"(,"skin.saturation":1)")) > colorful(plain) * 1.1f);
    NT_EXPECT(luminance(tone(R"(,"skin.tan":1)")) < luminance(plain) * 0.8f);
    const Vec3 pale = tone(R"(,"skin.pale":1)");
    NT_EXPECT(luminance(pale) > luminance(plain) * 1.2f && colorful(pale) < colorful(plain) * 0.6f);
    const Vec3 rosy = tone(R"(,"skin.undertone":"rosy","skin.undertoneStrength":1)"), cool = tone(R"(,"skin.undertone":"cool","skin.undertoneStrength":1)"), olive = tone(R"(,"skin.undertone":"olive","skin.undertoneStrength":1)");
    NT_EXPECT(rosy.x / rosy.y > plain.x / plain.y && cool.z / cool.y > plain.z / plain.y && olive.y / olive.x > plain.y / plain.x);
}
#endif
