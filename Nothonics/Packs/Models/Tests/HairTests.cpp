#include "../Source/People/HairLook.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::packs::models;
namespace hair = nt::packs::models::hair;

namespace {
// The catalog as people get it
const custom::Catalog& catalog() {
    static custom::Catalog* const all = [] {
        auto* const made = new custom::Catalog();
#ifdef NT_PACK_FOLDER
        static constexpr const char* kNames0[] = {"people", "lists", "general", "body", "face", "hair", "skin", "eyes", "makeup", "deco", "species", "expression", "rules", "presets"};
        for (const char* const name : kNames0) {
            String text;
            if (platform::readTextFile(String::format(NT_PACK_FOLDER "/Customization/%s.json", name).cStr(), text) == platform::FileError::None) made->add(text.view());
        }
#endif
        made->finish();
        return made;
    }();
    return *all;
}
bool there() { return catalog().find(Name("hair.style")) != custom::kNoFeature; }

custom::Traits somebody(const char* species, const char* sex, StringView set) {
    custom::Config config;
    config.parse(String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"seed\": 5, \"set\": {%s}}", species, sex, String(set).cStr()).view(), catalog());
    return custom::Traits(catalog(), config);
}

struct Woven {
    geometry::Mesh hair, metal;
    Array<hair::Swing> swings;
};
Woven weave(const custom::Traits& traits, bool beard, f32 detail = 1.0f) {
    const hair::Skull skull(traits.female());
    hair::Hairline line;
    line.make(skull, &traits);
    const hair::Styled head = hair::styled(traits, traits.female(), detail, 0, 9.0f), face = hair::bearded(traits, detail);
    Woven woven;
    hair::swingsOf(traits, head, face, skull, line, woven.swings);
    for (u32 i = 0, next = characters::kJointCount; i < woven.swings.size(); ++i) woven.swings[i].first = next, next += woven.swings[i].count;
    hair::Colors colors;
    beard ? colors.beard(traits) : colors.hair(traits);
    hair::Weaver weaver(skull, line, beard ? face.wish : head.wish, {}, woven.swings.span(), [&](const hair::Shade& shade) { return colors.at(shade); }, traits.seed());
    weaver.jewelry = 1;
    if (beard ? face.any : head.any) weaver.weave(beard ? face.style : head.style);
    woven.hair = move(weaver.hair), woven.metal = move(weaver.metal);
    return woven;
}

// Whole, with weights that come to 1, and not inside of the head
void check(test::Context& ntTestContext, const Woven& woven, const custom::Traits& traits, const char* name, u32 most) {
    String error;
    const bool valid = woven.hair.validate(&error);
    if (!valid) NT_LOG_WARNING("Hair", "%s: %s", name, error.cStr());
    NT_EXPECT(valid);
    // What is too short for locks is painted into the skin (HairPaint.cpp)
    const bool painted = (StringView(name) == "stubble" || StringView(name) == "shaved" || StringView(name) == "buzz");
    if (!painted && (woven.hair.triangleCount() <= 20 || woven.hair.triangleCount() > most)) NT_LOG_WARNING("Hair", "%s: %u triangles", name, woven.hair.triangleCount());
    NT_EXPECT((painted || woven.hair.triangleCount() > 20) && woven.hair.triangleCount() <= most);
    if (woven.hair.triangleCount() > most) NT_LOG_WARNING("Hair", "%s has %u triangles", name, woven.hair.triangleCount());
    const hair::Skull skull(traits.female());
    u32 inside = 0, odd = 0, nowhere = 0;
    for (u32 i = 0; i < woven.hair.vertexCount(); ++i) {
        inside += skull.near(woven.hair.positions[i]).away < -0.006f;
        const Vec4 w = woven.hair.weights[i];
        odd += abs(w.x + w.y + w.z + w.w - 1.0f) > 1e-3f || min(min(w.x, w.y), min(w.z, w.w)) < -1e-4f;
        const Vec3 p = woven.hair.positions[i];
        nowhere += !(abs(p.x) < 0.6f && p.y > 0.7f && p.y < 2.1f && abs(p.z) < 0.6f);
    }
    if (inside * 50 > woven.hair.vertexCount() || odd || nowhere) NT_LOG_WARNING("Hair", "%s: %u inside, %u with odd weights, %u far away, of %u", name, inside, odd, nowhere, woven.hair.vertexCount());
    NT_EXPECT(inside * 50 <= woven.hair.vertexCount() && odd == 0 && nowhere == 0);
}
} // namespace

