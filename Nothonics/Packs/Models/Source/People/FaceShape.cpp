#include "FaceShape.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::models::face {

namespace {
struct FaceRow {
    const char* name;
    u32 version;
    Face face;
};
#include "Faces.inl"

// 1 in the middle, 0 from 1 on, without a corner anywhere
f32 bump(f32 x) {
    const f32 h = 1.0f - x * x;
    return h > 0.0f ? h * h : 0.0f;
}
f32 around(Vec3 q, Vec3 middle, Vec3 reach) {
    const Vec3 d = (q - middle) / reach;
    const f32 h = 1.0f - dot(d, d);
    return h > 0.0f ? h * h : 0.0f;
}
f32 falls(f32 from, f32 to, f32 x) { return 1.0f - smoothstep(from, to, x); }
f32 sq(f32 x) { return x * x; }
// Above the line between the lips, or below it
f32 ofLip(f32 v, i32 lip) { return lip > 0 ? max(v, 0.0f) : lip < 0 ? min(v, -1e-6f) : v; }
// Away from the middle: nothing leaves the line that both halves share
f32 aside(f32 a) { return saturate(a / 0.012f); }
// Roughly the way out of a head
Vec3 outOf(Vec3 q) { return normalize(Vec3{q.x * 1.25f, 0.0f, max(q.z, 0.0f) + 0.02f}); }

// Between points that are equally far apart, without corners (Catmull-Rom). at: from 0 to count - 1
f32 smoothAlong(const f32* line, u32 count, f32 at) {
    const u32 i = min(static_cast<u32>(at), count - 2);
    const f32 t = at - static_cast<f32>(i), b = line[i], c = line[i + 1], a = i ? line[i - 1] : 2.0f * b - c, d = i + 2 < count ? line[i + 2] : 2.0f * c - b;
    return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
}

// How far a point is from a line of points, and where along it (0 … 1) the nearest one is
f32 fromLine(Vec3 q, const Vec3* line, u32 count, f32& along) {
    f32 best = 1e9f;
    for (u32 i = 0; i + 1 < count; ++i) {
        const Vec3 way = line[i + 1] - line[i], off = q - line[i];
        const f32 t = saturate(dot(off, way) / max(dot(way, way), 1e-12f)), d = lengthSquared(off - way * t);
        if (d < best) best = d, along = (static_cast<f32>(i) + t) / static_cast<f32>(count - 1);
    }
    return sqrt(best);
}

const FaceRow& rowOf(const custom::Traits& traits) {
    u32 version = 1;
    const String name = headName(traits, version);
    const FaceRow* some = &kFaces[0];
    for (const FaceRow& row : kFaces) {
        if (StringView(row.name) != name.view()) continue;
        if (row.version == version) return row;
        some = &row;
    }
    return *some;
}

template <typename Fn>
void eachPlace(Face& face, Fn&& fn) {
    fn(face.eye);
    for (Vec3& p : face.brow) fn(p);
    for (Vec3& p : face.lips) fn(p);
    for (Vec3& p : face.lipTop) fn(p);
    for (Vec3& p : face.lipLow) fn(p);
    Vec3* const single[] = {&face.noseRoot, &face.noseBridge, &face.noseTip, &face.noseBase, &face.wing, &face.nostril, &face.chin, &face.chinLow, &face.jaw, &face.cheekbone, &face.cheek, &face.temple, &face.ear, &face.hairline, &face.crown, &face.back, &face.nape};
    for (Vec3* const p : single) fn(*p);
}

// ---------------------------------------------------------------- what choices, age and expressions are made of
void choices(const custom::Traits& t, Knobs& k) {
    const auto skull = [&](const char* id) { return t.is("face.skull", id); };
    if (skull("round")) k.headLength -= 0.55f, k.headWidth += 0.55f, k.headBack += 0.5f, k.forehead += 0.25f;
    if (skull("long")) k.headLength += 1.0f, k.headHeight += 0.35f, k.headWidth -= 0.5f;
    if (skull("broad")) k.headWidth += 1.0f, k.headLength -= 0.2f, k.temples += 0.4f;
    if (skull("square")) k.square += 1.0f, k.headHeight -= 0.25f, k.jawWidth += 0.35f, k.foreheadSlope -= 0.4f;
    if (skull("heartShaped")) k.temples += 0.8f, k.forehead += 0.5f, k.jawWidth -= 0.65f, k.chinWidth -= 0.7f, k.cheekbones += 0.3f;
    if (skull("ridged")) k.crest += 1.0f, k.brow += 0.3f;
    if (skull("flat")) k.flatTop += 1.0f, k.headHeight -= 0.6f, k.foreheadSlope += 0.4f;

    const auto structure = [&](const char* id) { return t.is("face.structure", id); };
    if (structure("fierce")) k.brow += 0.7f, k.cheekbones += 0.7f, k.jawDefinition += 0.8f, k.browAngle += 0.5f, k.eyeAngle += 0.45f, k.cheekHollow += 0.25f;
    if (structure("gaunt")) k.cheekHollow += 0.95f, k.cheeks -= 0.8f, k.cheekbones += 0.8f, k.eyeDepth -= 0.7f, k.fullness -= 0.7f, k.width -= 0.35f, k.length += 0.35f, k.eyeBags += 0.3f;
    if (structure("infernal")) k.chinForward += 0.7f, k.chinWidth -= 0.8f, k.chinLength += 0.5f, k.cheekbones += 1.0f, k.cheekboneHeight += 0.5f, k.brow += 0.8f, k.noseHump += 0.6f, k.noseHook += 0.4f, k.browAngle += 0.8f, k.eyeAngle += 0.8f, k.width -= 0.2f;
    if (structure("bestial")) k.muzzle += 0.32f, k.noseWidth += 0.9f, k.bridgeHeight -= 0.4f, k.bridgeWidth += 0.8f, k.brow += 0.9f, k.jawWidth += 0.6f, k.noseTipAngle += 0.5f, k.foreheadSlope += 0.7f, k.nostrils += 0.5f, k.mouthWidth += 0.4f;
    if (structure("drake")) k.brow += 0.6f, k.jawWidth += 0.5f, k.snoutHeight += 0.4f, k.cheekbones += 0.4f;
    if (structure("serpent")) k.brow -= 0.7f, k.headWidth -= 0.4f, k.snoutHeight -= 0.5f, k.snoutWidth += 0.25f, k.headHeight -= 0.5f, k.jawWidth -= 0.2f, k.flatTop += 0.6f;
    if (structure("wyvern")) k.snoutLength += 0.4f, k.snoutWidth -= 0.5f, k.brow += 1.0f, k.snoutHook += 0.35f, k.cheekHollow += 0.5f, k.eyeAngle += 0.4f;
    if (structure("lizard")) k.snoutLength -= 0.35f, k.snoutWidth += 0.5f, k.brow -= 0.5f, k.eyeSize += 0.5f, k.fullness += 0.5f, k.snoutHeight += 0.15f;

    const auto eye = [&](const char* id) { return t.is("face.eyeShape", id); };
    if (eye("almond")) k.eyeAlmond += 1.0f, k.eyeAngle += 0.3f, k.eyeWidth += 0.35f;
    if (eye("round")) k.eyeRound += 1.0f, k.eyeWidth -= 0.35f;
    if (eye("hooded")) k.hood += 1.0f, k.lidUpper += 0.6f;
    if (eye("monolid")) k.foldless += 1.0f, k.eyeOpen -= 0.3f, k.eyeAngle += 0.35f, k.eyeDepth += 0.45f, k.eyeWidth += 0.15f;
    if (eye("downturned")) k.eyeAngle -= 0.95f, k.hood += 0.35f;
    if (eye("upturned")) k.eyeAngle += 0.95f;
    if (eye("narrow")) k.eyeHeight -= 0.75f, k.eyeWidth += 0.2f;
    if (eye("deepSet")) k.eyeDepth -= 0.95f, k.brow += 0.45f;

    const auto nose = [&](const char* id) { return t.is("face.noseShape", id); };
    if (nose("straight")) k.noseHump += 0.15f, k.bridgeHeight += 0.45f, k.noseTipAngle -= 0.05f, k.noseTip -= 0.2f;
    if (nose("aquiline")) k.noseHump += 0.75f, k.bridgeHeight += 0.5f, k.noseTipAngle -= 0.35f, k.noseForward += 0.25f;
    if (nose("button")) k.noseLength -= 0.6f, k.noseTipAngle += 0.65f, k.noseTip += 0.45f, k.bridgeHeight -= 0.45f, k.noseForward -= 0.25f;
    if (nose("hooked")) k.noseHook += 1.0f, k.noseHump += 0.55f, k.noseForward += 0.4f, k.noseLength += 0.3f;
    if (nose("snub")) k.noseTipAngle += 1.0f, k.noseLength -= 0.6f, k.noseHump -= 0.6f, k.nostrils += 0.3f;
    if (nose("crooked")) k.noseCrook += 1.0f, k.noseHump += 0.35f, k.bridgeWidth += 0.25f;
    if (nose("broad")) k.noseWidth += 0.95f, k.bridgeWidth += 0.7f, k.nostrilWidth += 0.4f;
    if (nose("flat")) k.noseForward -= 0.95f, k.bridgeHeight -= 0.9f, k.noseWidth += 0.7f, k.nostrilWidth += 0.5f;
    if (nose("potato")) k.noseTip += 1.15f, k.noseWidth += 0.7f, k.bridgeWidth += 0.4f;
    if (nose("pointed")) k.noseForward += 1.1f, k.noseLength += 0.35f, k.noseTip -= 0.7f, k.noseWidth -= 0.35f, k.noseTipAngle -= 0.15f;

    const auto lips = [&](const char* id) { return t.is("face.lipShape", id); };
    if (lips("cupid")) k.bow += 1.0f, k.lipUpper += 0.3f;
    if (lips("round")) k.mouthWidth -= 0.55f, k.lipFull += 0.7f, k.bow -= 0.4f;
    if (lips("flat")) k.bow -= 1.0f, k.lipFull -= 0.55f;
    if (lips("heart")) k.heart += 1.0f, k.lipUpper += 0.55f, k.mouthWidth -= 0.25f, k.bow += 0.5f;
    if (lips("wide")) k.mouthWidth += 0.8f, k.lipFull += 0.2f, k.smile += 0.3f;

    const auto brow = [&](const char* id) { return t.is("face.browStyle", id); };
    if (brow("angled")) k.browAngle += 0.4f;
    if (brow("arched")) k.browArch += 0.4f;

    const StringView muzzle = t.choice("species.muzzle");
    const f32 length = t.share("species.muzzleLength"), width = t.share("species.muzzleWidth"), height = t.share("species.muzzleHeight");
    if (t.isSpecies("fenhorn")) {
        if (muzzle != "none" && !muzzle.empty()) {
            k.muzzle += 0.8f + 0.35f * length, k.snoutWidth += width, k.snoutHeight += height;
            if (muzzle == "short") k.muzzle *= 0.55f;
            if (muzzle == "broad") k.snoutWidth += 0.8f, k.noseWidth += 0.7f;
            if (muzzle == "narrow") k.snoutWidth -= 0.8f, k.noseWidth -= 0.4f;
            if (muzzle == "beaked") k.snoutHook += 1.0f, k.snoutWidth -= 0.7f, k.noseHook += 0.7f, k.lipFull -= 0.8f;
            if (muzzle == "goat") k.muzzleGoat += 1.0f;
            if (muzzle == "cat") k.muzzleCat += 1.0f;
        }
    } else if (t.isSpecies("cinderscale")) {
        k.snoutLength += length, k.snoutWidth += width, k.snoutHeight += height;
        if (muzzle == "short") k.snoutLength -= 0.8f, k.snoutHeight += 0.2f;
        if (muzzle == "broad") k.snoutWidth += 0.9f, k.snoutBroadTip += 0.4f;
        if (muzzle == "narrow") k.snoutWidth -= 0.85f, k.snoutHeight -= 0.25f;
        if (muzzle == "beaked") k.snoutHook += 0.75f, k.snoutWidth -= 0.6f, k.snoutHeight += 0.3f, k.snoutLength -= 0.2f;
        if (muzzle == "hooked") k.snoutHook += 1.0f;
        if (muzzle == "crocodile") k.snoutLength += 0.95f, k.snoutHeight -= 0.8f, k.snoutBroadTip += 1.0f, k.brow += 0.3f;
    }
}

void aging(f32 aged, Knobs& k) {
    const f32 a = aged * aged * (1.6f - 0.6f * aged); // little until the middle of a life
    k.sag += a, k.hood += 0.75f * a, k.eyeOpen -= 0.22f * a, k.eyeBags += 0.6f * a, k.creases += 0.75f * a, k.smileLines += 0.6f * a, k.crowsFeet += 0.8f * a, k.foreheadLines += 0.8f * a;
    k.lipFull -= 0.65f * a, k.noseLength += 0.35f * a, k.noseTipAngle -= 0.35f * a, k.cheekHollow += 0.35f * a, k.temples -= 0.45f * a, k.mouthCorners -= 0.3f * a, k.browHeight -= 0.3f * a, k.eyeDepth -= 0.3f * a, k.jawDefinition -= 0.4f * a;
}

void expression(const custom::Traits& t, Knobs& k) {
    const StringView name = t.choice("expression.rest");
    const f32 s = saturate(t.number("expression.strength"));
    if (name == "neutral" || name.empty() || s <= 0.0f) return;
    const auto both = [&](f32 (&of)[2], f32 much) { of[0] += much * s, of[1] += much * s; };
    if (name == "smile") both(k.corner, 0.75f), both(k.stretch, 0.65f), both(k.cheek, 0.55f), both(k.squint, 0.35f), both(k.browOut, 0.1f), k.smileLines += 0.35f * s;
    if (name == "grin") both(k.corner, 0.85f), both(k.stretch, 1.0f), both(k.cheek, 0.75f), both(k.squint, 0.45f), k.upperLip += 0.75f * s, k.lowerLip += 0.6f * s, k.jaw += 0.06f * s, k.smileLines += 0.5f * s;
    if (name == "laugh") both(k.corner, 1.05f), both(k.stretch, 0.85f), both(k.cheek, 1.0f), both(k.squint, 0.7f), both(k.shut, 0.38f), both(k.browOut, 0.35f), both(k.browMid, 0.3f), k.upperLip += 0.75f * s, k.lowerLip += 0.35f * s, k.jaw += 0.62f * s, k.smileLines += 0.7f * s;
    if (name == "smirk") k.corner[0] += 0.95f * s, k.stretch[0] += 0.75f * s, k.cheek[0] += 0.5f * s, k.squint[0] += 0.4f * s, k.corner[1] -= 0.12f * s, k.browOut[1] += 0.45f * s, k.browMid[1] += 0.35f * s, k.smileLines += 0.15f * s;
    if (name == "frown") both(k.corner, -0.75f), both(k.browIn, -0.55f), k.knit += 0.6f * s, k.pout += 0.3f * s, k.tight += 0.15f * s, k.creases += 0.25f * s;
    if (name == "sad") both(k.corner, -0.75f), both(k.browIn, 0.95f), both(k.browOut, -0.45f), k.knit += 0.35f * s, both(k.shut, 0.3f), k.pout += 0.35f * s, k.foreheadLines += 0.2f * s;
    if (name == "angry") both(k.browIn, -1.05f), both(k.browOut, 0.15f), k.knit += 1.0f * s, both(k.squint, 0.4f), both(k.shut, 0.12f), both(k.corner, -0.35f), k.tight += 0.6f * s, k.sneer += 0.25f * s, k.creases += 0.45f * s;
    if (name == "snarl") both(k.browIn, -1.05f), k.knit += 1.0f * s, both(k.squint, 0.6f), both(k.corner, 0.12f), both(k.stretch, 0.4f), both(k.cheek, 0.4f), k.sneer += 1.0f * s, k.upperLip += 1.0f * s, k.lowerLip += 0.75f * s, k.jaw += 0.14f * s, k.creases += 0.6f * s, k.smileLines += 0.6f * s;
    if (name == "surprised") both(k.browIn, 0.95f), both(k.browMid, 1.1f), both(k.browOut, 0.9f), both(k.wide, 0.9f), k.jaw += 0.45f * s, k.pout += 0.35f * s, both(k.stretch, -0.45f), k.foreheadLines += 0.35f * s;
    if (name == "afraid") both(k.browIn, 1.15f), both(k.browMid, 0.55f), both(k.browOut, 0.25f), k.knit += 0.6f * s, both(k.wide, 1.0f), k.jaw += 0.2f * s, both(k.stretch, 0.6f), both(k.corner, -0.45f), k.lowerLip += 0.4f * s, k.foreheadLines += 0.35f * s;
    if (name == "disgusted") both(k.browIn, -0.65f), k.knit += 0.6f * s, both(k.squint, 0.6f), both(k.shut, 0.15f), k.sneer += 1.0f * s, k.upperLip += 0.35f * s, both(k.corner, -0.5f), both(k.cheek, 0.4f), k.pout += 0.2f * s, k.creases += 0.5f * s;
    if (name == "tired") both(k.shut, 0.5f), both(k.browMid, -0.3f), both(k.browOut, -0.45f), both(k.corner, -0.25f), k.eyeBags += 0.6f * s, k.sag += 0.2f * s;
    if (name == "stern") both(k.browIn, -0.5f), both(k.browMid, -0.3f), k.knit += 0.45f * s, k.tight += 0.6f * s, both(k.corner, -0.2f), both(k.squint, 0.25f), k.jawDefinition += 0.25f * s;
    if (name == "wink") k.shut[1] += 1.0f, k.squint[1] += 0.7f * s, k.cheek[1] += 0.75f * s, k.corner[1] += 0.85f * s, k.stretch[1] += 0.65f * s, k.corner[0] += 0.4f * s, k.stretch[0] += 0.3f * s, k.browMid[1] -= 0.35f * s, k.browOut[0] += 0.35f * s, k.smileLines += 0.25f * s;
    if (name == "sleep") both(k.shut, 0.0f), k.shut[0] = k.shut[1] = 1.0f, k.jaw += 0.03f * s;
}
} // namespace

