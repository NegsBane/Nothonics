#include "../Source/People/FaceShape.h"
#include "../Source/People/Skin.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Packs/Models/Wardrobe.h>
#include <Nothonics/Test/Test.h>

#if defined(NT_PACK_FOLDER) // there are no files on the Web
using namespace nt;
using namespace nt::characters;
using namespace nt::packs;
using namespace nt::runtime;

namespace {
// The catalog of the pack, and somebody from it
struct Folks {
    Engine engine;
    models::Wardrobe wardrobe;
    models::ModelLibrary library;
    const custom::Catalog* catalog = nullptr;
    animation::Skeleton made = makeHumanSkeleton();

    Folks() {
        if (!engine.initialize(nullptr)) return;
        wardrobe.create(engine), library.create(engine);
        engine.assets().finishLoading();
        catalog = wardrobe.catalog();
    }
    ~Folks() { library.clear(), engine.shutdown(); }
    custom::Traits somebody(const char* species, bool female, const char* set = "") const {
        custom::Config config;
        if (!config.parse(String::format("{\"species\": \"%s\", \"sex\": \"%s\", \"seed\": 3, \"set\": {%s}}", species, female ? "female" : "male", set).view(), *catalog)) NT_LOG_ERROR("Test", "This is no configuration: %s", set);
        return custom::Traits(*catalog, config);
    }
    geometry::Mesh head(const custom::Traits& traits, const char* node = "Head") {
        u32 version = 1;
        const String name = String::format("People/%s", models::face::headName(traits, version).cStr());
        const auto model = library.load(models::findKind(name.view()), version);
        engine.assets().finishLoading();
        geometry::Mesh found;
        if (model.get()) model.get()->forEachSkinnedPart([&](StringView part, u32, const geometry::Mesh& mesh, Span<const render::MaterialId>) {
            if (part == StringView(node)) found = mesh;
        });
        return found;
    }
};
constexpr const char* kSpecies[] = {"human", "elf", "dwarf", "halfling", "orc", "gnome", "cinderscale", "fenhorn"};
bool finite(Vec3 p) { return p.x == p.x && p.y == p.y && p.z == p.z && lengthSquared(p) < 100.0f; }

i32 lipOf(const geometry::Mesh& mesh, u32 i) { return mesh.colors.empty() || mesh.colors[i].w > 0.9f ? 0 : mesh.colors[i].w > 0.62f ? 1 : -1; }
// How many triangles look another way than before
u32 turnedOver(const geometry::Mesh& mesh, const Array<Vec3>& after) {
    u32 wrong = 0;
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const u32 a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        const Vec3 was = cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a]), is = cross(after[b] - after[a], after[c] - after[a]);
        wrong += lengthSquared(is) > 1e-16f && dot(was, is) < -0.35f * length(was) * length(is);
    }
    return wrong;
}
} // namespace

// Three faces at least for each race and sex, and everything in its place in all of them
NT_TEST(Faces, AllHeadsKnowWhereTheirFacesAre) {
    Folks folks;
    NT_REQUIRE(folks.catalog != nullptr);
    for (const char* const species : kSpecies) {
        for (u32 sex = 0; sex < 2; ++sex) {
            const bool female = sex == 0;
            u32 version = 1;
            const u32 kind = models::findKind(String::format("People/%s", models::face::headName(folks.somebody(species, female), version).cStr()).view());
            NT_REQUIRE(kind != models::kNoKind);
            NT_EXPECT(models::versionsOf(kind) >= 3);
            for (u32 i = 1; i <= models::versionsOf(kind); ++i) {
                const custom::Traits traits = folks.somebody(species, female, String::format("\"face.head\": \"%u\"", i).cStr());
                models::face::headName(traits, version);
                NT_EXPECT_EQ(version, i);
                const models::face::Face f = models::face::faceOf(traits);
                NT_EXPECT(finite(f.eye) && f.ball > 0.01f && f.lid > f.ball && f.half > 0.01f && f.up[4] > 0.002f && f.low[4] < -0.002f);
                NT_EXPECT(f.eye.x > 0.02f && f.eye.z < -0.04f && f.brow[2].y > f.eye.y && f.eye.y > f.noseTip.y && f.noseBase.y > f.lips[0].y && f.lips[0].y > f.chin.y && f.chin.y > f.chinLow.y);
                NT_EXPECT(f.lipTop[1].y > f.lips[1].y && f.lipLow[1].y < f.lips[1].y && f.lips[6].x > 0.02f && f.crown.y > f.hairline.y && f.back.z > 0.05f && f.ear.x > 0.05f && f.noseTip.z < f.eye.z);
                const geometry::Mesh head = folks.head(traits);
                NT_EXPECT(head.positions.size() > 2000 && head.positions.size() < 6000 && folks.head(traits, "Mouth").positions.size() > 50 && folks.head(traits, "Eyes").positions.size() > 50);
            }
        }
    }
}