NT_TEST(Hair, EveryStyleIsHair) {
    if (!there()) return; // the files are not beside the program
    const custom::Sheet& sheet = *catalog().sheet(Name("human"), Name("female"));
    const custom::Feature& styles = sheet.features[catalog().find(Name("hair.style"))];
    NT_EXPECT(styles.options.size() >= 36);
    static constexpr const char* kSexs1[] = {"female", "male"};
    for (const char* const sex : kSexs1) {
        for (const custom::Option& style : styles.options) {
            if (style.id == Name("none")) continue;
            const custom::Traits traits = somebody("human", sex, String::format("\"hair.style\": \"%s\"", style.id.cStr()).view());
            NT_EXPECT(traits.is("hair.style", style.id.view()));
            check(ntTestContext, weave(traits, false), traits, style.id.cStr(), 12500);
            check(ntTestContext, weave(traits, false, 0.6f), traits, style.id.cStr(), 5200);
            check(ntTestContext, weave(traits, false, 2.0f), traits, style.id.cStr(), 16000); // looked at from near
        }
    }
}

NT_TEST(Hair, SlidersAtTheirEndsKeepItWhole) {
    if (!there()) return;
    static constexpr const char* kStyles2[] = {"long", "crop", "ponytail", "afro", "braids", "ringlets", "mohawk"};
    for (const char* const style : kStyles2) {
        static constexpr const char* kMores3[] = {"\"hair.length\": 1, \"hair.volume\": 1, \"hair.density\": 1, \"hair.thickness\": -1, \"hair.curly\": 1", "\"hair.length\": -1, \"hair.volume\": -1, \"hair.density\": -1, \"hair.thickness\": 1, \"hair.straight\": 1", "\"hair.bangs\": \"long\", \"hair.parting\": \"zigzag\", \"hair.hairline\": \"mShaped\", \"hair.hairlinePlace\": 1, \"hair.sideburns\": \"locks\", \"hair.texture\": \"frizzy\""};
        for (const char* const more : kMores3) {
            const custom::Traits traits = somebody("human", "female", String::format("\"hair.style\": \"%s\", %s", style, more).view());
            check(ntTestContext, weave(traits, false), traits, style, 15000);
        }
    }
}

NT_TEST(Hair, EveryBeardIsHair) {
    if (!there()) return;
    const custom::Sheet& sheet = *catalog().sheet(Name("dwarf"), Name("male"));
    static constexpr const char* kIds4[] = {"hair.beard", "hair.mustache", "hair.goatee"};
    for (const char* const id : kIds4) {
        for (const custom::Option& style : sheet.features[catalog().find(Name(id))].options) {
            if (style.id == Name("none")) continue;
            const custom::Traits traits = somebody("dwarf", "male", String::format("\"hair.beard\": \"none\", \"hair.mustache\": \"none\", \"%s\": \"%s\"", id, style.id.cStr()).view());
            check(ntTestContext, weave(traits, true), traits, style.id.cStr(), 6500);
        }
    }
    // Jewelry sits in what is braided
    NT_EXPECT(weave(somebody("dwarf", "male", "\"hair.beard\": \"braided\""), true).metal.triangleCount() > 100);
    NT_EXPECT(weave(somebody("dwarf", "male", "\"hair.beard\": \"short\""), true).metal.triangleCount() == 0);
}

NT_TEST(Hair, ColorsAreThoseThatWereChosen) {
    if (!there()) return;
    const auto at = [](StringView set, f32 along, f32 chance = 0.5f, f32 around = 0.0f) {
        hair::Colors colors;
        colors.hair(somebody("human", "female", set));
        return colors.at({along, chance, around, 0.3f, false});
    };
    const Vec3 red = at("\"hair.color\": \"#c02020\"", 0.5f);
    NT_EXPECT(red.x > 4.0f * red.y && red.x > 4.0f * red.z);
    // Blue tips on red hair
    const StringView dipped = "\"hair.color\": \"#c02020\", \"hair.twoColors\": true, \"hair.color2\": \"#2020c0\", \"hair.color2Share\": 0.3";
    NT_EXPECT(at(dipped, 0.2f).x > at(dipped, 0.2f).z && at(dipped, 0.98f).z > at(dipped, 0.98f).x);
    const StringView half = "\"hair.color\": \"#c02020\", \"hair.twoColors\": true, \"hair.color2\": \"#2020c0\", \"hair.color2Share\": 0.5, \"hair.color2Way\": \"half\"";
    NT_EXPECT(at(half, 0.5f, 0.5f, 1.2f).z > at(half, 0.5f, 0.5f, 1.2f).x && at(half, 0.5f, 0.5f, -1.2f).x > at(half, 0.5f, 0.5f, -1.2f).z);
    // From dark roots to light tips
    const StringView ombre = "\"hair.gradient\": 1, \"hair.rootColor\": \"#101010\", \"hair.tipColor\": \"#f0f0f0\"";
    NT_EXPECT(luminance(at(ombre, 1.0f)) > 10.0f * luminance(at(ombre, 0.0f)));
    // The old are gray, lock by lock
    const Vec3 old = at("\"hair.color\": \"#c02020\", \"hair.gray\": 1", 0.5f);
    NT_EXPECT(abs(old.x - old.z) < 0.08f);
    const Vec3 dull = at("\"hair.color\": \"#c02020\", \"hair.saturation\": -1", 0.5f);
    NT_EXPECT(abs(dull.x - dull.z) < 0.01f);
    NT_EXPECT(luminance(at("\"hair.intensity\": 1", 0.5f)) > 2.0f * luminance(at("\"hair.intensity\": -1", 0.5f)));
}