String headName(const custom::Traits& t, u32& version) {
    version = 0;
    for (const char c : t.choice("face.head")) version = c >= '0' && c <= '9' ? version * 10 + static_cast<u32>(c - '0') : version;
    version = max(version, 1u);
    const char* const kind = t.isSpecies("elf") ? "Elf" : t.isSpecies("dwarf") ? "Dwarf" : t.isSpecies("orc") ? "Orc" : t.isSpecies("gnome") ? "Gnome" : t.isSpecies("fenhorn") ? "Fenhorn" : t.isSpecies("cinderscale") ? "Cinder" : "Human";
    return String::format("HeadOwn%s%s", kind, t.female() ? "F" : "M");
}

Knobs knobsOf(const custom::Traits& t) {
    Knobs k;
    const struct {
        const char* id;
        f32 Knobs::* of;
    } kSliders[] = {
        {"face.headSize", &Knobs::headSize}, {"face.headWidth", &Knobs::headWidth}, {"face.headLength", &Knobs::headLength}, {"face.headHeight", &Knobs::headHeight}, {"face.headBack", &Knobs::headBack}, {"face.forehead", &Knobs::forehead}, {"face.foreheadSlope", &Knobs::foreheadSlope},
        {"face.temples", &Knobs::temples}, {"face.brow", &Knobs::brow}, {"face.width", &Knobs::width}, {"face.length", &Knobs::length}, {"face.fullness", &Knobs::fullness}, {"face.asymmetry", &Knobs::asymmetry},
        {"face.jawWidth", &Knobs::jawWidth}, {"face.jawHeight", &Knobs::jawHeight}, {"face.jawDefinition", &Knobs::jawDefinition}, {"face.chinWidth", &Knobs::chinWidth}, {"face.chinLength", &Knobs::chinLength}, {"face.chinForward", &Knobs::chinForward}, {"face.cheekboneHeight", &Knobs::cheekboneHeight}, {"face.cheekbones", &Knobs::cheekbones},
        {"face.cheeks", &Knobs::cheeks}, {"face.cheekHollow", &Knobs::cheekHollow}, {"face.dimples", &Knobs::dimples}, {"face.cleft", &Knobs::cleft},
        {"face.eyeSize", &Knobs::eyeSize}, {"face.eyeWidth", &Knobs::eyeWidth}, {"face.eyeHeight", &Knobs::eyeHeight}, {"face.eyeSpacing", &Knobs::eyeSpacing}, {"face.eyeDepth", &Knobs::eyeDepth}, {"face.eyeAngle", &Knobs::eyeAngle}, {"face.eyeOpen", &Knobs::eyeOpen}, {"face.lidUpper", &Knobs::lidUpper}, {"face.lidLower", &Knobs::lidLower},
        {"face.browHeight", &Knobs::browHeight}, {"face.browAngle", &Knobs::browAngle}, {"face.browArch", &Knobs::browArch}, {"face.browSpacing", &Knobs::browSpacing},
        {"face.noseLength", &Knobs::noseLength}, {"face.noseWidth", &Knobs::noseWidth}, {"face.noseForward", &Knobs::noseForward}, {"face.bridgeHeight", &Knobs::bridgeHeight}, {"face.bridgeWidth", &Knobs::bridgeWidth}, {"face.noseHump", &Knobs::noseHump}, {"face.noseTip", &Knobs::noseTip}, {"face.noseTipAngle", &Knobs::noseTipAngle}, {"face.nostrils", &Knobs::nostrils},
        {"face.nostrilWidth", &Knobs::nostrilWidth}, {"face.nostrilShape", &Knobs::nostrilShape},
        {"face.mouthWidth", &Knobs::mouthWidth}, {"face.mouthHeight", &Knobs::mouthHeight}, {"face.mouthPlace", &Knobs::mouthPlace}, {"face.lipUpper", &Knobs::lipUpper}, {"face.lipLower", &Knobs::lipLower}, {"face.lipFull", &Knobs::lipFull}, {"face.mouthCorners", &Knobs::mouthCorners}, {"face.smile", &Knobs::smile},
        {"face.creases", &Knobs::creases}, {"face.smileLines", &Knobs::smileLines}, {"face.eyeBags", &Knobs::eyeBags}, {"face.crowsFeet", &Knobs::crowsFeet}, {"face.foreheadLines", &Knobs::foreheadLines},
    };
    for (const auto& one : kSliders) k.*one.of = t.share(one.id);
    choices(t, k);
    aging(t.aged(), k);
    expression(t, k);
    // Together they may ask for more than a face can bear
    const auto within = [](f32& v, f32 most) { v = clamp(v, -most, most); };
    f32* const most[] = {&k.headWidth, &k.headLength, &k.headHeight, &k.temples, &k.brow, &k.width, &k.fullness, &k.jawWidth, &k.chinWidth, &k.cheekbones, &k.cheeks, &k.eyeSpacing, &k.eyeDepth, &k.eyeAngle, &k.bridgeHeight, &k.noseLength, &k.nostrils};
    for (f32* const v : most) within(*v, 1.35f);
    f32* const some[] = {&k.eyeWidth, &k.lipUpper, &k.lipLower, &k.lipFull, &k.eyeOpen, &k.eyeHeight, &k.noseHook, &k.mouthCorners, &k.browAngle};
    for (f32* const v : some) within(*v, 1.2f);
    f32* const strong[] = {&k.noseWidth, &k.noseForward, &k.noseTip, &k.noseTipAngle, &k.noseHump, &k.bridgeWidth, &k.snoutLength, &k.snoutWidth, &k.snoutHeight, &k.snoutHook, &k.mouthWidth};
    for (f32* const v : strong) within(*v, 1.6f);
    f32* const shares[] = {&k.creases, &k.smileLines, &k.eyeBags, &k.crowsFeet, &k.foreheadLines, &k.cheekHollow, &k.hood, &k.shut[0], &k.shut[1]};
    for (f32* const v : shares) *v = saturate(*v);
    return k;
}