// Each slider of the face does something that one sees, and none tears or folds the skin
NT_TEST(Faces, EverySliderMovesTheSkin) {
    Folks folks;
    NT_REQUIRE(folks.catalog != nullptr);
    static constexpr const char* kSome[] = {"human", "orc", "cinderscale"};
    for (const char* const species : kSome) {
        const custom::Traits plain = folks.somebody(species, true);
        const geometry::Mesh head = folks.head(plain);
        NT_REQUIRE(!head.positions.empty());
        for (const custom::Feature& feature : plain.sheet().features) {
            const StringView id = feature.id.view();
            if (!id.startsWith("face.") || feature.kind != custom::Kind::Slider || !feature.available) continue;
            if (id.startsWith("face.ear") || id == "face.browThick" || id == "face.browLength" || id == "face.darkCircles" || id == "face.asymmetry") continue; // others see to them
            f32 most = 0.0f;
            u32 wrong = 0;
            Array<Vec3> ends[2];
            for (u32 end = 0; end < 2; ++end) {
                const models::face::Shaper shaper(folks.somebody(species, true, String::format("\"%s\": %g", feature.id.cStr(), end ? feature.max : feature.min).cStr()), folks.made);
                for (u32 i = 0; i < head.positions.size(); ++i) ends[end].push(shaper.move(head.positions[i], true, lipOf(head, i)));
                wrong = max(wrong, turnedOver(head, ends[end]));
            }
            bool sound = true;
            for (u32 i = 0; i < head.positions.size(); ++i) most = max(most, distance(ends[0][i], ends[1][i])), sound &= finite(ends[0][i]) && finite(ends[1][i]);
            const bool fine = id == "face.foreheadLines" || id == "face.crowsFeet" || id == "face.creases"; // grooves between the points of the net: it is refined for them
            if (most < (fine ? 0.0006f : 0.0016f) || wrong > 14) NT_LOG_ERROR("Test", "%s: %s moves %.2f mm and turns %u triangles over", species, feature.id.cStr(), static_cast<f64>(most) * 1000.0, wrong);
            NT_EXPECT(sound && most >= (fine ? 0.0006f : 0.0016f) && wrong <= 14);
        }
    }
}

// However an eye is shaped and however open it is, the lids lie on its ball, and never in it
NT_TEST(Faces, LidsStayOnTheirEyes) {
    Folks folks;
    NT_REQUIRE(folks.catalog != nullptr);
    static constexpr const char* kSets[] = {"", "\"face.eyeSize\": 1, \"face.eyeWidth\": 1, \"face.eyeHeight\": 1, \"face.eyeOpen\": 1", "\"face.eyeSize\": -1, \"face.eyeWidth\": -1, \"face.eyeHeight\": -1, \"face.eyeOpen\": -1", "\"face.eyeDepth\": 1, \"face.eyeSpacing\": 1, \"face.eyeAngle\": 1, \"face.width\": 1, \"face.headSize\": 1, \"face.asymmetry\": 1",
        "\"face.eyeDepth\": -1, \"face.eyeSpacing\": -1, \"face.eyeAngle\": -1, \"face.cheekbones\": 1, \"face.brow\": 1, \"face.asymmetry\": -1", "\"expression.rest\": \"sleep\"", "\"expression.rest\": \"surprised\", \"expression.strength\": 1", "\"expression.rest\": \"wink\"", "\"face.eyeShape\": \"monolid\"", "\"face.eyeShape\": \"hooded\", \"general.age\": 90"};
    for (const char* const species : kSpecies) {
        for (const char* const set : kSets) {
            const custom::Traits traits = folks.somebody(species, false, set);
            const models::face::Shaper shaper(traits, folks.made);
            const models::face::Face f = models::face::faceOf(traits);
            f32 worst = 0.0f, closed = 1.0f;
            for (f32 side = 1.0f; side > -2.0f; side -= 2.0f) {
                const Vec3 eye = shaper.moveEye({f.eye.x * side, f.eye.y, f.eye.z});
                for (f32 u = -0.9f; u < 0.95f; u += 0.1f) {
                    Vec3 out;
                    const Vec3 up = shaper.lidEdge(u, true, side, out), low = shaper.lidEdge(u, false, side, out);
                    worst = max(worst, max(abs(distance(up, eye) - f.lid * shaper.eyeScale()), abs(distance(low, eye) - f.lid * shaper.eyeScale())));
                    NT_EXPECT(up.y >= low.y - 1e-5f);
                    if (abs(u) < 0.05f) closed = min(closed, distance(up, low));
                }
            }
            if (worst > 0.0004f) NT_LOG_ERROR("Test", "%s with %s: a lid is %.2f mm off its eye", species, set, static_cast<f64>(worst) * 1000.0);
            NT_EXPECT(worst <= 0.0004f);
            if (StringView(set) == "\"expression.rest\": \"sleep\"") NT_EXPECT(closed < 0.0004f);
        }
        // The points of the net around the opening do as the edge does
        const custom::Traits traits = folks.somebody(species, true, "\"face.eyeSize\": 1, \"face.eyeSpacing\": 1, \"face.width\": -1, \"face.length\": 1");
        const models::face::Shaper shaper(traits, folks.made);
        const models::face::Face f = models::face::faceOf(traits);
        const Vec3 eye = shaper.moveEye(f.eye);
        f32 worst = 0.0f;
        for (const Vec3 p : folks.head(traits).positions) {
            // (Only what is before the eye: beside it the nose begins)
            if (p.x > 0.0f && distance(p, f.eye) < f.lid * 1.02f && f.eye.z - p.z > 0.45f * f.lid) worst = max(worst, abs(distance(shaper.move(p, true), eye) - distance(p, f.eye) * shaper.eyeScale()));
        }
        NT_EXPECT(worst < 0.0005f);
    }
}