NT_TEST(Hair, LongHairSwingsAndShortHairDoesNot) {
    if (!there()) return;
    const auto joints = [](const Woven& woven) {
        u32 sum = 0;
        for (const hair::Swing& swing : woven.swings) sum += swing.count;
        return sum;
    };
    static constexpr const char* kStyles5[] = {"crop", "short", "bun", "afro", "buzz"};
    for (const char* const style : kStyles5) NT_EXPECT(joints(weave(somebody("human", "male", String::format("\"hair.style\": \"%s\"", style).view()), false)) == 0);
    static constexpr const char* kStyles6[] = {"long", "ponytail", "braid", "braids", "locs", "halfUp"};
    for (const char* const style : kStyles6) {
        const Woven woven = weave(somebody("dwarf", "male", String::format("\"hair.style\": \"%s\", \"hair.beard\": \"wizard\"", style).view()), false);
        NT_EXPECT(joints(woven) >= 4 && joints(woven) <= 8);
        // The ends hang on the last joints, the roots on the head
        u32 swinging = 0, wrong = 0;
        for (u32 i = 0; i < woven.hair.vertexCount(); ++i) {
            f32 much = 0.0f;
            for (u32 k = 0; k < 4; ++k) much += woven.hair.joints[i].index[k] >= characters::kJointCount ? (&woven.hair.weights[i].x)[k] : 0.0f;
            swinging += much > 0.5f;
            wrong += woven.hair.positions[i].y > 1.79f && woven.hair.positions[i].z < 0.05f && much > 0.5f;
        }
        NT_EXPECT(swinging > 100 && wrong == 0);
    }
    NT_EXPECT(joints(weave(somebody("human", "female", "\"hair.style\": \"long\", \"hair.physics\": false"), false)) == 0);
}

NT_TEST(Hair, MakesRoomForHorns) {
    geometry::Mesh mesh;
    const Vec3 horn{0.045f, 1.77f, -0.05f};
    for (i32 x = -8; x <= 8; ++x) {
        for (i32 z = -8; z <= 8; ++z) mesh.positions.push(horn + Vec3{static_cast<f32>(x), 0.0f, static_cast<f32>(z)} * 0.004f);
    }
    const hair::Room room{horn, 0.02f};
    hair::makeRoom(mesh, {&room, 1});
    for (const Vec3 p : mesh.positions) {
        const Vec3 out = normalize(horn - hair::Skull::kMiddle), from = p - horn;
        NT_EXPECT(length(from - out * dot(from, out)) > 0.0165f);
    }
}

NT_TEST(Hair, SkinKnowsWhereStubbleIs) {
    if (!there()) return;
    Vec3 color;
    const custom::Traits rough = somebody("human", "male", "\"hair.beard\": \"stubble\", \"hair.chestHair\": 1"), smooth = somebody("human", "female", "\"hair.chestHair\": 0");
    NT_EXPECT(hair::stubbleAt(rough, {0.0f, 1.59f, -0.10f}, color) > 0.3f);
    NT_EXPECT(hair::stubbleAt(rough, {0.0f, 1.70f, -0.11f}, color) == 0.0f); // not on the forehead
    NT_EXPECT(hair::stubbleAt(smooth, {0.0f, 1.59f, -0.10f}, color) == 0.0f);
    NT_EXPECT(hair::stubbleAt(somebody("human", "male", "\"hair.style\": \"shaved\""), {0.0f, 1.80f, 0.0f}, color) > 0.3f);
    NT_EXPECT(hair::fineAt(rough, {0.05f, 1.34f, -0.12f}, {0, 0, -1}).density > 0.4f && hair::fineAt(smooth, {0.05f, 1.34f, -0.12f}, {0, 0, -1}).density == 0.0f);
}