Face faceOf(const custom::Traits& traits) {
    Face face = rowOf(traits).face;
    static constexpr Vec3 kJoint{0.0f, 1.58f, 0.005f}; // of the head, in the skeleton that all parts were made for
    eachPlace(face, [](Vec3& p) { p = p + kJoint; });
    return face;
}

Shaper::Shaper(const custom::Traits& traits, const animation::Skeleton& made) : k(knobsOf(traits)), m_female(traits.female()), m_heavy(traits.isSpecies("orc") && !traits.female() ? 1.0f : 0.0f) {
    if (m_heavy > 0.0f) k.smileLines = max(k.smileLines, 1.0f), k.creases = max(k.creases, 0.85f); // a grim face by itself
    const u32 head = made.find(Name("head"));
    m_joint = head == animation::kNoJoint ? Vec3{0.0f, 1.58f, 0.005f} : inverse(made.inverseBind[head]).transformPoint({});
    m = rowOf(traits).face;
    eachPlace(m, [](Vec3& p) { p.z = -p.z; });
    m_eyeScale = 1.0f + 0.17f * k.eyeSize;
    m_wry = (mixLuck(traits.seed(), 611) % 2 ? 1.0f : -1.0f) * k.asymmetry;
    m_eyeSlant = slant(m.eye);
    for (u32 side = 0; side < 2; ++side) {
        const Vec3 d = skull(m.eye) + broad(m.eye, side ? -1.0f : 1.0f);
        const f32 wry = side ? -m_wry : m_wry;
        m_eyeBy[side] = m.eye + d;
        m_eyeAt[side] = m.eye + d + Vec3{0.0058f * k.eyeSpacing, 0.0036f * wry, 0.0052f * k.eyeDepth};
    }
}

// --- The head as a whole ------------------------------------------------------------------------------------------------------