// All expressions and all choices, on everybody: whole people come out of the wardrobe sound
NT_TEST(Faces, EveryChoiceCanBeWorn) {
    Folks folks;
    NT_REQUIRE(folks.catalog != nullptr);
    u32 dressed = 0;
    f64 spent = 0.0;
    for (const char* const species : kSpecies) {
        const custom::Traits plain = folks.somebody(species, false);
        for (const custom::Feature& feature : plain.sheet().features) {
            const StringView id = feature.id.view();
            const bool mine = id.startsWith("face.") || id.startsWith("expression.") || id.startsWith("species.muzzle") || id == "species.crest" || id.startsWith("eyes.tooth") || id.startsWith("eyes.fang") || id.startsWith("eyes.tusk") || id.startsWith("eyes.tongue") || id == "hair.lashes";
            if (!mine || feature.kind != custom::Kind::Choice || !feature.available || id == "face.head") continue;
            for (const auto& option : feature.options) {
                PersonKit kit;
                FolkLook look;
                look.garment = FolkLook::Garment::None, look.undressed = true;
                const bool teeth = id.startsWith("eyes.");
                folks.wardrobe.dress(look, 5, kit, String::format("{\"species\": \"%s\", \"sex\": \"male\", \"seed\": 3, \"set\": {\"%s\": \"%s\"%s}}", species, feature.id.cStr(), option.id.cStr(), teeth ? ", \"expression.rest\": \"grin\"" : "").view());
                for (u32 i = 0; i < 12 && folks.wardrobe.waiting(); ++i) {
                    folks.engine.assets().finishLoading();
                    const Instant from = Instant::now();
                    folks.wardrobe.update();
                    spent += (Instant::now() - from).milliseconds();
                    folks.engine.update(1.0 / 60.0);
                }
                String problem;
                bool sound = kit.mesh.validate(&problem) && !kit.mesh.positions.empty() && kit.revision == 1;
                for (const Vec3 p : kit.mesh.positions) sound &= finite(p);
                for (const Vec3 n : kit.mesh.normals) sound &= finite(n) && lengthSquared(n) > 0.5f;
                if (!sound) NT_LOG_ERROR("Test", "%s with %s %s: %s", species, feature.id.cStr(), option.id.cStr(), problem.cStr());
                NT_EXPECT(sound);
                folks.wardrobe.release(kit), ++dressed;
            }
        }
    }
    NT_LOG_INFO("Test", "%u people, %.1f ms for each", dressed, spent / dressed);
    NT_EXPECT(dressed > 250);
}

// Where horns, rings and hairlines sit: on the skin of every head, on the side that was asked for, and facing outwards
NT_TEST(Faces, PlacesLieOnTheSkin) {
    Folks folks;
    NT_REQUIRE(folks.catalog != nullptr);
    for (const char* const species : kSpecies) {
        for (u32 sex = 0; sex < 2; ++sex) {
            const custom::Traits traits = folks.somebody(species, sex == 0);
            folks.head(traits); // it has to be there
            FolkLook look;
            PersonKit kit;
            makeFolkBones(look, kit);
            models::Outfit outfit;
            models::Belongings own;
            models::skin::Studio studio(folks.engine);
            models::skin::Sitting sitting(studio, traits);
            const models::Making making{folks.engine, folks.library, traits, look, kit, folks.made, outfit, 1, own, sitting};
            for (u32 place = 0; place <= static_cast<u32>(models::face::Place::Nape); ++place) {
                for (f32 side = 1.0f; side > -2.0f; side -= 2.0f) {
                    models::face::Spot spot;
                    const bool found = models::face::onSkin(making, static_cast<models::face::Place>(place), side, spot);
                    const Vec3 middle{0.0f, 1.68f, 0.0f};
                    const bool right = found && finite(spot.at) && abs(length(spot.out) - 1.0f) < 0.01f && dot(spot.out, spot.at - middle) > 0.0f && spot.at.x * side > -0.004f && finite(models::face::moved(making, spot.at));
                    if (!right) NT_LOG_ERROR("Test", "%s %u: place %u is %s", species, sex, place, found ? "wrong" : "not found");
                    NT_EXPECT(right);
                }
            }
        }
    }
}
#endif
