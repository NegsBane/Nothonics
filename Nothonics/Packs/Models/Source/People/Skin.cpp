#include "Skin.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Assets.h>

#include "PersonEye.material.h"
#include "PersonSkin.material.h"

#include "Head.h"

namespace nt::packs::models::skin {

namespace {

Vec3 linearOf(u32 color) { return colorFromHex(color).rgb(); }
Vec3 times(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
Vec3 blend(Vec3 a, Vec3 b, f32 t) { return a + (b - a) * t; }
u32 hexOf(Vec3 linear) {
    const Vec3 c = linearToSrgb(Vec3{saturate(linear.x), saturate(linear.y), saturate(linear.z)});
    return static_cast<u32>(c.x * 255.0f + 0.5f) << 16 | static_cast<u32>(c.y * 255.0f + 0.5f) << 8 | static_cast<u32>(c.z * 255.0f + 0.5f);
}
// Three numbers from 0 to 1 in one, exact to a 255th (three() in the shaders)
f32 pack(f32 a, f32 b, f32 c) { return static_cast<f32>(static_cast<u32>(saturate(a) * 255.0f + 0.5f) << 16 | static_cast<u32>(saturate(b) * 255.0f + 0.5f) << 8 | static_cast<u32>(saturate(c) * 255.0f + 0.5f)); }

template <u32 N>
u32 among(StringView choice, const char* const (&all)[N]) {
    for (u32 i = 0; i < N; ++i) {
        if (choice == all[i]) return i;
    }
    return 0;
}

// Colors by lightness, and how far they are from gray towards red and towards yellow (Oklab)
Vec3 toLab(Vec3 c) {
    const f32 l = pow(max(0.4122215f * c.x + 0.5363325f * c.y + 0.0514460f * c.z, 0.0f), 1.0f / 3.0f), m = pow(max(0.2119035f * c.x + 0.6806995f * c.y + 0.1073970f * c.z, 0.0f), 1.0f / 3.0f), s = pow(max(0.0883025f * c.x + 0.2817188f * c.y + 0.6299787f * c.z, 0.0f), 1.0f / 3.0f);
    return {0.2104543f * l + 0.7936178f * m - 0.0040721f * s, 1.9779985f * l - 2.4285922f * m + 0.4505937f * s, 0.0259040f * l + 0.7827718f * m - 0.8086758f * s};
}
Vec3 fromLab(Vec3 c) {
    f32 l = c.x + 0.3963378f * c.y + 0.2158038f * c.z, m = c.x - 0.1055613f * c.y - 0.0638542f * c.z, s = c.x - 0.0894842f * c.y - 1.2914855f * c.z;
    l = l * l * l, m = m * m * m, s = s * s * s;
    const Vec3 rgb{4.0767417f * l - 3.3077116f * m + 0.2309699f * s, -1.2684380f * l + 2.6097574f * m - 0.3413194f * s, -0.0041961f * l - 0.7034186f * m + 1.7076147f * s};
    return {saturate(rgb.x), saturate(rgb.y), saturate(rgb.z)};
}

// So many scales on one of the tile (SkinChart.h)
f32 scalesOn(const custom::Traits& traits) { return 8.0f * floor(12.0f * exp(-0.69f * traits.number("skin.scaleSize")) + 0.5f) / kAround; }

// What the pictures of skin are on the average: a color is multiplied with them
constexpr Vec3 kUsualSkin{0.76f, 0.70f, 0.66f};

} // namespace

// --- From the configuration -----------------------------------------------------------------------------------------------------

Vec3 toneOf(const custom::Traits& traits) {
    if (traits.isSpecies("cinderscale")) return blend(linearOf(traits.color("skin.scaleColor")), linearOf(traits.color("skin.scaleBelly")), 0.45f) * 0.85f;
    Vec3 c = toLab(linearOf(traits.color("skin.tone")));
    static constexpr const char* kUnder[] = {"neutral", "warm", "cool", "golden", "rosy", "olive"};
    static constexpr Vec2 kWay[] = {{0, 0}, {0.012f, 0.030f}, {0.004f, -0.034f}, {0.000f, 0.044f}, {0.036f, 0.004f}, {-0.030f, 0.026f}};
    const Vec2 under = kWay[among(traits.choice("skin.undertone"), kUnder)] * (traits.number("skin.undertoneStrength") * 0.8f);
    c.y += under.x, c.z += under.y;
    const f32 bright = traits.number("skin.brightness");
    c.x += bright * (bright > 0.0f ? min(0.16f, (1.0f - c.x) * 0.75f) : 0.20f * c.x);
    const f32 rich = traits.number("skin.saturation"), much = rich < 0.0f ? 1.0f + 0.85f * rich : 1.0f + 0.80f * rich;
    c.y *= much, c.z *= much;
    if (const f32 tan = traits.number("skin.tan"); tan > 0.0f) c.x -= tan * 0.17f * smoothstep(0.20f, 0.60f, c.x), c.y += tan * 0.018f, c.z += tan * 0.026f;
    if (const f32 pale = traits.number("skin.pale"); pale > 0.0f) c.x += (0.93f - c.x) * 0.42f * pale, c.y *= 1.0f - 0.72f * pale, c.z *= 1.0f - 0.62f * pale;
    return fromLab(c);
}

Vec3 complexion(const custom::Traits& traits, Vec3 p, Vec3 n, Region region) {
    const f32 blush = traits.number("skin.blush"), burn = traits.number("skin.sunburn"), ruddy = traits.number("skin.ruddy");
    if (region == Region::Other) return {1, 1, 1};
    const f32 x = abs(p.x);
    const auto ball = [&](Vec3 middle, f32 wide, f32 high, f32 deep) {
        const Vec3 d{(x - middle.x) / wide, (p.y - middle.y) / high, (p.z - middle.z) / deep};
        return exp(-dot(d, d));
    };
    const bool head = region == Region::Head, ear = region == Region::EarL || region == Region::EarR, trunk = region == Region::Trunk, arm = region == Region::ArmL || region == Region::ArmR, hand = region == Region::HandL || region == Region::HandR, leg = region == Region::LegL || region == Region::LegR, foot = region == Region::FootL || region == Region::FootR;
    f32 cheek = 0.0f, nose = 0.0f;
    if (head) cheek = ball({0.042f, 1.654f, -0.076f}, 0.020f, 0.015f, 0.034f), nose = ball({0.0f, 1.652f, -0.116f}, 0.012f, 0.012f, 0.018f);
    f32 red = 0.0f;
    if (blush > 0.0f) red += blush * (1.0f * cheek + 0.45f * nose + (ear ? 0.75f : 0.0f) + 0.30f * blush * (head || trunk ? ball({0.0f, 1.47f, -0.07f}, 0.13f, 0.085f, 0.12f) : 0.0f) + (head ? 0.14f * blush * smoothstep(0.02f, -0.05f, p.z) : 0.0f));
    if (ruddy > 0.0f) {
        const f32 joint = hand ? 0.45f * smoothstep(0.0f, 0.6f, dot(n, mirrored(kArm.out, p.x < 0.0f))) : arm ? 0.55f * ball({0.408f, 1.25f, 0.045f}, 0.04f, 0.04f, 0.05f) : leg ? 0.65f * ball({0.146f, 0.50f, -0.05f}, 0.05f, 0.05f, 0.05f) : 0.0f;
        red += ruddy * (0.95f * cheek + 1.25f * nose + (ear ? 0.65f : 0.0f) + 0.20f * (head ? ball({0.0f, 1.598f, -0.10f}, 0.02f, 0.015f, 0.03f) : 0.0f) + joint);
    }
    if (burn > 0.0f) { // from above, and most where one is nearest to the sun
        const f32 up = smoothstep(-0.35f, 0.55f, n.y);
        const f32 w = head ? p.y < 1.56f ? 0.45f + 0.4f * smoothstep(-0.2f, 0.4f, n.z) : 0.35f + 0.9f * nose + 0.55f * cheek + 0.45f * ball({0.0f, 1.735f, -0.09f}, 0.05f, 0.022f, 0.05f) + 0.3f * smoothstep(1.76f, 1.80f, p.y) : ear ? 1.0f : trunk ? smoothstep(1.24f, 1.40f, p.y) * (0.45f + 0.75f * up) : arm ? 0.30f + 0.60f * smoothstep(-0.2f, 0.6f, dot(n, mirrored(kArm.out, p.x < 0.0f))) : hand ? 0.40f * smoothstep(0.0f, 0.6f, dot(n, mirrored(kArm.out, p.x < 0.0f))) : leg ? 0.32f * smoothstep(0.3f, -0.5f, n.z) : 0.15f;
        red += burn * w * 1.05f;
    }
    red = 1.35f * (1.0f - exp(-red)); // never more than red
    Vec3 c{1.0f - 0.03f * red, exp(-0.80f * red), exp(-0.88f * red)};
    // What is alive is not one color all over: blood shows at ears, knuckles, elbows and knees, and the belly and the inner sides of
    // the arms, which see no sun, are lighter than the rest. Most on orcs, whose green is dull without it; cool and violet on fenhorns
    const bool orc = traits.isSpecies("orc"), fenhorn = traits.isSpecies("fenhorn");
    if (traits.isSpecies("cinderscale")) return c;
    const Vec3 outwards = mirrored(arm || hand ? kArm.out : kLeg.out, p.x < 0.0f);
    f32 blood = ear ? 1.0f : hand ? 0.55f * smoothstep(0.0f, 0.6f, dot(n, outwards)) : arm ? 0.50f * ball({0.408f, 1.25f, 0.045f}, 0.035f, 0.035f, 0.05f) : leg ? 0.40f * ball({0.146f, 0.50f, -0.05f}, 0.045f, 0.045f, 0.05f) : 0.0f;
    if (head && (orc || fenhorn)) blood = 0.55f * ball({0.0f, 1.659f, -0.116f}, 0.014f, 0.014f, 0.022f) + 0.40f * ball({0.034f, 1.690f, -0.075f}, 0.022f, 0.012f, 0.030f);
    const f32 much = (orc ? 0.55f : fenhorn ? 0.45f : 0.22f) * blood;
    const Vec3 warm = orc ? Vec3{1.06f, 0.66f, 0.62f} : fenhorn ? Vec3{1.0f, 0.68f, 0.84f} : Vec3{1.0f, 0.74f, 0.70f};
    c = times(c, blend(Vec3{1, 1, 1}, warm, much));
    f32 covered = 1.0f; // 0: as light as it gets
    if (trunk) covered = smoothstep(0.35f, -0.55f, -n.z) * 0.9f + 0.1f * smoothstep(1.30f, 1.42f, p.y);
    else if (arm || leg) covered = smoothstep(-0.75f, 0.25f, dot(n, outwards));
    else if (head || ear || hand || foot) covered = 0.55f;
    const f32 dark = (orc ? 0.16f : fenhorn ? 0.12f : 0.07f) * covered;
    return times(c, {1.0f - dark, 1.0f - dark * (orc ? 0.85f : 1.0f), 1.0f - dark * (fenhorn ? 0.5f : 1.1f)});
}

void planOf(const custom::Traits& traits, const Designs* designs, const Marks& face, Plan& plan) {
    plan.seed = traits.seed(), plan.female = traits.female(), plan.scaly = traits.isSpecies("cinderscale"), plan.face = face;
    plan.tone = times(toneOf(traits), kUsualSkin);
    if (plan.scaly) plan.tone = linearOf(traits.color("skin.scaleColor")) * 0.8f;
    const auto n = [&](const char* id) { return traits.number(id); };
    const f32 aged = traits.aged();
    plan.freckles = n("skin.freckles"), plan.frecklesBody = n("skin.frecklesBody"), plan.moles = n("skin.moles"), plan.stretch = n("skin.stretchMarks"), plan.blemishes = n("skin.blemishes"), plan.acne = n("skin.acne"), plan.circles = plan.scaly ? 0.0f : n("face.darkCircles");
    // Both come by themselves, late
    plan.wrinkles = max(n("skin.wrinkles"), 0.85f * smoothstep(0.42f, 1.0f, aged)), plan.ageSpots = max(n("skin.ageSpots"), 0.60f * smoothstep(0.62f, 1.0f, aged));
    if (plan.scaly) plan.wrinkles = n("skin.wrinkles"), plan.ageSpots = n("skin.ageSpots");
    plan.discoloration = n("skin.discoloration"), plan.discolorationColor = traits.color("skin.discolorationColor"), plan.veins = n("skin.veins"), plan.sunDamage = n("skin.sunDamage"), plan.sunburn = n("skin.sunburn");
    plan.dirt = n("skin.dirt"), plan.mud = n("skin.mud"), plan.sweat = n("skin.sweat"), plan.bruises = n("skin.bruises"), plan.wounds = n("skin.wounds"), plan.blood = n("skin.blood"), plan.soot = n("skin.soot");
    static constexpr const char* kPatterns[] = {"none", "veined", "marbled", "flames", "cracks", "stars", "runic", "stripes", "spots"};
    plan.pattern = among(traits.choice("skin.patternStyle"), kPatterns);
    if (plan.pattern) plan.patternColor = traits.color("skin.patternColor"), plan.patternMuch = n("skin.patternStrength"), plan.patternGlow = n("skin.patternGlow"), plan.patternGlowColor = traits.color("skin.patternGlowColor");
    plan.scaleCount = scalesOn(traits), plan.corruption = n("skin.corruption"), plan.corruptionColor = traits.color("skin.corruptionColor");
    static constexpr const char* kMarkings[] = {"none", "lines", "circuits", "whorls", "scales", "ribs", "constellation"};
    static constexpr const char* kMotions[] = {"none", "pulse", "flow", "flicker", "breathe"};
    plan.marks = among(traits.choice("species.markStyle"), kMarkings);
    if (plan.marks) plan.marksColor = traits.color("species.markColor"), plan.marksMuch = n("species.markStrength"), plan.marksMotion = among(traits.choice("species.markMotion"), kMotions);

    Makeup& m = plan.makeup;
    static constexpr const char* kFoundation[] = {"none", "light", "medium", "full", "contour", "porcelain"};
    static constexpr const char* kBlush[] = {"none", "cheeks", "cheekbones", "draped", "nose", "doll"};
    static constexpr const char* kShadow[] = {"none", "natural", "smoky", "cutCrease", "winged", "halo", "gradient", "wide", "under"};
    static constexpr const char* kLiner[] = {"none", "thin", "thick", "winged", "cat", "both", "kohl", "egyptian"};
    static constexpr const char* kMascara[] = {"none", "natural", "full", "doll", "clumped", "run"};
    static constexpr const char* kLips[] = {"none", "natural", "full", "matte", "ombre", "center", "line", "lined"};
    static constexpr const char* kBrows[] = {"none", "filled", "sharp", "feathered", "bleached", "jeweled"};
    static constexpr const char* kScales[] = {"none", "accents", "edges", "rows", "crest", "mask"};
    // Intensity says how strong the color is that was put on, opacity how much of the skin it hides: both together are how much there is
    const auto much = [&](const char* strength, const char* opacity) { return (0.25f + 0.75f * n(strength)) * n(opacity) * (n(strength) > 0.0f ? 1.0f : 0.0f); };
    m.foundation = among(traits.choice("makeup.foundation"), kFoundation), m.blush = among(traits.choice("makeup.blush"), kBlush), m.shadow = among(traits.choice("makeup.shadow"), kShadow), m.liner = among(traits.choice("makeup.liner"), kLiner);
    m.mascara = among(traits.choice("makeup.mascara"), kMascara), m.lips = among(traits.choice("makeup.lips"), kLips), m.brows = among(traits.choice("makeup.brows"), kBrows), m.scale = among(traits.choice("makeup.scalePaint"), kScales);
    if (m.foundation) m.foundationColor = traits.color("makeup.foundationColor"), m.foundationMuch = much("makeup.foundationStrength", "makeup.foundationOpacity");
    if (m.blush) m.blushColor = traits.color("makeup.blushColor"), m.blushMuch = much("makeup.blushStrength", "makeup.blushOpacity"), m.blushSize = n("makeup.blushSize");
    if (m.shadow) m.shadowColor = traits.color("makeup.shadowColor"), m.shadowColor2 = traits.color("makeup.shadowColor2"), m.shadowMuch = much("makeup.shadowStrength", "makeup.shadowOpacity"), m.shadowShine = n("makeup.shadowShine"), m.shadowSize = n("makeup.shadowSize");
    if (m.liner) m.linerColor = traits.color("makeup.linerColor"), m.linerMuch = much("makeup.linerStrength", "makeup.linerOpacity"), m.linerSize = n("makeup.linerSize");
    if (m.mascara) m.mascaraColor = traits.color("makeup.mascaraColor"), m.mascaraMuch = much("makeup.mascaraStrength", "makeup.mascaraOpacity");
    if (m.lips) m.lipsColor = traits.color("makeup.lipsColor"), m.lipsColor2 = traits.color("makeup.lipsColor2"), m.lipsMuch = much("makeup.lipsStrength", "makeup.lipsOpacity");
    m.gloss = n("makeup.gloss"), m.lipTone = n("makeup.lipTone");
    if (m.brows) m.browsColor = traits.color("makeup.browsColor"), m.browsMuch = much("makeup.browsStrength", "makeup.browsOpacity");
    if (m.scale) m.scaleColor = traits.color("makeup.scalePaintColor"), m.scaleMuch = n("makeup.scalePaintStrength"), m.scaleShine = n("makeup.scalePaintShine");

    // Layers with designs. One that is on both sides is two
    const auto layers = [&](const char* id, Stamp::Manner manner) {
        for (const custom::Layer& layer : traits.layers(id)) {
            Stamp s;
            const StringView design = textOf(layer, "design");
            s.manner = manner;
            s.place = manner == Stamp::Manner::Face ? findPlace("wholeFace") : findPlace(textOf(layer, "place"));
            if (s.place == kNoDesign) continue;
            if (manner == Stamp::Manner::Mark) {
                s.mark = findMark(design);
                if (s.mark == kNoDesign) continue;
            }
            s.design = designs ? designs->find(design) : kNoDesign;
            if (design == "own") {
                const u32 picture = plan.pictures.size();
                asset::Image image;
                if (!pictureIn(textOf(layer, "picture"), image)) continue;
                const StringView text = textOf(layer, "picture");
                plan.pictures.push(move(image)), plan.pictureIds.push(hash64(text.data(), text.size()));
                s.picture = picture;
            }
            s.x = numberOf(layer, "x"), s.y = numberOf(layer, "y"), s.size = numberOf(layer, "size", 1.0f), s.turn = numberOf(layer, "turn") * kDegreesToRadians;
            const StringView follows = textOf(layer, "upright");
            s.follows = follows == "limb" ? 1 : follows == "across" ? 2 : 0;
            s.flip = numberOf(layer, "flip") != 0.0f;
            s.color = colorOf(layer, "color"), s.color2 = manner == Stamp::Manner::Ink ? s.color : colorOf(layer, "color2");
            if (manner == Stamp::Manner::Ink) { // the second tone of a tattoo is a lighter one of the same ink
                const Vec3 c = linearOf(s.color);
                s.color2 = hexOf(blend(c, plan.tone, 0.45f));
            }
            s.opacity = numberOf(layer, "opacity", 1.0f), s.faded = numberOf(layer, "faded"), s.worn = numberOf(layer, "worn"), s.raised = manner == Stamp::Manner::Mark ? numberOf(layer, "depth") : numberOf(layer, "raised"), s.glow = numberOf(layer, "glow");
            const StringView pulse = textOf(layer, "pulse");
            s.motion = static_cast<u8>(pulse == "pulse" ? 1 : pulse == "flow" ? 2 : pulse == "flicker" ? 3 : 0);
            if (design.startsWith("scar") && manner == Stamp::Manner::Paint) s.carved = true, s.raised = max(s.raised, 0.45f);
            const bool twin = numberOf(layer, "twin") != 0.0f;
            plan.stamps.push(s);
            if (!twin) continue;
            const Place& place = placeOf(s.place);
            const bool middle = place.out.x == 0.0f && place.axis.x == 0.0f;
            if (!middle) s.place = mirroredPlace(s.place);
            s.x = -s.x, s.turn = -s.turn, s.flip = !s.flip;
            plan.stamps.push(s);
        }
    };
    layers("skin.marks", Stamp::Manner::Mark), layers("deco.tattoos", Stamp::Manner::Ink), layers("deco.paint", Stamp::Manner::Paint), layers("makeup.paint", Stamp::Manner::Face);
}

bool pictureIn(StringView url, asset::Image& image) {
    const usize comma = url.find(',');
    if (!url.startsWith("data:") || comma == StringView::kNotFound || url.size() > 200000) return false;
    Array<u8> bytes;
    u32 bits = 0, have = 0;
    for (const char c : url.substr(comma + 1)) {
        const i32 v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1;
        if (v < 0) continue;
        bits = bits << 6 | static_cast<u32>(v), have += 6;
        if (have >= 8) have -= 8, bytes.push(static_cast<u8>(bits >> have & 255u));
    }
    if (!asset::decodeImage(bytes.span(), image) || image.width == 0 || image.height == 0) return false;
    asset::convertImage(image, 4);
    if (image.width > 128 || image.height > 128) {
        const f32 by = 128.0f / static_cast<f32>(max(image.width, image.height));
        asset::Image small;
        asset::resizeImage(image, max(static_cast<u32>(static_cast<f32>(image.width) * by), 1u), max(static_cast<u32>(static_cast<f32>(image.height) * by), 1u), true, small);
        image = move(small);
    }
    return true;
}

void planOf(const custom::Traits& traits, ScalePlan& plan) {
    const auto n = [&](const char* id) { return traits.number(id); };
    plan.seed = traits.seed(), plan.dragon = traits.isSpecies("cinderscale");
    plan.cover = n("skin.scales"), plan.head = n("skin.scalesHead"), plan.chest = n("skin.scalesChest"), plan.back = n("skin.scalesBack"), plan.arms = n("skin.scalesArms"), plan.legs = n("skin.scalesLegs"), plan.hands = n("skin.scalesHands"), plan.face = n("species.faceScales");
    static constexpr const char* kPatterns[] = {"plain", "banded", "spotted", "mottled", "striped", "saddled", "diamond", "gradient"};
    plan.pattern = among(traits.choice("skin.scalePattern"), kPatterns);
}

Marks marksOf(const Making& making) {
    const face::Face known = face::faceOf(making.traits);
    Marks m;
    m.eye = known.eye - kHeadJoint, m.ball = known.ball, m.lid = known.lid, m.half = known.half, m.tilt = known.tilt, m.out = known.out;
    for (u32 i = 0; i < 9; ++i) m.up[i] = known.up[i], m.low[i] = known.low[i];
    for (u32 i = 0; i < 5; ++i) m.brow[i] = known.brow[i] - kHeadJoint, m.browHalf[i] = known.browHalf[i];
    for (u32 i = 0; i < 7; ++i) m.lips[i] = known.lips[i] - kHeadJoint, m.lipTop[i] = known.lipTop[i] - kHeadJoint, m.lipLow[i] = known.lipLow[i] - kHeadJoint;
    m.noseTip = known.noseTip - kHeadJoint, m.wing = known.wing - kHeadJoint, m.chin = known.chin - kHeadJoint;
    return m;
}

// --- The studio -----------------------------------------------------------------------------------------------------------------

struct Studio::Known {
    u64 key, used;
    Layout layout;
};

struct Studio::Picture {
    u64 key = 0;
    Sheet sheet = Sheet::None;
    u32 size = 0, users = 0;
    bool scales = false, ready = false;
    render::TextureId color = render::kNoTexture, data = render::kNoTexture;
    u64 bytes = 0;
    // While it is painted
    struct Work {
        Plan plan;
        ScalePlan scale;
        UniquePtr<Easel> easel;
        f64 seconds = 0.0;
        bool finished = false; // (without threads)
        jobs::Counter done;
    };
    UniquePtr<Work> work;
};

// The materials of one person. They stay when the person is dressed anew: only what they show changes
struct Studio::Worn {
    static constexpr u32 kNone = 0xFFFFFFFFu;
    struct Look {
        render::MaterialId id = render::kInvalidId;
        asset::AssetHandle<runtime::RenderMaterial> base; // whose pictures it has
        String from;
        render::MaterialDesc desc;    // its own numbers
        u32 marks = kNone, scales = kNone;     // that it should have
        u32 oldMarks = kNone, oldScales = kNone; // that it shows until they are painted
        bool dirty = false, used = false, scaly = false;
    };
    // What should be painted, as it was asked for last
    struct Ask {
        Plan plan;
        ScalePlan scales;
        Array<const Layout*> bodyParts, headParts;
        u32 bodySize, headSize;
        bool body, belly, head; // which of them are there
        bool draft;             // it will be something else soon: half as fine is enough, and the rest comes when it stays
        bool begun = false;
    };
    const characters::PersonKit* kit = nullptr;
    Look body, head, eye, belly; // belly: what others make that is all belly, as the lower side of a tail
    UniquePtr<Ask> ask;
    f64 asked = -10.0; // seconds
};

Studio::Studio(runtime::Engine& engine) : m_engine(engine) {
    m_shapes = engine.assets().load<CatalogText>("Customization/shapes.json");
    if (engine.headless()) return;
    m_skin = engine.renderer().addMaterialShader(kPersonSkinMaterial, "Person's skin"), m_eye = engine.renderer().addMaterialShader(kPersonEyeMaterial, "Person's eyes");
}
Studio::~Studio() {
    for (const UniquePtr<Picture>& one : m_leaving) one->work->easel->stop();
    for (const UniquePtr<Picture>& one : m_pictures) {
        if (one && one->work) one->work->easel->stop(), jobs::waitForCounter(one->work->done);
    }
    for (const UniquePtr<Picture>& one : m_leaving) jobs::waitForCounter(one->work->done);
}

void Studio::extend(StringView json) {
    m_additions.push(String(json));
    if (m_drawable) m_designs.parse(json);
}

namespace {
u64 bodyOf(StringView kind, u32 version) { return hashCombine(hash64(kind.data(), kind.size()), version); }
} // namespace

const Evened* Studio::evened(const Part& part) const {
    for (const UniquePtr<Whole>& one : m_wholes) {
        if (one->body == bodyOf(part.kind, part.version)) return &one->evened;
    }
    return nullptr;
}

bool prepare(const Making& making, StringView kind, u32 version, const runtime::Model& model) {
    if (!kind.startsWith("Body")) return true;
    Studio& studio = making.sitting.studio;
    Studio::Whole* whole = nullptr;
    for (const UniquePtr<Studio::Whole>& one : studio.m_wholes) {
        if (one->body == bodyOf(kind, version)) whole = one.get();
    }
    if (!whole) {
        studio.m_wholes.push(makeUnique<Studio::Whole>());
        whole = studio.m_wholes.back().get(), whole->body = bodyOf(kind, version);
        model.forEachSkinnedPart([&](StringView, u32, const geometry::Mesh& mesh, Span<const render::MaterialId>) {
            Array<Stuff> stuff;
            const Array<geometry::Submesh> all = mesh.resolvedSubmeshes();
            for (const geometry::Submesh& one : all) stuff.push(stuffOf(model.materialName(one.material), false));
            whole->parts.push(makeUnique<Layout>());
            lay(mesh, stuff.span(), false, *whole->parts.back());
            for (u32 i = 0; i < all.size(); ++i) {
                for (u32 k = all[i].firstIndex; stuff[i] == Stuff::None && k < all[i].firstIndex + all[i].indexCount; ++k) whole->cloth.push(mesh.positions[mesh.indices[k]]);
            }
        });
        return false;
    }
    if (whole->parts.empty()) return true;
    Array<const Layout*> parts;
    for (const UniquePtr<Layout>& one : whole->parts) parts.push(one.get());
    if (whole->covered == 0) whole->evened.even(parts.span());
    else if (!whole->cloth.empty()) whole->evened.cover(parts.span().subspan(whole->covered - 1, 1), whole->cloth.span());
    if (++whole->covered <= parts.size()) return false;
    whole->parts.clear(), whole->cloth.clear();
    return true;
}

const Layout& Studio::layout(u64 key, const geometry::Mesh& mesh, Span<const Stuff> stuff, bool head, const Evened* evened) {
    for (const UniquePtr<Known>& one : m_known) {
        if (one->key == key) return one->used = ++m_uses, one->layout;
    }
    // Ears that somebody is trying out come and go: the oldest of too many are let go, when nobody paints
    bool needed = !m_leaving.empty() || use().painting > 0;
    for (const UniquePtr<Worn>& one : m_worn) needed = needed || one->ask;
    if (m_known.size() > 160 && !needed) {
        for (u32 i = m_known.size(); i-- > 0;) {
            if (m_known[i]->used + 100 < m_uses) m_known.removeAtSwap(i);
        }
    }
    UniquePtr<Known> made = makeUnique<Known>();
    made->key = key, made->used = ++m_uses;
    lay(mesh, stuff, head, made->layout);
    if (evened) evened->apply(made->layout);
    made->layout.rank = key;
    m_known.push(move(made));
    return m_known.back()->layout;
}

u32 Studio::picture(u64 key, Sheet sheet, u32 size, const Plan* plan, const ScalePlan* scales, Span<const Layout* const> parts) {
    if (key == 0 || (parts.empty() && !scales)) return Worn::kNone; // (a tail has scales, whatever its owner wears)
    key = hashCombine(hashCombine(key, size), scales ? 1u : 0u);
    for (const Layout* const part : parts) key = hashCombine(key, part->rank);
    u32 free = m_pictures.size();
    for (u32 i = 0; i < m_pictures.size(); ++i) {
        if (!m_pictures[i]) free = i;
        else if (m_pictures[i]->key == key) return ++m_pictures[i]->users, i;
    }
    UniquePtr<Picture> made = makeUnique<Picture>();
    made->key = key, made->sheet = sheet, made->size = size, made->scales = scales != nullptr, made->users = 1;
    made->work = makeUnique<Picture::Work>();
    Picture::Work& work = *made->work;
    if (plan) work.plan = *plan;
    if (scales) work.scale = *scales;
    work.easel = makeUnique<Easel>(plan ? &work.plan : nullptr, scales ? &work.scale : nullptr, m_designs, parts, sheet, size);
    const auto run = [](void* data) {
        Picture::Work& w = *static_cast<Picture::Work*>(data);
        const f64 begin = platform::secondsNow();
        w.easel->whole();
        w.seconds = platform::secondsNow() - begin;
    };
    // (Where one thread does everything, as on some pages of the Web, update() does it bit by bit)
    if (!jobs::isInitialized()) run(&work), work.finished = true;
    else if (!jobs::isSingleThreaded()) jobs::submit({run, &work, "paint a person", jobs::Priority::Low}, &work.done), work.finished = true;
    if (free == m_pictures.size()) m_pictures.push(move(made));
    else m_pictures[free] = move(made);
    return free;
}

void Studio::drop(u32 number) {
    if (number == Worn::kNone || --m_pictures[number]->users > 0) return;
    Picture& p = *m_pictures[number];
    if (p.work && p.work->finished) { // another thread is at it: it need not go on, and nobody waits for it
        p.work->easel->stop();
        m_leaving.push(move(m_pictures[number]));
        return;
    }
    if (p.color != render::kNoTexture) m_gone.push(Gone{render::kInvalidId, p.color, 4});
    if (p.data != render::kNoTexture) m_gone.push(Gone{render::kInvalidId, p.data, 4});
    m_pictures[number].reset();
}

Studio::Worn& Studio::worn(const characters::PersonKit* kit) {
    for (const UniquePtr<Worn>& one : m_worn) {
        if (one->kit == kit) return *one;
    }
    m_worn.push(makeUnique<Worn>());
    m_worn.back()->kit = kit;
    return *m_worn.back();
}

bool Studio::busy(const Worn& worn) const {
    const Worn::Look* const looks[] = {&worn.body, &worn.head, &worn.belly};
    for (const Worn::Look* const look : looks) {
        if ((look->marks != Worn::kNone && !m_pictures[look->marks]->ready) || (look->scales != Worn::kNone && !m_pictures[look->scales]->ready)) return true;
    }
    return false;
}

// What is seen stays until the new one is there
void Studio::give(Worn& worn) {
    Worn::Ask& ask = *worn.ask;
    const bool draft = ask.draft && !ask.begun;
    const auto to = [&](Worn::Look& look, bool used, Sheet sheet, const Array<const Layout*>& parts, u32 size) {
        if (!used) return;
        if (draft) size = max(size / 2, 256u);
        const u32 marks = picture(ask.plan.key(sheet), sheet, size, &ask.plan, nullptr, parts.span()), scales = picture(ask.scales.key(sheet), sheet, max(size / 2, 256u), nullptr, &ask.scales, parts.span());
        const auto turn = [&](u32& now, u32& old, u32 next) {
            if (now != Worn::kNone && m_pictures[now]->ready) drop(old), old = now;
            else drop(now);
            now = next;
        };
        turn(look.marks, look.oldMarks, marks), turn(look.scales, look.oldScales, scales);
        look.dirty = true;
    };
    to(worn.body, ask.body, Sheet::Body, ask.bodyParts, ask.bodySize), to(worn.belly, ask.belly, Sheet::Body, ask.bodyParts, ask.bodySize), to(worn.head, ask.head, Sheet::Head, ask.headParts, ask.headSize);
    if (draft) ask.begun = true;
    else worn.ask.reset();
}

void Studio::release(const characters::PersonKit* kit) {
    for (u32 i = m_worn.size(); i-- > 0;) {
        if (m_worn[i]->kit != kit) continue;
        Worn::Look* const looks[] = {&m_worn[i]->body, &m_worn[i]->head, &m_worn[i]->eye, &m_worn[i]->belly};
        for (Worn::Look* const look : looks) {
            drop(look->marks), drop(look->scales), drop(look->oldMarks), drop(look->oldScales);
            if (look->id != render::kInvalidId) m_gone.push(Gone{look->id, render::kNoTexture, 4});
        }
        m_worn.removeAtSwap(i);
    }
}

void Studio::show(Worn& worn) {
    render::Scene& scene = m_engine.scene();
    Worn::Look* const looks[] = {&worn.body, &worn.head, &worn.eye, &worn.belly};
    for (Worn::Look* const look : looks) {
        if (!look->dirty || look->id == render::kInvalidId) continue;
        const bool waits = look->base && !look->base.get() && look->base.state() != asset::AssetState::Failed;
        render::MaterialDesc desc = look->desc;
        if (look->base && look->base.get()) {
            // Pictures of the material that the model asks for; numbers of its own
            const render::MaterialDesc& base = look->base.get()->desc;
            desc.baseColorTexture = base.baseColorTexture, desc.normalTexture = base.normalTexture, desc.metalRoughTexture = base.metalRoughTexture, desc.tuftTexture = base.tuftTexture, desc.customTextures[0] = base.customTextures[0];
            desc.metallic = base.metallic, desc.roughness = base.roughness, desc.uvScale = base.uvScale;
            // Skin under scales is plain: what the picture of the scales has is drawn by the shader
            if (look->scaly) desc.baseColorTexture = render::kNoTexture, desc.metalRoughTexture = render::kNoTexture, desc.tuftTexture = render::kNoTexture, desc.normalTexture = render::kNoTexture, desc.metallic = 0.0f, desc.roughness = 0.6f;
        } else desc.metallic = 0.0f, desc.roughness = 0.7f;
        const auto ready = [&](u32 number) { return number == Worn::kNone || m_pictures[number]->ready; };
        // (What it had is shown until the new one is painted)
        const u32 marks = ready(look->marks) ? look->marks : look->oldMarks, scales = ready(look->scales) ? look->scales : look->oldScales;
        u32 flags = static_cast<u32>(desc.custom[0].x);
        if (marks != Worn::kNone && m_pictures[marks]->ready) {
            desc.customTextures[1] = m_pictures[marks]->color, desc.customTextures[2] = m_pictures[marks]->data;
            if (desc.customTextures[1] != render::kNoTexture) flags |= 2u;
            if (desc.customTextures[2] != render::kNoTexture) flags |= 4u;
        }
        if (scales != Worn::kNone && m_pictures[scales]->ready) desc.customTextures[3] = m_pictures[scales]->color, flags |= 8u;
        desc.custom[0].x = static_cast<f32>(flags);
        scene.setMaterial(look->id, desc);
        if (waits || !ready(look->marks) || !ready(look->scales)) continue;
        drop(look->oldMarks), drop(look->oldScales);
        look->oldMarks = look->oldScales = Worn::kNone, look->dirty = false;
    }
}

void Studio::update(bool tailored) {
    if (!m_drawable && (m_shapes.get() || m_shapes.state() == asset::AssetState::Failed)) {
        m_drawable = true;
        if (!m_shapes.get() || !m_designs.parse(m_shapes.get()->text.view())) NT_LOG_WARNING("Models", "Customization/shapes.json is not there, or no JSON: nobody has a tattoo");
        for (const String& one : m_additions) m_designs.parse(one.view());
    }
    if (m_engine.headless()) return;
    render::Scene& scene = m_engine.scene();
    for (u32 i = m_gone.size(); i-- > 0;) {
        if (--m_gone[i].frames) continue;
        if (m_gone[i].material != render::kInvalidId) scene.removeMaterial(m_gone[i].material);
        if (m_gone[i].texture != render::kNoTexture) scene.removeTexture(m_gone[i].texture);
        m_gone.removeAtSwap(i);
    }
    for (u32 i = m_leaving.size(); i-- > 0;) {
        if (m_leaving[i]->work->done.value() == 0) m_leaving.removeAtSwap(i);
    }
    // What is painted on this thread gets a small part of each frame
    const f64 begin = platform::secondsNow();
    bool shown = false;
    for (const UniquePtr<Picture>& one : m_pictures) {
        if (!one || !one->work) continue;
        Picture::Work& work = *one->work;
        for (f64 now = begin; !work.finished && (now = platform::secondsNow()) < begin + kPaintingTime * (tailored ? 0.4 : 1.0);) {
            work.finished = work.easel->step();
            work.seconds += platform::secondsNow() - now;
        }
        if (!work.finished || work.done.value() > 0 || shown) continue;
        const asset::Image &color = work.easel->color, &data = work.easel->data;
        if (!color.pixels.empty()) one->color = scene.addTexture(color, !one->scales, one->scales ? "Scales" : "Skin marks"), one->bytes += color.pixels.size() * 4ull / 3;
        if (!data.pixels.empty()) one->data = scene.addTexture(data, false, "Skin relief"), one->bytes += data.pixels.size() * 4ull / 3;
        m_seconds = work.seconds;
        one->work.reset(), one->ready = true;
        shown = true; // one in each frame
    }
    for (const UniquePtr<Worn>& one : m_worn) {
        if (one->ask && !busy(*one) && (!one->ask->begun || begin - one->asked > kRest)) give(*one);
    }
    for (const UniquePtr<Worn>& one : m_worn) show(*one);
}

Studio::Use Studio::use() const {
    Use use{0, 0, 0, m_seconds};
    for (const UniquePtr<Picture>& one : m_pictures) {
        if (one) ++use.pictures, use.painting += one->work ? 1u : 0u, use.bytes += one->bytes;
    }
    return use;
}

// --- While somebody is made --------------------------------------------------------------------------------------------------------

void lay(const Making& making, const Part& part, FunctionRef<StringView(u32)> named, geometry::Mesh& mesh) {
    Sitting& sitting = making.sitting;
    sitting.hidden.clear();
    Array<Stuff> stuff;
    const bool head = part.kind.startsWith("Head") || part.kind.startsWith("Ears");
    bool any = false;
    u64 key = hashCombine(hash64(part.kind.data(), part.kind.size()), hash64(part.node.data(), part.node.size()));
    key = hashCombine(hashCombine(key, part.version), hash64(mesh.positions.data(), static_cast<usize>(mesh.positions.size()) * sizeof(Vec3))); // (sleeves cut off arms, and ears are grown)
    key = hashCombine(key, mesh.indices.size());
    for (const geometry::Submesh& one : mesh.submeshes) {
        stuff.push(stuffOf(named(one.material), head)), any = any || stuff.back() != Stuff::None;
        key = hashCombine(key, static_cast<u64>(stuff.back()));
    }
    if (!any) return;
    const Evened* const evened = sitting.studio.evened(part);
    const Layout& layout = sitting.studio.layout(key, mesh, stuff.span(), head, evened);
    relay(layout, mesh);
    if (evened && !(making.outfit.bits & HidesTorso)) { // (with a shirt nobody sees underclothes, and they are not there)
        for (u32 t = 0; t < layout.regions.size(); ++t) {
            const u32* const i = &layout.indices[t * 3];
            if (layout.regions[t] != Region::Other && evened->covered(layout.places[i[0]]) && evened->covered(layout.places[i[1]]) && evened->covered(layout.places[i[2]])) sitting.hidden.push(t);
        }
    }
    if (layout.sheet == Sheet::Body) sitting.body.push(&layout);
    if (layout.sheet == Sheet::Head) {
        sitting.head.push(&layout);
        if (!sitting.faced) sitting.face = marksOf(making), sitting.faced = true;
    }
    // Shade in corners was worked out for the head and the body apart: where one lies on the other both have none, or the edge is seen
    if (layout.sheet != Sheet::None && !mesh.colors.empty()) {
        for (u32 i = 0; i < mesh.colors.size(); ++i) {
            const Vec3 p = layout.places[i];
            if (abs(p.x) > 0.13f) continue;
            const f32 open = smoothstep(1.455f, 1.485f, p.y) * (1.0f - smoothstep(1.53f, 1.57f, p.y));
            mesh.colors[i] = {lerp(mesh.colors[i].x, 1.0f, open), lerp(mesh.colors[i].y, 1.0f, open), lerp(mesh.colors[i].z, 1.0f, open), mesh.colors[i].w};
        }
    }
    // And they look where the other one does there: as a neck does that becomes shoulders
    if (layout.sheet != Sheet::None && mesh.normals.size() == layout.places.size()) {
        for (u32 i = 0; i < mesh.normals.size(); ++i) {
            const Vec3 p = layout.places[i];
            const f32 r = sqrt(p.x * p.x + (p.z - 0.010f) * (p.z - 0.010f));
            if (p.y < 1.455f || p.y > 1.56f || r > 0.13f || r < 0.02f) continue;
            const f32 much = (layout.sheet == Sheet::Head ? 1.0f - smoothstep(1.505f, 1.545f, p.y) : smoothstep(1.460f, 1.485f, p.y)) * (1.0f - smoothstep(0.095f, 0.125f, r));
            const Vec3 neck = normalize(Vec3{p.x / r, lerp(0.30f, 2.2f, smoothstep(0.055f, 0.125f, r)), (p.z - 0.010f) / r});
            mesh.normals[i] = normalize(lerp(mesh.normals[i], neck, much));
        }
    }
    if (layout.sheet == Sheet::None) return;
    if (mesh.colors.empty()) {
        mesh.colors.resize(mesh.positions.size());
        for (Vec4& c : mesh.colors) c = {1, 1, 1, 1};
    }
    Array<Region> regions;
    regions.resize(mesh.positions.size());
    for (Region& r : regions) r = Region::Other;
    for (u32 i = 0; i < layout.indices.size(); ++i) regions[layout.indices[i]] = layout.regions[i / 3];
    for (u32 i = 0; i < regions.size(); ++i) {
        if (regions[i] == Region::Other) continue;
        const Vec3 c = complexion(making.traits, layout.places[i], layout.normals[i], regions[i]);
        mesh.colors[i] = {mesh.colors[i].x * c.x, mesh.colors[i].y * c.y, mesh.colors[i].z * c.z, mesh.colors[i].w};
    }
}

void lay(const Making& making, const Part& part, geometry::Mesh& mesh) {
    mesh.submeshes = mesh.resolvedSubmeshes();
    lay(making, part, [](u32) { return StringView("Skin@skin"); }, mesh);
}

void cover(const Making& making, geometry::Mesh& mesh) {
    const Array<u32>& hidden = making.sitting.hidden;
    if (hidden.empty()) return;
    Array<u32> indices;
    indices.reserve(mesh.indices.size());
    Array<geometry::Submesh> submeshes;
    u32 next = 0;
    for (geometry::Submesh one : mesh.submeshes) { // (one after the other, as the triangles that are left out)
        const u32 first = indices.size();
        for (u32 t = one.firstIndex / 3; t < (one.firstIndex + one.indexCount) / 3; ++t) {
            while (next < hidden.size() && hidden[next] < t) ++next;
            if (next < hidden.size() && hidden[next] == t) continue;
            indices.pushAll(mesh.indices[t * 3], mesh.indices[t * 3 + 1], mesh.indices[t * 3 + 2]);
        }
        one.firstIndex = first, one.indexCount = indices.size() - first;
        if (one.indexCount) submeshes.push(one);
    }
    mesh.indices = move(indices), mesh.submeshes = move(submeshes);
}

void paintStrokes(const Making& making, const Strokes& strokes) { making.sitting.strokes.push(strokes); }

namespace {

// How much of the brows is painted on the skin: none where their hairs stand elsewhere
f32 browsPainted(const custom::Traits& t) {
    const StringView style = t.choice("face.browStyle");
    if (style == "none" || t.isSpecies("cinderscale")) return 0.0f;
    const f32 thick = t.share("face.browThick"), much = (t.female() ? 0.75f : 0.95f) * (1.0f + 0.5f * min(thick, 0.0f));
    return much * (style == "usual" || style == "bushy" || style == "rounded" ? 1.0f : style == "straight" || style == "arched" ? 0.45f : 0.0f);
}
// Their color with 6, 6 and 5 bits and whether it is a woman, above the 5 bits that say which part of a picture a head has: 23 bits are exact
f32 browsColor(const custom::Traits& t) {
    const u32 c = t.on("face.browOwnColor") ? t.color("face.browColor") : t.color("hair.color");
    return 32.0f * static_cast<f32>((t.female() ? 1u << 17 : 0u) | (c >> 18 & 63u) << 11 | (c >> 10 & 63u) << 5 | (c >> 3 & 31u));
}
// What both the skin of the body and that of the head have
render::MaterialDesc skinOf(const custom::Traits& t) {
    render::MaterialDesc desc;
    const auto n = [&](const char* id) { return t.number(id); };
    const Vec3 tone = toneOf(t);
    desc.baseColor = {tone.x, tone.y, tone.z, 1};
    desc.drawn = render::Drawn::Skin;
    u32 flags = 0;
    // Texture: pores, or one of those that are chosen, with a strength that the skin's smoothness takes away
    static constexpr const char* kTextures[] = {"usual", "weathered", "rough", "leathery", "pebbled", "stony", "ashen", "cracked", "smooth"};
    const u32 texture = among(t.choice("skin.texture"), kTextures);
    const f32 smooth = n("skin.smoothness"), rough = n("skin.roughness"), pores = n("skin.pores");
    f32 detail = texture == 8 ? 0.0f : texture ? 0.85f + 0.3f * (rough - 0.5f) : 0.05f + 0.95f * pores;
    detail *= clamp(1.5f - smooth, 0.0f, 1.3f) * (0.80f + 0.4f * rough);
    flags |= (texture == 8 ? 0u : texture) << 4;
    desc.normalScale = clamp((0.45f + 1.1f * pores) * (1.45f - 0.9f * smooth), 0.0f, 2.0f);
    static constexpr const char* kStuffs[] = {"flesh", "stone", "ember", "shadow", "ice", "crystal", "metal"};
    flags |= among(t.choice("skin.material"), kStuffs) << 11;
    const f32 dull = saturate(0.5f + (rough - 0.5f) * 0.85f - (smooth - 0.5f) * 0.55f - (texture == 8 ? 0.12f : 0.0f));
    // How much collarbones and the muscles of the neck show: less on the fat, more on the strong
    desc.custom[3].w = clamp((t.female() ? 0.19f : 0.32f) - 0.25f * n("body.fat") + 0.30f * n("body.definition"), 0.03f, 0.9f);
    desc.custom[0] = {0.0f, pack(dull, n("skin.sheen"), n("skin.oil")), pack(n("skin.translucency"), detail / 1.3f, browsPainted(t)), 1.0f};

    // Scales
    const f32 cover = n("skin.scales");
    if (cover > 0.0f || n("species.faceScales") > 0.0f) {
        static constexpr const char* kShapes[] = {"usual", "round", "pointed", "hexagonal", "plated", "keeled"};
        flags |= among(t.choice("skin.scaleShape"), kShapes) << 8;
        // So many around the trunk, in eights, that they meet behind every limb. Usually they are some 9 mm wide on the back of a human,
        // and never more than 2 cm: many small ones are a skin, a few large ones are an armor
        desc.custom[1] = {scalesOn(t), pack(n("skin.scaleRidge"), n("skin.scaleShimmer"), n("skin.scaleVariation")), pack(n("skin.scaleRough"), n("skin.scaleSheen"), n("skin.scalePatternStrength")), static_cast<f32>(t.color("skin.scaleColor"))};
        desc.custom[2].x = static_cast<f32>(t.color("skin.scaleBelly")), desc.custom[2].y = static_cast<f32>(t.color("skin.scaleAccent"));
    }
    // Light
    if (const f32 glow = n("skin.glow"); glow > 0.0f) desc.custom[2].z = static_cast<f32>(t.color("skin.glowColor")), desc.custom[2].w = glow, flags |= 4u << 14;
    f32 between = 0.0f, gild = 0.0f;
    if (t.is("species.markStyle", "scales")) {
        static constexpr const char* kMotions[] = {"none", "pulse", "flow", "flicker", "breathe"};
        flags |= 1u << 17 | among(t.choice("species.markMotion"), kMotions) << 19;
        between = 0.12f + 0.88f * n("species.markStrength"), desc.custom[3].x = static_cast<f32>(t.color("species.markColor"));
    }
    if (t.is("makeup.scalePaint", "edges")) flags |= 1u << 18, gild = n("makeup.scalePaintStrength"), desc.custom[3].z = static_cast<f32>(t.color("makeup.scalePaintColor"));
    desc.custom[3].y = pack(between, gild, n("makeup.scalePaintShine"));
    desc.custom[0].x = static_cast<f32>(flags);
    return desc;
}

render::MaterialDesc eyesOf(const custom::Traits& t) {
    render::MaterialDesc desc;
    const auto n = [&](const char* id) { return t.number(id); };
    static constexpr const char* kPatterns[] = {"usual", "rayed", "flecked", "ringed", "twoTone", "sectoral", "smoky", "reptile", "molten", "flame", "void", "spiral", "sigil"};
    static constexpr const char* kPupils[] = {"round", "slit", "wideSlit", "horizontal", "cross", "star", "ring", "twin", "none"};
    const StringView effect = t.choice("eyes.effect");
    const u32 kind = effect == "blind" ? 1u : effect == "clouded" ? 2u : effect == "mechanical" ? 3u : effect == "starry" ? 4u : 0u;
    const u32 color = t.color("eyes.color"), other = t.on("eyes.different") ? t.color("eyes.color2") : color;
    desc.drawn = render::Drawn::Eye;
    const Vec3 iris = linearOf(color);
    desc.baseColor = {iris.x, iris.y, iris.z, 1};
    desc.roughness = 0.1f;
    desc.custom[0] = {static_cast<f32>(among(t.choice("eyes.pattern"), kPatterns) | among(t.choice("eyes.pupil"), kPupils) << 4 | kind << 8), static_cast<f32>(color), static_cast<f32>(other), static_cast<f32>(t.color("eyes.variationColor"))};
    const f32 glow = n("eyes.glow");
    desc.custom[1] = {static_cast<f32>(t.color("eyes.sclera")), static_cast<f32>(t.on("eyes.glowOwnColor") ? t.color("eyes.glowColor") : color), pack(n("eyes.variation"), n("eyes.redness"), n("eyes.highlight")), pack(n("eyes.reflection"), glow, 0.0f)};
    const bool dragon = t.isSpecies("cinderscale");
    desc.custom[2].z = dot(toneOf(t), Vec3{0.15f, 0.50f, 0.05f}); // how light the skin around it is
    desc.custom[2].x = (dragon ? 0.215f : 0.161f) * exp(0.34f * n("eyes.irisSize")), desc.custom[2].y = clamp(0.44f * exp(0.75f * n("eyes.pupilSize")), 0.12f, 0.92f);
    return desc;
}

} // namespace

render::MaterialId material(const Making& making, const Part& part, StringView named) {
    const Stuff stuff = stuffOf(named, part.kind.startsWith("Head") || part.kind.startsWith("Ears"));
    if (stuff == Stuff::None) return kNotMine;
    if (making.engine.headless()) return {};
    Studio& studio = making.sitting.studio;
    Studio::Worn& worn = studio.worn(making.sitting.wearer);
    const bool scaly = making.traits.isSpecies("cinderscale");
    const usize at = named.find('@');
    const StringView base = named.substr(0, at);
    const bool belly = stuff == Stuff::Skin && named.endsWith("@light");
    Studio::Worn::Look& look = stuff == Stuff::Eye ? worn.eye : belly ? worn.belly : stuff == Stuff::Skin ? worn.body : worn.head;
    if (!look.used) {
        look.used = true, look.dirty = true;
        look.desc = stuff == Stuff::Eye ? eyesOf(making.traits) : skinOf(making.traits);
        look.desc.shader = stuff == Stuff::Eye ? studio.m_eye : studio.m_skin;
        if (belly) look.desc.custom[1].w = look.desc.custom[2].x, look.desc.custom[0].x += static_cast<f32>(1u << 22);
        look.scaly = stuff != Stuff::Eye && (stuff == Stuff::Tiled || (scaly && stuff == Stuff::Skin));
        if (stuff == Stuff::OwnChart) {
            u32 chart = 1;
            for (const Layout* const one : making.sitting.head) chart = one->ownChart ? one->ownChart : chart;
            look.desc.custom[0].x += 1.0f, look.desc.custom[0].w = static_cast<f32>(chart) + browsColor(making.traits);
        }
        if (look.id == render::kInvalidId) look.id = making.engine.scene().addMaterial(look.desc);
        if (stuff != Stuff::Eye && look.from.view() != base) look.from = String(base), look.base = making.engine.assets().load<runtime::RenderMaterial>(String::format("Materials/%s.material", look.from.cStr()).view());
    }
    return look.id;
}
render::MaterialId body(const Making& making) { return material(making, Part{"Body", 1, "Body", true, false}, "Skin@skin"); }

namespace {

// Where the skin at a place has gone: points around it in the rest pose, found again on the person by their place in the picture
f32 broadAt(const Making& making, const Stamp& stamp) {
    const geometry::Mesh& whole = making.kit.mesh;
    const Place& place = placeOf(stamp.place);
    if (stamp.manner == Stamp::Manner::Face || stamp.manner == Stamp::Manner::Mark || (place.regions & bit(Region::Head)) || whole.uvs2.size() != whole.positions.size()) return 1.0f;
    const Spread spread = spreadOf(stamp.place, 0);
    const f32 reach = clamp(place.unit * stamp.size * 0.4f, 0.02f, 0.10f);
    Vec3 was[4], is[4];
    for (u32 k = 0; k < 4; ++k) {
        const Vec3 wanted = spread.middle + (k < 2 ? spread.right : spread.up) * (k % 2 ? reach : -reach);
        f32 best = 1e9f;
        Vec2 chart{};
        for (const Layout* const part : making.sitting.body) {
            for (u32 i = 0; i < part->places.size(); ++i) {
                if (const f32 d = distanceSquared(part->places[i], wanted); d < best && (part->charts[i].x > 0.003f || part->charts[i].y > 0.003f)) best = d, was[k] = part->places[i], chart = part->charts[i];
            }
        }
        bool found = false;
        for (u32 i = 0; best < 0.05f * 0.05f && i < whole.uvs2.size() && !found; ++i) {
            if (whole.uvs2[i] == chart) is[k] = whole.positions[i], found = true;
        }
        if (!found) return 1.0f; // (under a garment that took the skin away)
    }
    const f32 across = length(was[1] - was[0]), along = length(was[3] - was[2]);
    if (across < 0.01f || along < 0.01f) return 1.0f;
    const f32 broad = sqrt(length(is[1] - is[0]) / across * along / max(length(is[3] - is[2]), 1e-4f));
    // In steps, or the picture would be painted again for every bit that a slider of the body moves
    return clamp(exp(floor(ln(broad) / 0.06f + 0.5f) * 0.06f), 0.6f, 1.6f);
}

} // namespace

void finish(const Making& making) {
    if (making.engine.headless()) return;
    Sitting& sitting = making.sitting;
    Studio& studio = sitting.studio;
    Studio::Worn& worn = studio.worn(making.sitting.wearer);
    worn.ask = makeUnique<Studio::Worn::Ask>();
    Studio::Worn::Ask& ask = *worn.ask;
    planOf(making.traits, studio.m_drawable ? &studio.m_designs : nullptr, sitting.face, ask.plan);
    ask.plan.strokes = sitting.strokes;
    for (Stamp& s : ask.plan.stamps) s.wide = broadAt(making, s);
    planOf(making.traits, ask.scales);
    // As fine as somebody deserves it: whom one looks at from near (FolkLook::detail 2), people, and a crowd (under 1)
    const f32 detail = making.look.detail;
    // (Where one thread does everything, as on some pages of the Web, a large picture would be a hitch)
    const u32 bodySize = detail > 1.5f && !(jobs::isInitialized() && jobs::isSingleThreaded()) ? 1024u : detail < 0.9f ? 256u : 512u, headSize = detail < 0.9f ? 256u : 512u;
    // Clothed people show hands and a neck: the picture is mostly empty, and half as fine is enough
    f32 skin = 0.0f;
    for (const Layout* const one : sitting.body) skin += one->bare;
    const bool bare = skin > 0.35f;
    ask.bodySize = bare || detail > 1.5f ? bodySize : min(bodySize, 256u), ask.headSize = headSize;
    for (const Layout* const one : sitting.body) ask.bodyParts.push(one);
    for (const Layout* const one : sitting.head) ask.headParts.push(one);
    ask.body = worn.body.used, ask.belly = worn.belly.used, ask.head = worn.head.used;
    worn.body.used = worn.belly.used = worn.head.used = false;
    // While somebody moves a slider there is another one ten times a second: what is being painted is finished first, and seen
    const f64 now = platform::secondsNow();
    ask.draft = now - worn.asked < Studio::kRest * 2.0, worn.asked = now;
    if (!studio.busy(worn)) studio.give(worn);
    worn.eye.used = false;
    studio.show(worn);
}

} // namespace nt::packs::models::skin