Vec3 Shaper::skull(Vec3 q) const {
    const f32 neck = smoothstep(-0.055f, -0.008f, q.y + 0.35f * max(q.z - 0.02f, 0.0f) * 0.3f);
    if (neck <= 0.0f) return {};
    Vec3 d;
    const f32 above = smoothstep(0.06f, 0.13f, q.y), behind = smoothstep(0.03f, -0.05f, q.z);
    d.x += q.x * k.headWidth * 0.115f * lerp(0.55f, 1.0f, above);
    d.z += k.headLength * (q.z < 0.0f ? q.z * 0.17f : q.z * 0.07f);
    if (q.y > m.eye.y) d.y += (q.y - m.eye.y) * k.headHeight * 0.17f;
    if (k.headBack != 0.0f) {
        const f32 w = behind * bump((q.y - 0.125f) / 0.115f);
        d.z -= k.headBack * 0.0125f * w;
        if (k.headBack < 0.0f) d.x += q.x * -k.headBack * 0.05f * w; // it has to go somewhere
    }
    // The skull that hair and hats were made for is a wide one: a face is narrower, and all that sits on it goes along
    if (m.snout <= 0.0f) d.x -= q.x * (m_female ? 0.078f : 0.066f) * smoothstep(-0.03f, 0.05f, q.y) + q.x * m_heavy * 0.075f * smoothstep(0.045f, 0.10f, q.y);
    const f32 brow = m.brow[2].y, top = m.crown.y, front = smoothstep(-0.035f, 0.05f, q.z), high = saturate((q.y - brow) / (top - brow));
    if (k.foreheadSlope != 0.0f) d.z -= k.foreheadSlope * 0.020f * high * high * (3.0f - 2.0f * high) * front;
    if (k.forehead != 0.0f) {
        d.y += k.forehead * 0.0110f * smoothstep(brow, m.hairline.y, q.y) * lerp(0.6f, 1.0f, front);
        d.z += k.forehead * 0.0055f * front * bump((q.y - lerp(brow, m.hairline.y, 0.75f)) / 0.055f);
    }
    if (k.temples != 0.0f) d.x += k.temples * (k.temples > 0.0f ? 0.0070f : 0.0050f) * around(q, m.temple, {0.050f, 0.048f, 0.062f}) * aside(q.x);
    if (k.square != 0.0f) {
        const f32 corner = saturate(q.x / 0.06f) * saturate((q.y - 0.13f) / 0.05f);
        d.x += k.square * 0.0085f * corner, d.y += k.square * (0.0030f * bump((q.x - 0.040f) / 0.045f) * smoothstep(0.13f, 0.20f, q.y));
    }
    if (k.crest != 0.0f) {
        const f32 up = smoothstep(0.125f, 0.19f, q.y), back = smoothstep(0.10f, 0.02f, q.z) * smoothstep(-0.125f, -0.09f, q.z);
        d.y += k.crest * up * (0.0090f * bump(q.x / 0.013f) * back + 0.0050f * bump((q.x - 0.036f) / 0.012f) * back), d.z += k.crest * 0.0050f * bump(q.x / 0.012f) * front * smoothstep(brow + 0.01f, m.hairline.y, q.y);
        d.z -= k.crest * 0.0070f * bump(q.x / 0.013f) * behind * smoothstep(0.06f, 0.12f, q.y);
    }
    if (k.flatTop != 0.0f) d.y -= k.flatTop * max(q.y - (top - 0.022f), 0.0f) * 0.75f;
    const f32 grown = 1.0f + 0.12f * k.headSize;
    d = d * grown + Vec3{q.x, q.y + 0.012f, q.z + 0.010f} * (grown - 1.0f);
    return d * neck;
}

// --- The face -----------------------------------------------------------------------------------------------------------------

Vec3 Shaper::broad(Vec3 q, f32 side, i32 lip) const {
    const u32 s = side < 0.0f ? 1u : 0u;
    const f32 neck = smoothstep(-0.055f, -0.012f, q.y), front = smoothstep(-0.03f, 0.04f, q.z), wry = side < 0.0f ? -m_wry : m_wry;
    if (neck <= 0.0f) return {};
    Vec3 d;
    const Vec3 out = outOf(q);
    const f32 chinY = m.chin.y, eyeY = m.eye.y;
    if (k.width != 0.0f) d.x += q.x * k.width * 0.125f * falls(eyeY + 0.01f, eyeY + 0.075f, q.y) * smoothstep(-0.05f, 0.02f, q.z);
    if (k.length != 0.0f) d.y -= k.length * 0.0135f * smoothstep(eyeY - 0.004f, chinY + 0.010f, q.y) * front;
    // The jaw, from its corner to the chin
    const Vec3 way = Vec3{0.012f, m.chin.y - 0.004f, m.chin.z - 0.012f} - m.jaw, off = q - m.jaw;
    const f32 along = saturate(dot(off, way) / dot(way, way));
    const Vec3 beside = off - way * along;
    const f32 line = bump(length(beside) / 0.036f), corner = around(q, m.jaw, {0.040f, 0.045f, 0.058f}), body = max(corner, line * lerp(1.0f, 0.25f, along));
    if (k.jawWidth != 0.0f) d.x += (k.jawWidth * 0.0100f + wry * 0.0042f) * body * aside(q.x);
    else d.x += wry * 0.0042f * body * aside(q.x);
    if (k.jawHeight != 0.0f) d.y -= k.jawHeight * 0.0115f * max(corner, line * 0.45f) * aside(q.x);
    if (k.jawDefinition != 0.0f) {
        const f32 flat = 1.0f - smoothstep(0.7f, 1.0f, along) * 0.6f, below = beside.y;
        d = d + out * (k.jawDefinition * flat * aside(q.x) * (0.0026f * bump(length(beside) / 0.017f) * (k.jawDefinition > 0.0f ? 1.0f : 0.5f) - (k.jawDefinition > 0.0f ? 0.0020f : 0.0010f) * (bump((below - 0.024f) / 0.018f) + bump((below + 0.018f) / 0.016f)) * bump(beside.x / 0.03f)));
    }
    if (k.chinWidth != 0.0f || k.chinLength != 0.0f || k.chinForward != 0.0f) {
        const f32 w = around(q, m.chin, {0.042f, 0.034f, 0.045f});
        d.x += q.x * k.chinWidth * 0.55f * around(q, m.chin, {0.045f, 0.032f, 0.045f});
        const f32 low = max(w, bump(q.x / 0.042f) * smoothstep(m.lipLow[0].y - 0.002f, chinY, q.y) * smoothstep(m.chin.z - 0.05f, m.chin.z - 0.01f, q.z));
        d.y -= k.chinLength * 0.0125f * low, d.z += k.chinForward * 0.0120f * low;
    }
    // Cheeks
    const Vec3 bone = m.cheekbone;
    if (k.cheekbones != 0.0f) d = d + Vec3{0.75f, 0.0f, 0.55f} * (k.cheekbones * 0.0062f * around(q, bone + Vec3{0.006f, 0.002f + 0.006f * k.cheekboneHeight, -0.008f}, {0.036f, 0.0240f, 0.044f}));
    if (k.cheekboneHeight != 0.0f) d.y += k.cheekboneHeight * 0.0085f * around(q, bone + Vec3{0.004f, -0.002f, -0.006f}, {0.034f, 0.026f, 0.042f});
    if (k.cheeks != 0.0f) d = d + Vec3{0.62f, -0.1f, 0.62f} * (k.cheeks * 0.0072f * around(q, m.cheek + Vec3{0.0f, 0.004f, 0.0f}, {0.034f, 0.032f, 0.036f}));
    if (k.cheekHollow != 0.0f) d = d - Vec3{0.72f, 0.0f, 0.5f} * (k.cheekHollow * 0.0076f * around(q, lerp(m.cheek, m.jaw, 0.30f) + Vec3{0.002f, 0.007f, 0.0f}, {0.040f, 0.034f, 0.044f}));
    if (k.fullness != 0.0f) {
        const f32 cheek = around(q, m.cheek + Vec3{0.004f, -0.004f, -0.014f}, {0.056f, 0.056f, 0.066f}), w = min(cheek + 0.45f * bump(length(beside) / 0.045f), 1.0f);
        d = d + out * (k.fullness * (k.fullness > 0.0f ? 0.0088f : 0.0062f) * w * aside(q.x));
        const f32 under = around(q, m.chinLow + Vec3{0.0f, -0.006f, -0.018f}, {0.054f, 0.030f, 0.056f});
        d.y -= max(k.fullness, 0.0f) * 0.0085f * under, d.z += max(k.fullness, 0.0f) * 0.0045f * under;
    }
    if (k.sag != 0.0f) { // what age does: cheeks slide to the jaw, and the jaw loses its line
        d.y -= k.sag * 0.0050f * around(q, m.cheek, {0.036f, 0.036f, 0.045f});
        const Vec3 jowl = lerp(m.jaw, m.chin, 0.58f) + Vec3{0.004f, -0.001f, 0.004f};
        d = d + Vec3{0.45f, -0.80f, 0.15f} * (k.sag * 0.0062f * around(q, jowl, {0.022f, 0.018f, 0.026f}));
        d.y -= k.sag * 0.0065f * bump((q.x - 0.012f) / 0.012f) * smoothstep(-0.055f, -0.02f, q.y) * falls(-0.012f, 0.005f, q.y) * front;
        d = d - out * (k.sag * 0.0030f * around(q, m.temple, {0.03f, 0.03f, 0.035f}));
    }
    if (k.brow != 0.0f) {
        f32 t = 0.0f;
        const f32 away = fromLine(q, m.brow, 5, t), w = bump(away / 0.0155f) * (1.0f - 0.45f * t), mid = around(q, {0.0f, m.brow[0].y + 0.001f, m.brow[0].z}, {0.016f, 0.012f, 0.03f});
        d = d + Vec3{0.25f, -0.15f, 1.0f} * (k.brow * 0.0068f * max(w, 0.8f * mid));
    }
    // Dimples lie a little outside of the corners of the mouth
    const Vec3 mouthEnd = m.lips[6];
    if (k.dimples > 0.0f) d = d - out * (k.dimples * 0.0034f * around(q, mouthEnd + (m.snout > 0.0f ? Vec3{0.001f, 0.0060f, -0.004f} : Vec3{0.0125f, 0.0040f, -0.006f}), {0.0062f, 0.0095f, 0.018f}));
    if (k.cleft > 0.0f) d.z -= k.cleft * 0.0034f * bump(q.x / 0.0055f) * around(q, m.chin + Vec3{0.0f, -0.002f, 0.0f}, {0.03f, 0.0185f, 0.04f});
    if (wry != 0.0f) d.y += wry * 0.0026f * around(q, m.cheekbone, {0.04f, 0.04f, 0.05f});
    d = d + brows(q, s) + mouth(q, s, lip) + lines(q);
    if (m.snout > 0.0f || k.muzzle != 0.0f) d = d + snout(q);
    if (m.snout <= 0.0f) d = d + nose(q);
    return d * neck;
}

Vec3 Shaper::brows(Vec3 q, u32 s) const {
    if (q.y < m.eye.y || q.y > m.hairline.y + 0.02f || q.z < 0.0f) return {};
    Vec3 d;
    const f32 wry = s ? -m_wry : m_wry;
    // Three handles: at the nose, in the middle and at the end
    const f32 up = falls(m.brow[2].y, m.hairline.y, q.y) * smoothstep(m.eye.y + 0.006f, m.brow[2].y - 0.004f, q.y);
    if (up <= 0.0f) return d;
    const f32 at = q.x, a0 = m.brow[0].x, a2 = m.brow[2].x, a4 = m.brow[4].x;
    const f32 in = falls(a0, a2, at), end = smoothstep(a2, a4, at) * falls(a4 + 0.006f, a4 + 0.026f, at), mid = max(1.0f - in - smoothstep(a2, a4, at), 0.0f);
    const f32 lift = 0.0070f * k.browHeight + 0.0022f * wry;
    f32 dy = lift * (in + mid + end);
    dy += k.browAngle * (-0.0050f * in + 0.0048f * end) + k.browArch * (0.0052f * mid * bump((at - lerp(a2, a4, 0.25f)) / 0.018f) - 0.0022f * end);
    dy += 0.0075f * (k.browIn[s] * in + k.browMid[s] * mid + k.browOut[s] * end);
    d.y = dy * up;
    const f32 together = (0.0036f * k.knit - 0.0052f * k.browSpacing) * bump((at - a0) / 0.022f) * aside(at);
    d.x = -together * up + 0.0022f * k.browSpacing * end * up;
    if (k.knit > 0.0f) d.z += k.knit * 0.0022f * up * bump((at - a0 * 0.75f) / 0.007f) - k.knit * 0.0016f * up * bump(at / 0.0035f);
    return d;
}

// --- Nose ---------------------------------------------------------------------------------------------------------------------

Vec3 Shaper::nose(Vec3 q) const {
    const Vec3 tip = m.noseTip, base = m.noseBase, wing = m.wing, root = m.noseRoot;
    if (q.x > wing.x + 0.022f || q.y > root.y + 0.014f || q.y < m.lips[0].y || q.z < base.z - 0.030f) return {};
    Vec3 d;
    const f32 down = saturate((root.y - q.y) / (root.y - base.y)), below = falls(0.0f, (base.y - m.lipTop[1].y) * 0.95f, base.y - q.y), high = falls(root.y - 0.002f, root.y + 0.013f, q.y);
    const f32 near = falls(wing.x, wing.x + 0.018f, q.x) * smoothstep(base.z - 0.030f, base.z - 0.008f, q.z), narrow = falls(0.004f, 0.0165f, q.x) * near, juts = saturate((q.z - base.z + 0.006f) / (tip.z - base.z)) * near * falls(0.001f, 0.0065f, base.y - q.y);
    d.y -= k.noseLength * (k.noseLength > 0.0f ? 0.0058f : 0.0054f) * smoothstep(0.12f, 0.95f, down) * below * near;
    d.x += q.x * near * below * high * (k.noseWidth * (k.noseWidth > 0.0f ? 0.38f : 0.30f) * smoothstep(0.35f, 0.85f, down) + k.bridgeWidth * 0.42f * falls(0.55f, 0.95f, down));
    d.z += (k.noseForward > 0.0f ? 0.0115f : 0.0052f) * k.noseForward * juts * smoothstep(0.05f, 0.75f, down);
    d.z += (k.bridgeHeight > 0.0f ? 0.0056f : 0.0040f) * k.bridgeHeight * narrow * bump((down - 0.22f) / 0.62f);
    d.z += k.noseHump * 0.0036f * narrow * bump((down - 0.45f) / 0.33f);
    if (k.noseHook != 0.0f) d.y -= k.noseHook * 0.0070f * juts * juts * smoothstep(0.55f, 0.9f, down), d.z += k.noseHook * 0.0016f * juts;
    if (k.noseTip != 0.0f) {
        const Vec3 middle = tip - Vec3{0.0f, 0.0008f, 0.0072f}, from = q - middle;
        d = d + from * (k.noseTip * 0.40f * around(q, middle, {0.0165f, 0.0140f, 0.0175f}));
    }
    if (k.noseTipAngle != 0.0f) {
        const f32 w = juts * smoothstep(0.42f, 0.85f, down);
        d.y += k.noseTipAngle * 0.0052f * w, d.z -= abs(k.noseTipAngle) * 0.0010f * w;
    }
    const Vec3 hole = m.nostril;
    if (k.nostrils != 0.0f) {
        const f32 w = around(q, hole, {0.0105f, 0.0095f, 0.0130f});
        d = d + Vec3{(q.x - hole.x) * 0.68f, (q.y - hole.y) * 0.35f, (q.z - hole.z) * 0.65f} * (k.nostrils * w);
        d.x += k.nostrils * 0.0026f * around(q, wing, {0.011f, 0.012f, 0.016f});
    }
    if (k.nostrilWidth != 0.0f) d.x += k.nostrilWidth * 0.0040f * around(q, wing, {0.0110f, 0.0125f, 0.0165f}) * aside(q.x);
    if (k.nostrilShape != 0.0f) {
        const f32 w = around(q, hole, {0.0095f, 0.0080f, 0.0135f});
        d.x -= (q.x - hole.x) * 0.60f * k.nostrilShape * w, d.z += (q.z - hole.z) * 0.60f * k.nostrilShape * w;
        d.x -= k.nostrilShape * 0.0022f * around(q, wing, {0.011f, 0.012f, 0.016f}), d.y += k.nostrilShape * 0.0018f * around(q, wing + Vec3{0.0f, 0.0f, 0.004f}, {0.010f, 0.011f, 0.014f});
    }
    if (k.sneer > 0.0f) d.y += k.sneer * 0.0050f * around(q, wing, {0.014f, 0.016f, 0.020f}), d.x += k.sneer * 0.0018f * around(q, wing, {0.012f, 0.012f, 0.016f}), d.y += k.sneer * 0.0020f * narrow * bump((down - 0.5f) / 0.4f);
    return d;
}

// --- Mouth --------------------------------------------------------------------------------------------------------------------

void Shaper::lipLines(f32 a, f32& t, f32& line, f32& top, f32& low, f32& front) const {
    t = a / m.lips[6].x;
    const f32 at = clamp(t, 0.0f, 1.0f) * 6.0f;
    const u32 i = min(static_cast<u32>(at), 5u);
    const f32 f = at - static_cast<f32>(i);
    line = lerp(m.lips[i].y, m.lips[i + 1].y, f), top = lerp(m.lipTop[i].y, m.lipTop[i + 1].y, f), low = lerp(m.lipLow[i].y, m.lipLow[i + 1].y, f), front = lerp(m.lips[i].z, m.lips[i + 1].z, f);
}

f32 Shaper::jawShare(Vec3 q, i32 lip) const {
    f32 t, line, top, low, front;
    lipLines(q.x, t, line, top, low, front);
    const Vec3 end = m.lips[6], hinge = m.ear + Vec3{0.0f, -0.008f, 0.012f};
    // Behind the corner of the mouth the cheek stretches, along a line to the hinge
    if (t >= 1.0f || q.z < end.z - 0.030f) {
        const f32 back = saturate((end.z - q.z) / (end.z - hinge.z));
        if (t >= 1.0f) line = lerp(end.y, hinge.y - 0.004f, back);
    }
    const f32 v = ofLip(q.y - line, lip), edge = min(t, 1.0f), e4 = edge * edge * edge * edge;
    const f32 share = v < 0.0f ? lerp(1.0f, 0.5f + 0.5f * smoothstep(0.0f, 0.020f, -v), e4) : lerp(0.0f, 0.5f * falls(0.0f, 0.016f, v), e4);
    return share * smoothstep(-0.010f, 0.045f, q.z) * smoothstep(-0.060f, -0.012f, q.y);
}

Vec3 Shaper::withJaw(Vec3 at) const {
    Vec3 q = toFace(at);
    const Vec3 hinge = m.ear + Vec3{0.0f, -0.008f, 0.012f};
    const f32 angle = 0.46f * k.jaw, c = cos(angle), s = sin(angle), y = q.y - hinge.y, z = q.z - hinge.z;
    q.y = hinge.y + y * c - z * s, q.z = hinge.z + z * c + y * s;
    return fromFace(q);
}

Shaper Shaper::resting() const {
    Shaper calm = *this;
    Knobs& c = calm.k;
    for (u32 s = 0; s < 2; ++s) c.shut[s] = c.wide[s] = c.squint[s] = c.corner[s] = c.stretch[s] = c.cheek[s] = c.browIn[s] = c.browOut[s] = c.browMid[s] = 0.0f;
    c.knit = c.jaw = c.upperLip = c.lowerLip = c.sneer = c.pout = c.tight = 0.0f;
    return calm;
}

Vec3 Shaper::mouth(Vec3 q, u32 s, i32 lip) const {
    const Vec3 end = m.lips[6];
    Vec3 d;
    if (q.z < -0.02f || q.y > m.eye.y) return d;
    f32 t, line, top, low, front;
    lipLines(q.x, t, line, top, low, front);
    const f32 v = ofLip(q.y - line, lip), hu = max(top - line, 5e-4f), hl = max(line - low, 5e-4f), roomUp = max(m.noseBase.y - top, 0.004f), roomLow = max(low - m.chin.y, 0.006f), wide = end.x, wry = s ? -m_wry : m_wry;
    const f32 beside = falls(wide, wide + 0.030f, q.x) * smoothstep(front - 0.050f, front - 0.022f, q.z);
    const f32 upper = v >= 0.0f ? (v < hu ? v / hu : falls(0.0f, roomUp, v - hu)) : 0.0f, lower = v < 0.0f ? (-v < hl ? -v / hl : falls(0.0f, roomLow, -v - hl)) : 0.0f;
    const f32 nearLips = v >= 0.0f ? falls(hu, hu + roomUp, v) : falls(hl, hl + roomLow, -v), taper = max(1.0f - t * t, 0.0f);
    if (beside > 0.0f) {
        // Thickness: the red of the lips grows from the line between them
        const f32 more = 0.42f * k.lipFull + 0.30f * k.mouthHeight - 0.45f * k.tight, bow = k.bow * (0.40f * bump((t - 0.32f) / 0.34f) - 0.20f * bump(t / 0.30f)) + k.heart * (0.34f * bump((t - 0.20f) / 0.36f) - 0.3f * smoothstep(0.45f, 0.9f, t));
        const f32 ku = clamp(more + 0.60f * k.lipUpper + bow, -0.72f, 1.05f), kl = clamp(more + 0.60f * k.lipLower + k.heart * (0.28f * bump(t / 0.55f) - 0.35f * smoothstep(0.4f, 0.9f, t)), -0.72f, 0.95f);
        d.y += beside * taper * (upper * hu * ku - lower * hl * kl);
        const f32 bulgeUp = v >= 0.0f ? bump((v - hu * 0.45f) / (hu * 1.25f)) : 0.0f, bulgeLow = v < 0.0f ? bump((-v - hl * 0.45f) / (hl * 1.25f)) : 0.0f, joined = bump(v / 0.0030f);
        d.z += beside * taper * (bulgeUp * (0.0026f * k.lipUpper + 0.0026f * k.lipFull - 0.0024f * k.tight + 0.0012f * k.heart) + bulgeLow * (0.0028f * k.lipLower + 0.0028f * k.lipFull - 0.0024f * k.tight) + joined * 0.0008f * k.lipFull);
        if (k.lipFull != 0.0f || k.pout != 0.0f) d.z += beside * nearLips * taper * (0.0012f * k.lipFull + 0.0058f * k.pout);
        // Width: up to the corners all is stretched, beyond them the cheeks give way
        const f32 kw = 0.21f * k.mouthWidth + 0.05f * k.smile - 0.16f * k.pout, stretch = 0.0085f * k.stretch[s] + 0.0052f * k.smile, level = v >= 0.0f ? falls(hu + 0.002f, hu + 0.022f, v) : falls(hl + 0.002f, hl + 0.024f, -v), push = min(t, 1.0f);
        d.x += level * beside * (min(q.x, wide) * kw + stretch * push * push);
        d.z -= level * beside * push * push * (0.0045f * max(k.stretch[s], 0.0f) + 0.0018f * k.smile + 0.10f * wide * max(kw, 0.0f));
        // The whole mouth, between nose and chin
        d.y += k.mouthPlace * (m.snout > 0.0f ? 0.0022f : 0.0052f) * nearLips * beside;
        // What one sees of teeth
        const f32 across = max(1.0f - sq(q.x / (wide + 0.010f)), 0.0f), up = v >= 0.0f ? (v < hu ? 1.0f : falls(0.0f, roomUp, v - hu)) : 0.0f, sink = v < 0.0f ? (-v < hl ? 1.0f : falls(0.0f, roomLow, -v - hl)) : 0.0f;
        const f32 lifted = k.upperLip * 0.0066f * across + k.sneer * 0.0050f * bump((q.x - wide * 0.55f) / 0.016f) + max(k.mouthHeight, 0.0f) * 0.0011f * across, lowered = k.lowerLip * 0.0062f * across + max(k.mouthHeight, 0.0f) * 0.0011f * across;
        d.y += beside * (up * lifted - sink * lowered);
        if (v >= 0.0f && lifted > 0.0f) d.y -= beside * lifted * 0.22f * (v < hu ? v / hu : 0.0f); // a lip that is drawn becomes thinner
    }
    // Corners
    const f32 corner = around(q, end, {0.024f, 0.022f, 0.040f}) * smoothstep(0.25f, 0.95f, t);
    d.y += corner * (0.0050f * k.mouthCorners + 0.0098f * k.corner[s] + 0.0034f * wry + 0.0030f * k.smile);
    // Cheeks that a smile pushes up
    if (k.cheek[s] != 0.0f) d = d + Vec3{0.20f, 0.52f, 0.62f} * (k.cheek[s] * 0.0078f * around(q, lerp(m.cheek, m.cheekbone, 0.55f) + Vec3{-0.006f, 0.0f, 0.004f}, {0.026f, 0.022f, 0.032f}));
    // The jaw turns around its hinge
    if (k.jaw != 0.0f) {
        const f32 share = jawShare(q, lip);
        if (share > 0.0f) {
            const Vec3 turned = toFace(withJaw(fromFace(q)));
            d = d + (turned - q) * share;
            d.x -= q.x * 0.10f * k.jaw * share * falls(wide, wide + 0.03f, q.x) * bump(v / 0.03f); // an open mouth is narrower
        }
    }
    return d;
}

f32 Shaper::open() const {
    const Vec3 a = m.lips[0] + Vec3{0.0f, 0.0001f, 0.0f}, b = m.lips[0] - Vec3{0.0f, 0.0001f, 0.0f};
    return max((a.y + mouth(a, 0, 1).y) - (b.y + mouth(b, 0, -1).y) - 0.0002f, 0.0f);
}

// --- Muzzles ------------------------------------------------------------------------------------------------------------------

Vec3 Shaper::snout(Vec3 q) const {
    Vec3 d;
    if (m.snout > 0.0f) { // a dragon has one: along it, from the eyes to its end
        const f32 from = m.eye.z + 0.004f, s = saturate((q.z - from) / (m.noseTip.z - from)), ease = s * s * (3.0f - 2.0f * s), middle = m.lips[0].y + 0.012f;
        if (s <= 0.0f) return d;
        d.z += k.snoutLength * 0.042f * s;
        d.x += q.x * (k.snoutWidth * 0.34f * ease + k.snoutBroadTip * 0.55f * bump((s - 0.92f) / 0.34f) - k.snoutBroadTip * 0.22f * bump((s - 0.5f) / 0.3f));
        d.y += (q.y - middle) * k.snoutHeight * 0.36f * ease;
        d.y -= k.snoutHook * (0.0150f * s * s * s - 0.0060f * bump((s - 0.55f) / 0.35f)) * (q.y > middle - 0.012f ? 1.0f : 0.55f);
        if (k.snoutHook > 0.0f) d.x -= q.x * k.snoutHook * 0.30f * s * s;
        // What shapes a nose shapes the upper side and the end of the snout
        const f32 upper = smoothstep(m.lips[0].y + 0.004f, m.noseTip.y, q.y), tipward = s * s * s;
        d.z += k.noseLength * 0.018f * s + k.noseForward * 0.0090f * tipward * upper;
        d.x += q.x * (k.noseWidth * 0.30f * bump((s - 1.0f) / 0.42f) + k.bridgeWidth * 0.34f * bump((s - 0.45f) / 0.45f) * upper);
        d.y += upper * (k.bridgeHeight * 0.0080f * bump((s - 0.30f) / 0.50f) + k.noseHump * 0.0075f * bump((s - 0.58f) / 0.30f) + k.noseTipAngle * 0.0085f * tipward);
        if (k.noseTip != 0.0f) {
            const Vec3 round = lerp(m.noseTip, m.nostril, 0.5f) * Vec3{0.0f, 1.0f, 1.0f} - Vec3{0.0f, 0.0f, 0.008f};
            d = d + (q - round) * (k.noseTip * 0.32f * around(q, round, {0.045f, 0.034f, 0.036f}));
        }
        const Vec3 hole = m.nostril, off = q - hole;
        const f32 near = around(q, hole, {0.0150f, 0.0140f, 0.0170f});
        d = d + Vec3{off.x, off.y * 0.7f, off.z} * (near * 0.62f * k.nostrils) + Vec3{k.nostrilWidth * 0.0055f, 0.0f, 0.0f} * around(q, m.wing, {0.016f, 0.016f, 0.022f});
        d = d + Vec3{off.x * -0.55f, off.y * -0.35f, off.z * 0.70f} * (near * k.nostrilShape) + Vec3{0.0f, 0.0022f * k.nostrilShape * near, 0.0f};
        return d;
    }
    // A face that gets one: the middle of it comes forward, and what is around goes with it
    const f32 middle = lerp(m.lips[0].y, m.noseBase.y, 0.55f), wide = 0.043f * (1.0f + 0.20f * k.snoutWidth), up = m.noseBridge.y + 0.012f - middle, low = middle - m.chin.y + 0.022f;
    const f32 a = q.x / wide, b = (q.y - middle) / (q.y > middle ? up : low), e = 1.0f - a * a - b * b;
    if (e <= 0.0f || q.z < 0.03f) return d;
    const f32 w = smoothstep(0.0f, 0.95f, e) * smoothstep(0.03f, 0.075f, q.z), forward = k.muzzle * (0.046f + 0.012f * k.muzzleGoat - 0.012f * k.muzzleCat);
    d.z += forward * w;
    d.x += q.x * w * (0.26f * k.snoutWidth + 0.22f * k.muzzleCat - 0.12f * k.muzzleGoat);
    d.y += (q.y - middle) * w * (0.24f * k.snoutHeight + 0.18f * k.muzzleGoat);
    // Its end: down for goats and beaks. The nose lies down on it
    d.y -= w * w * k.muzzle * (0.0130f * k.muzzleGoat + 0.0110f * max(k.snoutHook, 0.0f));
    const f32 nose = saturate((q.z - m.noseBase.z + 0.004f) / (m.noseTip.z - m.noseBase.z)) * falls(m.wing.x, m.wing.x + 0.012f, q.x) * smoothstep(m.lipTop[1].y, m.noseBase.y, q.y);
    d.z -= k.muzzle * nose * 0.0042f;
    d.x += q.x * nose * k.muzzle * (0.25f + 0.35f * k.muzzleCat);
    // A cat's lips are split, with cushions on both sides
    if (k.muzzleCat > 0.0f) d.z += k.muzzleCat * k.muzzle * (0.0065f * around(q, {0.0135f, m.lipTop[1].y + 0.002f, m.lipTop[1].z}, {0.0135f, 0.0125f, 0.03f}) - 0.0045f * bump(q.x / 0.0042f) * bump((q.y - lerp(m.lips[0].y, m.noseBase.y, 0.5f)) / 0.014f));
    return d;
}

// --- Lines --------------------------------------------------------------------------------------------------------------------

Vec3 Shaper::lines(Vec3 q) const {
    Vec3 d;
    if (q.z < 0.02f) return d;
    const Vec3 out = outOf(q), end = m.lips[6];
    const f32 fold = max(k.creases * 0.75f, k.smileLines);
    if ((fold > 0.0f || k.creases > 0.0f) && q.y < m.wing.y + 0.012f && q.y > m.chin.y - 0.01f) {
        const Vec3 way[4] = {m.wing + Vec3{0.0035f, 0.0030f, 0.0f}, lerp(m.wing, end, 0.55f) + Vec3{0.0075f, 0.0015f, 0.0f}, end + Vec3{0.0090f, 0.0010f, 0.0f}, end + Vec3{0.0085f, -0.0190f, 0.0f}};
        f32 t = 0.0f;
        const Vec3 flat{q.x, q.y, 0.0f}, line[4] = {{way[0].x, way[0].y, 0.0f}, {way[1].x, way[1].y, 0.0f}, {way[2].x, way[2].y, 0.0f}, {way[3].x, way[3].y, 0.0f}};
        const f32 away = fromLine(flat, line, 4, t), much = t < 0.66f ? fold * (1.0f - 0.35f * smoothstep(0.35f, 0.66f, t)) : lerp(fold * 0.65f, k.creases * 0.8f, saturate((t - 0.66f) / 0.10f)) * falls(0.8f, 1.0f, t);
        d = d - out * (much * 0.0026f * bump(away / 0.0042f));
        const f32 outer = q.x - lerp(lerp(line[0].x, line[2].x, saturate(t * 1.5f)), line[3].x, saturate(t * 3.0f - 2.0f)); // the cheek hangs over it
        if (outer > 0.0f) d = d + out * (much * 0.0019f * bump((away - 0.0062f) / 0.0055f));
    }
    if (k.creases > 0.0f) d.z -= k.creases * 0.0017f * bump((q.x - 0.0052f) / 0.0024f) * bump((q.y - m.brow[0].y - 0.001f) / 0.0125f);
    if (k.eyeBags > 0.0f) {
        const Gaze g = gaze(q);
        if (g.near > 0.0f) {
            f32 up, low, newUp, newLow;
            edges(clamp(g.u, -1.0f, 1.0f), 0, up, low, newUp, newLow);
            const f32 below = low - g.v, across = bump((g.u + 0.10f) / 1.25f);
            d = d + out * (k.eyeBags * across * (0.0030f * bump((below - 0.0074f) / 0.0052f) - 0.0021f * bump((below - 0.0135f) / 0.0040f)));
        }
    }
    if (k.crowsFeet > 0.0f) {
        const f32 a = m.eye.x + cos(m.tilt) * m.half, x = q.x - a + 0.001f, y = q.y - m.eye.y - sin(m.tilt) * m.half, r = sqrt(x * x + y * y);
        if (x > 0.0f && r < 0.027f) {
            const f32 angle = atan2(y, x), ray = cos(angle * 8.5f + 0.9f);
            d = d - out * (k.crowsFeet * 0.0013f * saturate(ray * 1.6f - 0.6f) * smoothstep(0.004f, 0.009f, r) * falls(0.015f, 0.026f, r) * falls(0.6f, 1.05f, abs(angle)));
        }
    }
    if (k.foreheadLines > 0.0f) {
        const f32 to = m.hairline.y - 0.002f, from = min(m.brow[2].y + 0.0125f, to - 0.024f);
        if (q.y > from && q.y < to) {
            const f32 wave = (q.y - from + 0.0016f * cos(q.x * 95.0f) + 0.0010f * sin(q.x * 210.0f)) / 0.0088f, groove = 0.5f + 0.5f * cos(wave * kTwoPi);
            d.z -= k.foreheadLines * 0.0021f * groove * groove * groove * smoothstep(from, from + 0.006f, q.y) * falls(to - 0.010f, to, q.y) * falls(0.026f, 0.052f, q.x);
        }
    }
    return d;
}

f32 Shaper::shade(Vec3 at) const {
    if (m.snout > 0.0f) return 0.0f;
    Vec3 q = toFace(at);
    q.x = abs(q.x);
    const f32 over = clamp(0.45f * k.brow - 0.30f * k.eyeDepth, 0.0f, 0.7f) + 1.0f * m_heavy;
    const Vec3 d = (q - Vec3{m.eye.x * 0.92f, lerp(m.eye.y, m.brow[2].y, 0.38f), m.eye.z + m.lid}) / Vec3{0.034f, 0.0170f, 0.045f};
    f32 dark = min(over, 1.0f) * smoothstep(1.0f, 0.25f, dot(d, d));
    if (m_heavy > 0.0f && q.z > 0.02f) { // the folds of a grim face: from the nose past the mouth, and between the brows
        const Vec3 end = m.lips[6], line[4] = {{m.wing.x + 0.0035f, m.wing.y + 0.0030f, 0.0f}, {lerp(m.wing.x, end.x, 0.55f) + 0.0075f, lerp(m.wing.y, end.y, 0.55f) + 0.0015f, 0.0f}, {end.x + 0.0090f, end.y + 0.0010f, 0.0f}, {end.x + 0.0085f, end.y - 0.0190f, 0.0f}};
        f32 t = 0.0f;
        const f32 away = fromLine({q.x, q.y, 0.0f}, line, 4, t);
        dark = max(dark, m_heavy * 0.62f * bump(away / 0.0048f) * falls(0.72f, 1.0f, t));
        dark = max(dark, m_heavy * 0.50f * bump((q.x - 0.0052f) / 0.0026f) * bump((q.y - m.brow[0].y - 0.001f) / 0.0125f));
    }
    return dark;
}

f32 Shaper::needs(Vec3 at) const {
    Vec3 q = toFace(at);
    q.x = abs(q.x);
    if (q.z < 0.02f) return 0.0f;
    f32 fine = 1.0f;
    if (k.foreheadLines > 0.08f && q.y > m.brow[2].y + 0.010f && q.y < m.hairline.y + 0.002f && q.x < 0.052f) fine = min(fine, 0.0028f);
    if (k.crowsFeet > 0.08f && around(q, {m.eye.x + m.half + 0.012f, m.eye.y + 0.001f, m.eye.z}, {0.017f, 0.017f, 0.04f}) > 0.0f) fine = min(fine, 0.0020f);
    if (k.creases > 0.08f && q.x < 0.010f && abs(q.y - m.brow[0].y) < 0.014f) fine = min(fine, 0.0021f);
    if (max(k.creases, k.smileLines) > 0.08f && q.x > m.wing.x && q.x < m.lips[6].x + 0.018f && q.y < m.wing.y + 0.004f && q.y > m.lips[6].y - 0.018f) fine = min(fine, 0.0030f);
    if (k.dimples > 0.08f && around(q, m.lips[6] + Vec3{0.0115f, 0.0035f, -0.006f}, {0.008f, 0.010f, 0.03f}) > 0.0f) fine = min(fine, 0.0018f);
    if (k.cleft > 0.08f && q.x < 0.007f && abs(q.y - m.chin.y) < 0.014f) fine = min(fine, 0.0018f);
    return fine < 1.0f ? fine : 0.0f;
}

// --- Eyes ---------------------------------------------------------------------------------------------------------------------

Shaper::Gaze Shaper::gaze(Vec3 q) const {
    const Vec3 d = q - m.eye;
    const f32 r = length(d);
    Gaze g{0.0f, 0.0f, r, 0.0f};
    if (r > 2.2f * m.lid || r < 1e-5f) return g;
    const f32 so = sin(m.out), co = cos(m.out), ahead = d.x * so + d.z * co, side = d.x * co - d.z * so;
    g.near = falls(1.13f * m.lid, 1.85f * m.lid, r) * smoothstep(-0.15f, 0.30f, ahead / r);
    if (g.near <= 0.0f) return g;
    const f32 x = atan2(side, ahead) * m.lid, z = d.y * m.lid / r, ct = cos(m.tilt), st = sin(m.tilt);
    g.u = (x * ct + z * st) / m.half, g.v = -x * st + z * ct;
    return g;
}

void Shaper::edges(f32 u, u32 s, f32& up, f32& low, f32& newUp, f32& newLow) const {
    const f32 at = (clamp(u, -1.0f, 1.0f) + 1.0f) * 4.0f;
    up = smoothAlong(m.up, 9, at), low = smoothAlong(m.low, 9, at);
    if (abs(u) >= 1.0f) up = low = 0.0f;
    const f32 u2 = min(u * u, 1.0f);
    newUp = up * max(1.0f + 0.42f * k.eyeHeight + 0.36f * k.eyeOpen + 0.42f * k.wide[s] + 0.20f * k.eyeRound * (0.6f + u2) - 0.10f * k.eyeAlmond * (0.4f + 1.6f * u2), 0.12f);
    newLow = low * max(1.0f + 0.36f * k.eyeHeight + 0.20f * k.eyeOpen + 0.30f * k.wide[s] + 0.26f * k.eyeRound * (0.6f + u2) - 0.16f * k.eyeAlmond - 0.60f * k.squint[s], 0.10f);
    newUp -= 0.0019f * k.hood * smoothstep(-0.7f, 0.9f, u) * (1.0f - u2 * u2);
    if (k.foldless > 0.0f) newUp -= 0.0010f * k.foldless * falls(-1.0f, 0.0f, u) * (1.0f - u2);
    newUp = max(newUp, newLow);
    const f32 shut = saturate(k.shut[s]), line = lerp(newLow, newUp, 0.14f) - 0.0006f * (1.0f - u2) * shut;
    newUp = lerp(newUp, line, shut), newLow = lerp(newLow, line, shut);
}

// How the lids move against the middle of the eye: along its ball, so that they keep touching it
Vec3 Shaper::lids(Vec3 q, u32 s) const {
    const Gaze g = gaze(q);
    if (g.near <= 0.0f) return {};
    f32 up, low, newUp, newLow;
    edges(g.u, s, up, low, newUp, newLow);
    constexpr f32 kRoom = 0.0155f;
    f32 v = g.v, r = g.r;
    if (v >= up) {
        const f32 t = (v - up) / kRoom;
        v += (newUp - up) * falls(0.0f, 1.0f, t);
        const f32 h = g.v - up, across = bump(g.u / 1.35f);
        r += across * (max(k.lidUpper, 0.0f) * 0.0030f * bump((h - 0.0062f) / 0.0054f) + min(k.lidUpper, 0.0f) * 0.0026f * bump((h - 0.0068f) / 0.0055f) + k.hood * 0.0016f * bump((h - 0.0058f) / 0.0048f) * smoothstep(-0.6f, 0.6f, g.u) + k.foldless * (0.0011f * bump((h - 0.0036f) / 0.0026f) + 0.0010f * bump((h - 0.0070f) / 0.0050f)));
        v -= across * (0.0018f * max(k.lidUpper, 0.0f) + 0.0012f * k.hood) * bump((h - 0.0050f) / 0.0045f);
    } else if (v <= low) {
        const f32 t = (low - v) / kRoom, h = low - g.v;
        v += (newLow - low) * falls(0.0f, 1.0f, t);
        r += bump(g.u / 1.25f) * k.lidLower * 0.0028f * bump((h - 0.0046f) / 0.0040f);
    } else v = newLow + (v - low) / max(up - low, 1e-5f) * (newUp - newLow);
    f32 u = g.u;
    const f32 width = 0.235f * k.eyeWidth;
    u += width * clamp(u, -1.0f, 1.0f) * falls(1.0f, 2.0f, abs(u));
    const f32 tilt = m.tilt + 0.12f * k.eyeAngle * g.near, ct = cos(tilt), st = sin(tilt), x = (u * ct) * m.half - v * st, z = u * st * m.half + v * ct;
    const f32 a = x / m.lid, h = clamp(z / m.lid, -0.999f, 0.999f), c = sqrt(1.0f - h * h), side = sin(a) * c, ahead = cos(a) * c, so = sin(m.out), co = cos(m.out);
    r *= 1.0f + (m_eyeScale - 1.0f);
    const Vec3 to = m.eye + Vec3{side * co + ahead * so, h, ahead * co - side * so} * r;
    return (to - q) * g.near;
}

Vec3 Shaper::moveEye(Vec3 at) const {
    Vec3 q = toFace(at);
    const u32 s = q.x < 0.0f ? 1u : 0u;
    q.x = abs(q.x);
    q = m_eyeAt[s] + (q - m.eye) * m_eyeScale;
    if (s) q.x = -q.x;
    q.x += m_eyeSlant;
    return fromFace(q);
}

Vec3 Shaper::lidEdge(f32 u, bool upper, f32 side, Vec3& outwards) const {
    f32 up, low, newUp, newLow;
    const u32 s = side < 0.0f ? 1u : 0u;
    edges(u, s, up, low, newUp, newLow);
    const f32 v = upper ? up : low, ct = cos(m.tilt), st = sin(m.tilt), x = u * ct * m.half - v * st, z = u * st * m.half + v * ct, a = x / m.lid, h = z / m.lid, c = sqrt(max(1.0f - h * h, 0.0f)), so = sin(m.out), co = cos(m.out);
    const Vec3 q = m.eye + Vec3{sin(a) * c * co + cos(a) * c * so, h, cos(a) * c * co - sin(a) * c * so} * m.lid;
    const Vec3 at = q + lids(q, s) + (m_eyeAt[s] - m.eye);
    outwards = normalize(at - m_eyeAt[s]);
    outwards = {outwards.x * (s ? -1.0f : 1.0f), outwards.y, -outwards.z};
    return fromFace({(s ? -at.x : at.x) + m_eyeSlant, at.y, at.z});
}

// ------------------------------------------------------------------------------------------------------------------------------

// What moves the middle of a face sideways, on both sides the same way: chance, and a nose that was broken
f32 Shaper::slant(Vec3 q) const {
    f32 much = 0.0f;
    if (m_wry != 0.0f) {
        const f32 front = smoothstep(0.02f, 0.07f, q.z) * smoothstep(-0.03f, 0.01f, q.y);
        much = m_wry * front * falls(0.02f, 0.06f, q.x) * (0.0050f * bump((q.y - m.noseTip.y) / 0.045f) + 0.0042f * bump((q.y - m.chin.y) / 0.040f) - 0.0022f * bump((q.y - m.lips[0].y) / 0.02f));
    }
    if (k.noseCrook != 0.0f && m.snout <= 0.0f) {
        const f32 down = (m.noseRoot.y - q.y) / (m.noseRoot.y - m.noseBase.y);
        much += k.noseCrook * falls(m.wing.x, m.wing.x + 0.016f, q.x) * smoothstep(m.noseBase.z - 0.022f, m.noseBase.z, q.z) * (0.0046f * bump((down - 0.42f) / 0.42f) - 0.0022f * bump((down - 0.95f) / 0.3f));
    }
    return much;
}

Vec3 Shaper::move(Vec3 at, bool all, i32 lip) const {
    Vec3 q = toFace(at);
    if (q.y < -0.11f) return at;
    const u32 s = q.x < 0.0f ? 1u : 0u;
    q.x = abs(q.x);
    Vec3 d = skull(q);
    f32 aslant = 0.0f;
    if (all) {
        d = d + broad(q, s ? -1.0f : 1.0f, lip), aslant = slant(q);
        const f32 r = distance(q, m.eye), reach = 2.4f * m.lid;
        if (r < reach) { // the lids go where the eye goes
            const f32 near = gaze(q).near;
            d = lerp(d + (m_eyeAt[s] - m_eyeBy[s]) * falls(1.13f * m.lid, reach, r), m_eyeAt[s] - m.eye, near) + lids(q, s);
            aslant = lerp(aslant, m_eyeSlant, near);
        }
    }
    q = q + d;
    return fromFace({(s ? -q.x : q.x) + aslant, q.y, q.z});
}

Face Shaper::shaped() const {
    Face face = m;
    eachPlace(face, [&](Vec3& p) { p = move(fromFace(p), true); });
    face.eye = moveEye(fromFace(m.eye));
    face.ball *= m_eyeScale, face.lid *= m_eyeScale, face.half *= m_eyeScale * (1.0f + 0.235f * k.eyeWidth), face.tilt += 0.12f * k.eyeAngle;
    for (u32 i = 0; i < 9; ++i) {
        f32 up, low;
        edges(-1.0f + 0.25f * static_cast<f32>(i), 0, up, low, face.up[i], face.low[i]);
        face.up[i] *= m_eyeScale, face.low[i] *= m_eyeScale;
    }
    return face;
}

} // namespace nt::packs::models::face
