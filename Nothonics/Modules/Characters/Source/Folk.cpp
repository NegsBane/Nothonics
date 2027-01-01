#include "BodyShapes.h"

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Utility.h>

namespace nt::characters {

using namespace runtime;
using namespace shapes;

// --- Words --------------------------------------------------------------------------------------------------------------------------

namespace {

template <typename E, usize N>
void word(const JsonValue& json, const char* key, const char* const (&words)[N], E& out) {
    const StringView said = json[key].asString();
    for (usize i = 0; i < N; ++i) {
        if (said == words[i]) out = static_cast<E>(i);
    }
}
void color(const JsonValue& json, const char* key, u32& out) {
    const StringView said = json[key].asString();
    if (said.size() != 7 || said[0] != '#') return;
    u32 value = 0;
    for (usize i = 1; i < 7; ++i) {
        const char c = said[i];
        const u32 digit = c >= '0' && c <= '9' ? static_cast<u32>(c - '0') : c >= 'a' && c <= 'f' ? static_cast<u32>(c - 'a' + 10) : c >= 'A' && c <= 'F' ? static_cast<u32>(c - 'A' + 10) : 16u;
        if (digit > 15) return;
        value = value << 4 | digit;
    }
    out = max(value, 1u); // 0 means none
}
void name(const JsonValue& json, const char* key, Name& out) {
    if (const StringView said = json[key].asString(); !said.empty()) out = Name(said);
}
void flag(const JsonValue& json, const char* key, bool& out) { out = json[key].asBool(out); }
void number(const JsonValue& json, const char* key, f32& out) { out = static_cast<f32>(json[key].asNumber(static_cast<f64>(out))); }

} // namespace

void readFolk(const JsonValue& json, FolkLook& look) {
    static constexpr const char* kEars[] = {"round", "pointed", "long", "fin", "none"};
    static constexpr const char* kHair[] = {"none", "short", "long", "bob", "braids", "bun", "curly", "ponytail", "mohawk", "wild"};
    static constexpr const char* kBeards[] = {"none", "small", "full"};
    static constexpr const char* kHorns[] = {"none", "swept", "bull", "single"};
    static constexpr const char* kSnouts[] = {"none", "dog", "lizard", "bull", "fish", "ape", "beak", "horse", "cat", "bat"};
    static constexpr const char* kFaces[] = {"human", "skull", "wraps", "helm", "sack", "stitches", "stone", "cyclops", "blank", "manyEyes"};
    static constexpr const char* kGarments[] = {"none", "tunic", "robe", "armor", "furs", "shroud", "dress", "apron", "vest", "coat"};
    static constexpr const char* kKin[] = {"any", "human", "elf", "dwarf", "halfling", "orc", "goblin", "giantkin", "dragonfolk"};
    static constexpr const char* kHeadgear[] = {"none", "circlet", "wizardHat", "hood", "cap", "headband", "leafCrown", "helmet", "tallHat", "straw", "scarf", "flatCap", "greatHelm", "kettleHat"};
    static constexpr const char* kFootwear[] = {"boots", "sabatons", "slippers", "bare"};
    static constexpr const char* kLegPlates[] = {"none", "greaves", "cuisses", "poleyns"};
    static constexpr const char* kHandwear[] = {"none", "gauntlets", "gloves", "bracers"};
    word(json, "kin", kKin, look.kin);
    word(json, "ears", kEars, look.ears), word(json, "hair", kHair, look.hair), word(json, "beard", kBeards, look.beard);
    word(json, "horns", kHorns, look.horns), word(json, "snout", kSnouts, look.snout), word(json, "face", kFaces, look.face);
    static constexpr const char* kSuits[] = {"any", "plate", "mail", "leather", "brigandine"};
    word(json, "suit", kSuits, look.suit);
    word(json, "garment", kGarments, look.garment), word(json, "headgear", kHeadgear, look.headgear), word(json, "footwear", kFootwear, look.footwear);
    word(json, "legPlates", kLegPlates, look.legPlates), word(json, "handwear", kHandwear, look.handwear);
    flag(json, "female", look.female), flag(json, "fists", look.fists), flag(json, "glowing", look.glowing), flag(json, "bigEyes", look.bigEyes), flag(json, "tusks", look.tusks);
    flag(json, "fangs", look.fangs), flag(json, "brow", look.brow), flag(json, "headless", look.headless), flag(json, "feathered", look.feathered), flag(json, "noLegs", look.noLegs), flag(json, "undressed", look.undressed);
    number(json, "height", look.height), number(json, "width", look.width), number(json, "belly", look.belly), number(json, "detail", look.detail);
    color(json, "skin", look.skin), color(json, "eyes", look.eyes), color(json, "hairColor", look.hairColor), color(json, "beardColor", look.beardColor), color(json, "hornColor", look.hornColor);
    color(json, "faceColor", look.faceColor), color(json, "scales", look.scales), color(json, "main", look.main), color(json, "trim", look.trim), color(json, "belt", look.belt);
    color(json, "boots", look.boots), color(json, "legs", look.legs), color(json, "plates", look.plates), color(json, "hands", look.hands), color(json, "hat", look.hat), color(json, "hatTrim", look.hatTrim);
    color(json, "tail", look.tail), color(json, "wings", look.wings), color(json, "shell", look.shell), color(json, "cape", look.cape);
    const JsonValue& wears = json["wears"];
    name(wears, "chest", look.wears.chest), name(wears, "head", look.wears.head), name(wears, "hands", look.wears.hands), name(wears, "arms", look.wears.arms);
    name(wears, "legs", look.wears.legs), name(wears, "feet", look.wears.feet), name(wears, "back", look.wears.back);
}

// --- Bodies -------------------------------------------------------------------------------------------------------------------------

namespace {

using Look = FolkLook;
constexpr Vec3 kY{0, 1, 0};

struct Tailor {
    const Look& look;
    Sculptor& sculptor;
    f32 w; // how broad
    bool bones;

    Layer& layer(FolkPart part, f32 step, f32 thicker = 0.0f) { return sculptor.layer(static_cast<u32>(part), step, thicker); }

    void torso(Layer& of) const {
        const f32 f = look.female ? 1.0f : 0.0f;
        of.egg(kChest, {0, 0.055f, 0.002f}, {0.158f * w * lerp(1.0f, 0.9f, f), 0.185f, 0.112f * w * lerp(1.0f, 0.92f, f)});
        const f32 shoulders = lerp(0.14f, 0.118f, f) * w;
        of.cone(kChest, {-shoulders, 0.158f, 0.004f}, lerp(0.052f, 0.045f, f), {shoulders, 0.158f, 0.004f}, lerp(0.052f, 0.045f, f), 0.07f);
        of.egg(kSpine, {0, 0.03f, 0}, {0.132f * w * lerp(1.0f, 0.84f, f), 0.17f, 0.095f * w * lerp(1.0f, 0.9f, f)}, 0.06f);
        of.egg(kHips, {0, 0.0f, 0.004f}, {0.152f * w * lerp(1.0f, 1.06f, f), 0.115f, 0.108f * w * lerp(1.0f, 1.04f, f)}, 0.06f);
        for (u32 side = 0; side < 2; ++side) {
            if (look.female) of.egg(kChest, {mirrored(side) * 0.066f * w, 0.055f, -0.082f * w}, {0.06f, 0.058f, 0.05f}, 0.035f);
            else of.egg(kChest, {mirrored(side) * 0.072f, 0.085f, -0.075f * w}, {0.082f, 0.06f, 0.042f}, 0.03f);
        }
        if (look.belly > 0.0f) of.egg(kSpine, {0, -0.02f, -0.045f - 0.03f * look.belly}, {(0.13f + 0.03f * look.belly) * w, 0.14f, 0.09f + 0.07f * look.belly}, 0.06f);
    }

    void head() {
        const bool skull = look.face == Look::Face::Skull, masked = look.face == Look::Face::Helm || look.face == Look::Face::Sack;
        const f32 step = 0.0062f;
        Layer& face = layer(look.face == Look::Face::Skull ? FolkPart::Bone : FolkPart::Skin, step);
        const Look::Snout snout = look.snout;
        addHead(face);
        if (!bones) face.cone(kNeck, {0, -0.05f, 0.012f}, 0.058f * min(w, 1.25f), {0, 0.1f, 0.006f}, 0.05f, 0.035f);
        else face.cone(kNeck, {0, -0.05f, 0.012f}, 0.024f, {0, 0.1f, 0.006f}, 0.022f, 0.015f);
        const f32 eyeSize = look.bigEyes ? 0.0165f : 0.0125f;
        f32 eyesAhead = -0.0775f, eyesApart = 0.031f, eyesUp = 0.102f;
        switch (snout) {
        case Look::Snout::Dog:
            face.cone(kHead, {0, 0.075f, -0.05f}, 0.043f, {0, 0.055f, -0.155f}, 0.022f, 0.03f);
            face.cone(kHead, {0, 0.035f, -0.05f}, 0.03f, {0, 0.03f, -0.13f}, 0.015f, 0.012f);
            for (u32 side = 0; side < 2; ++side) face.cone(kHead, {mirrored(side) * 0.05f, 0.185f, 0.02f}, 0.026f, {mirrored(side) * 0.07f, 0.27f, 0.015f}, 0.005f, 0.012f);
            break;
        case Look::Snout::Lizard:
            face.cone(kHead, {0, 0.08f, -0.04f}, 0.055f, {0, 0.06f, -0.165f}, 0.03f, 0.03f);
            face.cone(kHead, {0, 0.035f, -0.03f}, 0.04f, {0, 0.03f, -0.15f}, 0.022f, 0.01f);
            for (u32 side = 0; side < 2; ++side) face.cone(kHead, {mirrored(side) * 0.04f, 0.125f, -0.06f}, 0.014f, {mirrored(side) * 0.05f, 0.145f, 0.02f}, 0.012f, 0.02f), face.ball(kHead, {mirrored(side) * 0.014f, 0.078f, -0.18f}, 0.008f, 0.008f);
            eyesApart = 0.043f, eyesUp = 0.112f, eyesAhead = -0.07f;
            break;
        case Look::Snout::Bull:
        case Look::Snout::Horse:
            face.cone(kHead, {0, 0.085f, -0.04f}, 0.058f, {0, 0.03f, -0.17f}, snout == Look::Snout::Bull ? 0.047f : 0.036f, 0.04f);
            for (u32 side = 0; side < 2; ++side) {
                face.ball(kHead, {mirrored(side) * 0.022f, 0.035f, -0.212f}, 0.008f, -0.004f);
                if (snout == Look::Snout::Bull) face.cone(kHead, {mirrored(side) * 0.07f, 0.12f, 0.01f}, 0.018f, {mirrored(side) * 0.14f, 0.1f, 0.025f}, 0.01f, 0.015f);
                else face.cone(kHead, {mirrored(side) * 0.035f, 0.2f, 0.02f}, 0.018f, {mirrored(side) * 0.045f, 0.29f, 0.01f}, 0.005f, 0.015f);
            }
            eyesApart = 0.052f, eyesUp = 0.115f, eyesAhead = -0.062f;
            break;
        case Look::Snout::Fish:
            face.egg(kHead, {0, 0.05f, -0.06f}, {0.06f, 0.035f, 0.055f}, 0.03f);
            face.cone(kHead, {-0.035f, 0.05f, -0.112f}, 0.006f, {0.035f, 0.05f, -0.112f}, 0.006f, -0.006f);
            eyesApart = 0.058f, eyesUp = 0.115f, eyesAhead = -0.055f;
            break;
        case Look::Snout::Ape:
            face.egg(kHead, {0, 0.045f, -0.075f}, {0.052f, 0.042f, 0.042f}, 0.03f);
            face.cone(kHead, {-0.045f, 0.128f, -0.082f}, 0.014f, {0.045f, 0.128f, -0.082f}, 0.014f, 0.02f);
            break;
        case Look::Snout::Beak:
            eyesApart = 0.045f, eyesUp = 0.115f, eyesAhead = -0.068f;
            break;
        case Look::Snout::Cat:
        case Look::Snout::Bat:
            face.egg(kHead, {0, 0.055f, -0.085f}, {0.034f, 0.026f, 0.035f}, 0.025f);
            face.ball(kHead, {0, 0.07f, -0.118f}, 0.008f, 0.01f);
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side), up = snout == Look::Snout::Bat ? 0.32f : 0.265f;
                face.cone(kHead, {m * 0.052f, 0.18f, 0.0f}, 0.028f, {m * 0.075f, up, 0.0f}, 0.004f, 0.012f);
            }
            break;
        case Look::Snout::None:
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side), heavy = look.brow ? 0.0135f : look.female ? 0.0068f : 0.009f;
                face.cone(kHead, {m * 0.016f, 0.121f, -0.083f}, heavy, {m * 0.045f, 0.12f, -0.07f}, heavy * 0.9f, 0.02f);
                face.ball(kHead, {m * 0.036f, 0.076f, -0.062f}, look.female ? 0.017f : 0.016f, 0.03f);
                face.ball(kHead, {m * 0.031f, 0.102f, -0.092f}, skull ? 0.019f : 0.012f, skull ? -0.006f : -0.014f);
            }
            if (skull) {
                face.cone(kHead, {0, 0.085f, -0.1f}, 0.006f, {0, 0.07f, -0.098f}, 0.011f, -0.004f);
                for (u32 i = 0; i < 7; ++i) face.cone(kHead, {(static_cast<f32>(i) - 3.0f) * 0.0085f, 0.052f, -0.1f}, 0.0015f, {(static_cast<f32>(i) - 3.0f) * 0.0085f, 0.032f, -0.096f}, 0.0015f, -0.002f);
                break;
            }
            if (look.face == Look::Face::Blank) break;
            face.cone(kHead, {0, 0.107f, -0.086f}, 0.0065f, {0, 0.072f, look.female ? -0.1f : -0.103f}, look.female ? 0.0088f : 0.0105f, 0.016f);
            face.cone(kHead, {-0.017f, 0.0445f, -0.0885f}, 0.0065f, {0.017f, 0.0445f, -0.0885f}, 0.0065f, 0.01f);
            face.cone(kHead, {-0.02f, 0.0445f, -0.097f}, 0.0022f, {0.02f, 0.0445f, -0.097f}, 0.0022f, -0.004f);
            break;
        }
        if (snout == Look::Snout::None || snout == Look::Snout::Beak || snout == Look::Snout::Fish || snout == Look::Snout::Ape) {
            for (u32 side = 0; side < 2 && !skull && !masked; ++side) {
                const f32 m = mirrored(side);
                switch (look.ears) {
                case Look::Ears::Round: face.egg(kHead, {m * 0.076f, 0.092f, 0.012f}, {0.009f, 0.03f, 0.018f}, 0.008f); break;
                case Look::Ears::Pointed: face.cone(kHead, {m * 0.074f, 0.09f, 0.01f}, 0.018f, {m * 0.108f, 0.135f, 0.03f}, 0.003f, 0.01f); break;
                case Look::Ears::Long: face.cone(kHead, {m * 0.074f, 0.09f, 0.008f}, 0.017f, {m * 0.15f, 0.155f, 0.055f}, 0.003f, 0.01f); break;
                case Look::Ears::Fin:
                    for (u32 i = 0; i < 3; ++i) face.cone(kHead, {m * 0.072f, 0.09f, 0.01f}, 0.009f, {m * 0.13f, 0.06f + 0.05f * static_cast<f32>(i), 0.045f}, 0.003f, 0.012f);
                    break;
                case Look::Ears::None: break;
                }
            }
        }
        face.cut(kNeck, {0, -0.03f, 0}, {0, -1, 0});

        if (look.face == Look::Face::Blank) return;
        // Eyes: a white one with a colored middle, or one color that shines
        const auto eye = [&](Vec3 at, f32 size) {
            const bool plain = look.glowing || skull || masked;
            Layer& ball = layer(plain ? FolkPart::Eyes : FolkPart::EyeWhites, 0.0042f);
            ball.ball(kHead, at, size, 0.0f), ball.rigid = kHead;
            if (plain) return;
            Layer& iris = layer(FolkPart::Eyes, 0.0032f);
            const Vec3 out = normalize(Vec3{at.x * 4.0f, 0.0f, -1.0f});
            iris.egg(kHead, at + out * (size * 0.62f), Vec3{size * 0.56f, size * 0.62f, size * 0.5f}, 0.0f), iris.rigid = kHead;
        };
        if (look.face == Look::Face::Cyclops) eye({0, 0.112f, -0.082f}, 0.024f);
        else if (look.face == Look::Face::ManyEyes) for (u32 i = 0; i < 7; ++i) eye({(i % 3 == 0 ? 0.0f : i % 3 == 1 ? -1.0f : 1.0f) * (0.025f + 0.006f * static_cast<f32>(i / 3)), 0.085f + 0.026f * static_cast<f32>(i / 3), -0.086f + 0.007f * static_cast<f32>(i / 3)}, 0.011f);
        else for (u32 side = 0; side < 2; ++side) eye({mirrored(side) * eyesApart, eyesUp, eyesAhead - (skull ? -0.006f : 0.0f)}, skull ? 0.009f : eyeSize);

        if (masked || look.face == Look::Face::Wraps || look.face == Look::Face::Stone || look.face == Look::Face::Stitches) {
            Layer& mask = layer(FolkPart::Face, 0.007f, masked ? 0.012f : 0.005f);
            addHead(mask);
            mask.cone(kHead, {-0.05f, 0.102f, -0.115f}, 0.01f, {0.05f, 0.102f, -0.115f}, 0.01f, -0.004f);
            if (masked) mask.cone(kHead, {0, 0.02f, 0}, 0.075f, {0, -0.03f, 0}, 0.07f, 0.03f);
            mask.cut(kHead, {0, -0.04f, 0}, {0, -1, 0});
            if (look.face == Look::Face::Stitches) mask.cut(kHead, {0.0f, 0.1f, 0}, {-0.8f, -0.6f, 0});
            mask.rigid = kHead;
        }
        if (snout == Look::Snout::Beak) {
            Layer& beak = layer(FolkPart::Horns, 0.0055f);
            beak.cone(kHead, {0, 0.085f, -0.07f}, 0.03f, {0, 0.055f, -0.165f}, 0.005f, 0.01f), beak.cone(kHead, {0, 0.055f, -0.07f}, 0.02f, {0, 0.045f, -0.125f}, 0.005f, 0.008f);
            beak.rigid = kHead;
        }
        if (look.tusks || look.fangs) {
            Layer& teeth = layer(FolkPart::Bone, 0.0035f);
            const f32 ahead = snout == Look::Snout::None ? -0.094f : -0.135f;
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side);
                if (look.tusks) teeth.cone(kHead, {m * 0.021f, 0.036f, ahead}, 0.0062f, {m * 0.026f, 0.07f, ahead - 0.012f}, 0.0018f, 0.0f);
                else teeth.cone(kHead, {m * 0.011f, 0.046f, ahead - 0.001f}, 0.0034f, {m * 0.011f, 0.03f, ahead - 0.003f}, 0.001f, 0.0f);
            }
            teeth.rigid = kHead;
        }
        if (look.horns != Look::Horns::None) {
            Layer& horns = layer(FolkPart::Horns, 0.006f);
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side);
                if (look.horns == Look::Horns::Single) {
                    if (side == 0) horns.cone(kHead, {0, 0.17f, -0.075f}, 0.017f, {0, 0.33f, -0.15f}, 0.002f);
                } else if (look.horns == Look::Horns::Bull) {
                    const Vec3 way[] = {{m * 0.055f, 0.17f, 0.0f}, {m * 0.14f, 0.19f, -0.01f}, {m * 0.18f, 0.24f, -0.03f}, {m * 0.17f, 0.31f, -0.05f}};
                    horns.curve(kHead, way, 0.024f, 0.004f);
                } else {
                    const Vec3 way[] = {{m * 0.045f, 0.185f, -0.03f}, {m * 0.075f, 0.245f, 0.0f}, {m * 0.095f, 0.275f, 0.055f}, {m * 0.1f, 0.265f, 0.115f}};
                    horns.curve(kHead, way, 0.018f, 0.003f);
                }
            }
            horns.rigid = kHead;
        }
        hair();
        hat();
    }

    void hair() {
        const Look::Headgear g = look.headgear;
        const bool covered = g == Look::Headgear::Helmet || g == Look::Headgear::GreatHelm || g == Look::Headgear::Hood || g == Look::Headgear::KettleHat || look.face == Look::Face::Helm || look.face == Look::Face::Sack;
        if (look.beard != Look::Beard::None && g != Look::Headgear::GreatHelm) {
            const bool full = look.beard == Look::Beard::Full;
            Layer& beard = layer(FolkPart::Beard, 0.006f);
            beard.egg(kHead, {0, 0.032f, -0.045f}, {full ? 0.066f : 0.05f, 0.048f, 0.056f});
            beard.cone(kHead, {0, 0.008f, -0.078f}, full ? 0.044f : 0.026f, {0, full ? -0.16f : -0.055f, -0.1f}, full ? 0.016f : 0.008f, 0.03f);
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side);
                if (full) beard.cone(kHead, {m * 0.066f, 0.095f, -0.012f}, 0.011f, {m * 0.052f, 0.035f, -0.045f}, 0.018f, 0.02f);
                beard.cone(kHead, {m * 0.005f, 0.0605f, -0.1f}, 0.0078f, {m * 0.036f, 0.048f, -0.09f}, 0.006f, 0.006f);
            }
            beard.ball(kHead, {0, 0.0445f, -0.108f}, 0.0115f, -0.006f);
            beard.cut(kHead, {0, 0.066f, -0.06f}, {0, 0.93f, -0.36f});
            beard.rigid = kHead;
        }
        if (look.hair == Look::Hair::None) return;
        if (!covered && look.hair != Look::Hair::Mohawk) {
            Layer& cap = layer(FolkPart::Hair, 0.0075f, look.hair == Look::Hair::Curly || look.hair == Look::Hair::Wild ? 0.017f : 0.012f);
            addHead(cap);
            cap.cut(kHead, {0, 0.152f, -0.062f}, {0, -0.62f, -0.78f});
            cap.cut(kHead, {0, look.hair == Look::Hair::Bob ? 0.02f : 0.045f, 0.0f}, {0, -1, -0.25f});
            cap.rigid = kHead;
        }
        Layer& locks = layer(FolkPart::Hair, 0.0085f);
        const auto strands = [&](f32 length, u32 count, f32 thick) {
            locks.egg(kHead, {0, 0.1f, 0.045f}, {0.083f, 0.1f, 0.068f});
            for (u32 i = 0; i < count; ++i) {
                const f32 a = (static_cast<f32>(i) / static_cast<f32>(count - 1) - 0.5f) * 2.8f, wave = i % 2 ? 0.012f : -0.004f;
                locks.cone(kHead, {sin(a) * 0.07f, 0.07f, 0.02f + cos(a) * 0.072f}, thick, {sin(a) * 0.082f, -length - wave, 0.02f + cos(a) * 0.085f + wave}, thick * 0.66f, 0.03f);
            }
            locks.cut(kHead, {0, 0, -0.012f}, {0, 0.1f, -1});
        };
        switch (look.hair) {
        case Look::Hair::Long: strands(0.16f, 9, 0.027f); break;
        case Look::Hair::Bob: strands(0.02f, 7, 0.028f); break;
        case Look::Hair::Braids:
            for (u32 side = 0; side < 2; ++side) {
                for (u32 i = 0; i < 6; ++i) locks.ball(kHead, {mirrored(side) * 0.082f, 0.05f - 0.036f * static_cast<f32>(i), -0.012f - 0.008f * static_cast<f32>(i)}, 0.021f - 0.0012f * static_cast<f32>(i), 0.008f);
            }
            break;
        case Look::Hair::Bun: locks.ball(kHead, {0, 0.225f, 0.05f}, 0.043f); break;
        case Look::Hair::Curly:
        case Look::Hair::Wild:
            if (covered) return;
            for (u32 i = 0; i < 16; ++i) {
                const f32 a = static_cast<f32>(i) * 2.4f, up = 0.07f + 0.13f * static_cast<f32>(i) / 15.0f, out = 0.092f * sqrt(max(1.0f - square((up - 0.12f) / 0.115f), 0.06f));
                const Vec3 at{sin(a) * out, up, 0.025f + abs(cos(a)) * out * (cos(a) > 0.2f ? 1.0f : 0.2f)};
                if (look.hair == Look::Hair::Curly) locks.ball(kHead, at, 0.027f, 0.012f);
                else locks.cone(kHead, at, 0.022f, at + Vec3{sin(a) * 0.055f, 0.035f, 0.03f}, 0.004f, 0.012f);
            }
            break;
        case Look::Hair::Ponytail: {
            const Vec3 way[] = {{0, 0.17f, 0.085f}, {0, 0.17f, 0.135f}, {0, 0.07f, 0.155f}, {0, -0.06f, 0.135f}, {0, -0.15f, 0.13f}};
            locks.curve(kHead, way, 0.03f, 0.01f, 0.02f);
            break;
        }
        case Look::Hair::Mohawk:
            if (covered) return;
            for (u32 i = 0; i < 7; ++i) {
                const f32 a = -0.55f + 0.36f * static_cast<f32>(i);
                locks.cone(kHead, {0, 0.115f + cos(a) * 0.085f, sin(a) * 0.088f}, 0.017f, {0, 0.115f + cos(a) * 0.155f, 0.012f + sin(a) * 0.145f}, 0.006f, 0.012f);
            }
            break;
        default: locks.ball(kHead, {0, 0.12f, 0.04f}, 0.05f); break; // inside the cap
        }
        locks.rigid = kHead;
    }

    void hat() {
        if (look.headgear == Look::Headgear::None) return;
        const auto brim = [](Layer& of, f32 up, f32 wide, f32 thick) {
            for (u32 i = 0; i < 20; ++i) {
                const f32 a = kTwoPi * static_cast<f32>(i) / 20.0f, b = a + kTwoPi / 20.0f;
                of.cone(kHead, {sin(a) * wide, up, 0.005f + cos(a) * wide * 1.05f}, thick, {sin(b) * wide, up, 0.005f + cos(b) * wide * 1.05f}, thick, 0.012f);
            }
        };
        const auto band = [&](FolkPart part, f32 up, f32 thick, f32 high) -> Layer& {
            Layer& of = layer(part, 0.0055f, thick);
            addHead(of);
            of.cut(kHead, {0, up + high, 0}, {0, 1, 0}), of.cut(kHead, {0, up, 0}, {0, -1, 0});
            of.rigid = kHead;
            return of;
        };
        switch (look.headgear) {
        case Look::Headgear::Circlet: {
            Layer& of = band(FolkPart::HatTrim, 0.148f, 0.017f, 0.016f);
            of.cone(kHead, {0, 0.155f, -0.1f}, 0.009f, {0, 0.182f, -0.098f}, 0.004f, 0.006f);
            break;
        }
        case Look::Headgear::Headband: band(FolkPart::HatTrim, 0.135f, 0.017f, 0.026f); break;
        case Look::Headgear::Scarf: band(FolkPart::Hat, 0.13f, 0.019f, 0.12f).cone(kHead, {0.03f, 0.14f, 0.1f}, 0.018f, {0.05f, 0.05f, 0.13f}, 0.012f); break;
        case Look::Headgear::LeafCrown: {
            Layer& of = layer(FolkPart::HatTrim, 0.006f);
            for (u32 i = 0; i < 14; ++i) {
                const f32 a = kTwoPi * static_cast<f32>(i) / 14.0f;
                of.egg(kHead, {sin(a) * 0.092f, 0.158f + 0.006f * static_cast<f32>(i % 2), 0.008f + cos(a) * 0.106f}, {0.012f, 0.02f, 0.012f}, 0.006f);
            }
            of.rigid = kHead;
            break;
        }
        case Look::Headgear::Hood: {
            Layer& of = layer(FolkPart::Hat, 0.0095f, 0.026f);
            addHead(of);
            of.cone(kHead, {0, 0.17f, 0.04f}, 0.05f, {0, 0.19f, 0.12f}, 0.02f, 0.05f);
            of.cone(kHead, {0, 0.05f, 0.03f}, 0.075f, {0, -0.06f, 0.015f}, 0.095f, 0.05f);
            of.egg(kHead, {0, 0.075f, -0.125f}, {0.056f, 0.09f, 0.1f}, -0.01f);
            of.cut(kHead, {0, -0.09f, 0}, {0, -1, 0});
            break; // goes along with neck and shoulders
        }
        case Look::Headgear::WizardHat: {
            Layer& of = layer(FolkPart::Hat, 0.0085f);
            brim(of, 0.158f, 0.15f, 0.007f), brim(of, 0.162f, 0.115f, 0.014f);
            const Vec3 way[] = {{0, 0.16f, 0.005f}, {0, 0.26f, 0.015f}, {0.01f, 0.37f, 0.035f}, {0.03f, 0.45f, 0.08f}};
            of.curve(kHead, way, 0.1f, 0.008f, 0.02f), of.rigid = kHead;
            break;
        }
        case Look::Headgear::TallHat: {
            Layer& of = layer(FolkPart::Hat, 0.0085f);
            brim(of, 0.168f, 0.125f, 0.007f), of.cone(kHead, {0, 0.18f, 0.005f}, 0.085f, {0, 0.33f, 0.005f}, 0.08f, 0.01f), of.cut(kHead, {0, 0.35f, 0}, {0, 1, 0}), of.rigid = kHead;
            break;
        }
        case Look::Headgear::Straw:
        case Look::Headgear::KettleHat: {
            const FolkPart part = look.headgear == Look::Headgear::Straw ? FolkPart::Hat : FolkPart::Plates;
            Layer& of = layer(part, 0.008f, 0.0f);
            brim(of, 0.155f, look.headgear == Look::Headgear::Straw ? 0.17f : 0.128f, 0.007f), brim(of, 0.16f, 0.108f, 0.012f);
            of.egg(kHead, {0, 0.16f, 0.005f}, {0.097f, 0.085f, 0.108f}, 0.012f), of.cut(kHead, {0, 0.147f, 0}, {0, -1, 0}), of.rigid = kHead;
            break;
        }
        case Look::Headgear::Cap:
        case Look::Headgear::FlatCap: {
            Layer& of = layer(FolkPart::Hat, 0.008f, 0.02f);
            addHead(of);
            of.cut(kHead, {0, 0.14f, 0}, {0, -1, -0.12f});
            if (look.headgear == Look::Headgear::FlatCap) of.egg(kHead, {0, 0.2f, -0.01f}, {0.1f, 0.03f, 0.115f}, 0.02f);
            of.rigid = kHead;
            break;
        }
        case Look::Headgear::Helmet: {
            Layer& of = layer(FolkPart::Plates, 0.0065f, 0.021f);
            addHead(of);
            of.egg(kHead, {0, 0.055f, 0.03f}, {0.072f, 0.09f, 0.07f});
            of.egg(kHead, {0, 0.045f, -0.11f}, {0.047f, 0.092f, 0.095f}, -0.006f);
            of.cone(kHead, {0, 0.14f, -0.108f}, 0.0f, {0, 0.07f, -0.128f}, 0.0f, 0.004f), of.cone(kHead, {0, 0.225f, 0.075f}, 0.0f, {0, 0.2f, -0.065f}, 0.0f, 0.012f);
            of.cut(kHead, {0, -0.015f, 0}, {0, -1, 0}), of.rigid = kHead;
            break;
        }
        case Look::Headgear::GreatHelm: {
            Layer& of = layer(FolkPart::Plates, 0.0068f);
            of.cone(kHead, {0, 0.19f, 0.002f}, 0.105f, {0, 0.0f, 0.002f}, 0.112f, 0.0f);
            of.cone(kHead, {0, 0.1f, -0.14f}, 0.01f, {0, 0.03f, -0.13f}, 0.004f, 0.03f);
            for (u32 side = 0; side < 2; ++side) of.cone(kHead, {mirrored(side) * 0.016f, 0.105f, -0.14f}, 0.0055f, {mirrored(side) * 0.075f, 0.11f, -0.105f}, 0.0055f, -0.002f);
            of.cut(kHead, {0, 0.235f, 0}, {0, 1, 0}), of.cut(kHead, {0, -0.04f, 0}, {0, -1, 0}), of.rigid = kHead;
            Layer& trim = layer(FolkPart::HatTrim, 0.0055f);
            trim.cone(kHead, {0, 0.23f, -0.107f}, 0.005f, {0, -0.03f, -0.121f}, 0.005f, 0.0f), trim.cone(kHead, {-0.05f, 0.125f, -0.105f}, 0.004f, {0.05f, 0.125f, -0.105f}, 0.004f, 0.003f), trim.rigid = kHead;
            break;
        }
        case Look::Headgear::None: break;
        }
    }

    void limbs() {
        const FolkPart flesh = bones ? FolkPart::Bone : FolkPart::Skin;
        const bool robe = look.garment == Look::Garment::Robe || look.garment == Look::Garment::Shroud, armor = look.garment == Look::Garment::Armor, furs = look.garment == Look::Garment::Furs, bare = look.garment == Look::Garment::None;
        const FolkPart cloth = armor ? FolkPart::Trim : FolkPart::Cloth;
        for (u32 side = 0; side < 2; ++side) {
            const u32 s = side ? kShoulderR : kShoulderL, e = side ? kElbowR : kElbowL, wrist = side ? kWristR : kWristL, t = side ? kThighR : kThighL, k = side ? kKneeR : kKneeL, a = side ? kAnkleR : kAnkleL;
            const f32 out = mirrored(side), thick = (look.female ? -0.006f : 0.0f) + 0.022f * (w - 1.0f);
            const bool gloved = look.handwear == Look::Handwear::Gloves || look.handwear == Look::Handwear::Gauntlets;
            // Arms
            Layer& arm = layer(flesh, 0.0075f, bones ? 0.0f : thick);
            if (bones) {
                arm.cone(s, {}, 0.022f, {0, -0.27f, 0}, 0.017f), arm.cone(e, {out * 0.01f, 0, 0}, 0.017f, {out * 0.01f, -0.25f, 0}, 0.012f, 0.01f), arm.cone(e, {-out * 0.012f, 0, 0}, 0.012f, {-out * 0.012f, -0.25f, 0}, 0.01f, 0.004f);
            } else addArm(arm, side, true, true);
            if (!robe && !furs && !bare) arm.cut(s, {0, -0.17f, 0}, {0, 1, 0});
            if (robe) arm.cut(e, {0, -0.16f, 0}, {0, 1, 0});
            arm.cut(wrist, {0, gloved ? 0.03f : -0.01f, 0}, {0, -1, 0});
            Layer& hand = layer(gloved ? look.handwear == Look::Handwear::Gauntlets ? FolkPart::Plates : FolkPart::Hands : flesh, 0.0065f, gloved ? 0.005f : 0.0f);
            addHand(hand, side, look.fists);
            hand.cone(e, {0, -0.2f, 0}, 0.029f, {0, -0.255f, 0}, 0.027f, 0.02f), hand.cut(e, {0, -0.215f, 0}, {0, 1, 0});
            if (gloved || look.handwear == Look::Handwear::Bracers) {
                Layer& cuff = layer(look.handwear == Look::Handwear::Gauntlets ? FolkPart::Plates : FolkPart::Hands, 0.0075f, 0.0125f + thick);
                addArm(cuff, side, false, true);
                cuff.cut(e, {0, look.handwear == Look::Handwear::Bracers ? -0.05f : -0.14f, 0}, {0, 1, 0}), cuff.cut(e, {0, -0.235f, 0}, {0, -1, 0}), cuff.rigid = static_cast<i32>(e);
            }
            if (!look.noLegs && !(look.garment == Look::Garment::Shroud)) {
                // Legs, from the hip into the boots
                Layer& leg = layer(furs || bare ? flesh : FolkPart::Legs, 0.0125f, bones ? 0.0f : 0.004f + thick);
                if (bones) leg.cone(t, {}, 0.03f, {0, -0.41f, 0}, 0.022f), leg.cone(k, {}, 0.026f, {0, -0.41f, 0}, 0.017f, 0.01f);
                else addLeg(leg, side);
                const bool bareFeet = look.footwear == Look::Footwear::Bare;
                if (!bareFeet) leg.cut(k, {0, -0.27f, 0}, {0, -1, 0});
                Layer& boot = layer(bareFeet ? flesh : look.footwear == Look::Footwear::Sabatons ? FolkPart::Plates : FolkPart::Boots, 0.0095f, bareFeet ? 0.0f : 0.011f + 0.5f * thick);
                const f32 top = look.footwear == Look::Footwear::Slippers ? -0.36f : -0.2f;
                boot.cone(k, {0, -0.12f, 0.01f}, bones ? 0.03f : 0.048f, {0, -0.415f, 0}, bones ? 0.022f : 0.036f);
                boot.ball(a, {0, -0.042f, 0.025f}, 0.032f), boot.cone(a, {0, -0.02f, -0.01f}, 0.032f, {out * 0.004f, -0.055f, -0.125f}, 0.028f, 0.03f), boot.egg(a, {out * 0.004f, -0.06f, -0.09f}, {0.037f, 0.028f, 0.07f}, 0.02f);
                boot.cut(k, {0, bareFeet ? -0.36f : top, 0}, {0, 1, 0}), boot.cut(a, {0, -kAnkleHeight, 0}, {0, -1, 0});
                if (look.legPlates != Look::LegPlates::None || armor) {
                    Layer& plate = layer(armor && look.legPlates == Look::LegPlates::None ? FolkPart::Cloth : FolkPart::Plates, 0.009f, 0.02f);
                    if (look.legPlates == Look::LegPlates::Cuisses) plate.cone(t, {0, -0.12f, -0.01f}, 0.08f, {0, -0.4f, -0.005f}, 0.056f), plate.cut(t, {0, -0.16f, 0}, {0, 1, 0}), plate.cut(t, {0, 0, 0.012f}, {0, 0, 1}), plate.rigid = static_cast<i32>(t);
                    else {
                        plate.cone(k, {0, 0.01f, -0.006f}, 0.05f, {0, -0.415f, 0}, 0.036f);
                        plate.cut(k, {0, 0.045f, 0}, {0, 1, 0.3f}), plate.cut(k, {0, look.legPlates == Look::LegPlates::Poleyns ? -0.05f : -0.35f, 0}, {0, -1, 0}), plate.cut(k, {0, 0, 0.01f}, {0, 0, 1}), plate.rigid = static_cast<i32>(k);
                    }
                }
            }
            if (armor) {
                Layer& pauldron = layer(FolkPart::Cloth, 0.0085f);
                pauldron.egg(s, {out * 0.012f, 0.0f, 0}, {0.088f, 0.095f, 0.09f}), pauldron.cut(s, {0, -0.055f, 0}, {-out * 0.25f, -1, 0}), pauldron.cut(s, {-out * 0.055f, 0, 0}, {-out, -0.4f, 0});
                Layer& rim = layer(FolkPart::Trim, 0.0075f, 0.004f);
                rim.egg(s, {out * 0.012f, 0.0f, 0}, {0.088f, 0.095f, 0.09f}), rim.cut(s, {0, -0.055f, 0}, {-out * 0.25f, -1, 0}), rim.cut(s, {0, -0.036f, 0}, {out * 0.25f, 1, 0}), rim.cut(s, {-out * 0.05f, 0, 0}, {-out, -0.4f, 0});
            }
            if (furs) {
                Layer& fur = layer(FolkPart::Cloth, 0.011f);
                for (u32 i = 0; i < 6; ++i) {
                    const f32 round = kTwoPi * static_cast<f32>(i) / 6.0f;
                    fur.cone(s, {out * 0.0f, 0.03f, 0}, 0.062f, {out * 0.055f + 0.055f * sin(round), -0.055f + 0.012f * static_cast<f32>(i % 2), 0.075f * cos(round)}, 0.018f, 0.025f);
                }
            }
            if (robe) { // wide sleeves
                Layer& sleeve = layer(FolkPart::Cloth, 0.0115f);
                addArm(sleeve, side, true, false);
                sleeve.cone(s, {0, -0.02f, 0}, 0.07f, {0, -0.27f, 0}, 0.062f, 0.03f), sleeve.cone(e, {0, 0, 0}, 0.062f, {0, -0.2f, 0.012f}, 0.082f, 0.02f), sleeve.cut(e, {0, -0.2f, 0}, {0, -1, 0});
                Layer& hem = layer(FolkPart::Trim, 0.0085f, 0.004f);
                hem.cone(e, {0, 0, 0}, 0.062f, {0, -0.2f, 0.012f}, 0.082f), hem.cut(e, {0, -0.2f, 0}, {0, -1, 0}), hem.cut(e, {0, -0.172f, 0}, {0, 1, 0});
            } else if (!furs && !bare) {
                Layer& sleeve = layer(cloth, 0.0115f, 0.009f + thick);
                addArm(sleeve, side, true, false);
                sleeve.cut(s, {0, -0.215f, 0}, {0, -1, 0});
            }
        }
    }

    void clothes() {
        const Look::Garment g = look.garment;
        const FolkPart flesh = bones ? FolkPart::Bone : FolkPart::Skin;
        if (g == Look::Garment::Furs || g == Look::Garment::None) {
            Layer& body = layer(flesh, 0.0135f);
            if (bones) {
                body.cone(kHips, {0, 0.02f, 0.03f}, 0.022f, {0, 0.42f, 0.045f}, 0.018f);
                for (u32 i = 0; i < 6; ++i) {
                    const f32 up = -0.06f + 0.042f * static_cast<f32>(i), wide = 0.09f + 0.045f * sin(kPi * (0.25f + 0.1f * static_cast<f32>(i)));
                    for (u32 s = 0; s < 2; ++s) body.cone(kChest, {0, up + 0.02f, 0.045f}, 0.01f, {mirrored(s) * wide, up + 0.01f, 0.0f}, 0.01f, 0.01f), body.cone(kChest, {mirrored(s) * wide, up + 0.01f, 0.0f}, 0.01f, {mirrored(s) * 0.02f, up - 0.015f, -0.085f}, 0.009f, 0.004f);
                }
                body.egg(kHips, {0, -0.01f, 0.01f}, {0.12f, 0.06f, 0.07f});
            } else torso(body);
        }
        if (g == Look::Garment::Furs) {
            Layer& cloth = layer(FolkPart::Cloth, 0.0125f, 0.02f);
            if (look.female) torso(cloth), cloth.cut(kChest, {0, 0.13f, 0}, {0, 1, 0});
            else cloth.egg(kHips, {0, 0.0f, 0.004f}, {0.152f * w, 0.115f, 0.108f * w});
            for (u32 side = 0; side < 2; ++side) cloth.cone(side ? kThighR : kThighL, {0, -0.02f, 0}, 0.09f, {mirrored(side) * 0.01f, -0.26f, 0}, 0.095f, 0.1f), cloth.cut(side ? kThighR : kThighL, {0, -0.2f, 0}, {0, -1, 0});
            if (!look.female) cloth.cut(kHips, {0, 0.055f, 0}, {0, 1, 0});
        }
        if (g == Look::Garment::None) return;
        if (g == Look::Garment::Tunic || g == Look::Garment::Armor) {
            const bool armor = g == Look::Garment::Armor;
            Layer& tunic = layer(armor ? FolkPart::Trim : FolkPart::Cloth, 0.0135f, 0.01f);
            torso(tunic);
            const f32 length = armor ? -0.17f : look.female ? -0.3f : -0.15f;
            tunic.egg(kHips, {0, -0.03f, 0.004f}, {0.162f * w, 0.16f, 0.118f * w});
            for (u32 side = 0; side < 2; ++side) {
                const u32 t = side ? kThighR : kThighL;
                tunic.cone(t, {0, -0.02f, 0.0f}, 0.096f, {mirrored(side) * 0.02f, length - 0.12f, 0.0f}, 0.112f, 0.1f), tunic.cut(t, {0, length, 0}, {0, -1, 0});
            }
            if (!armor) {
                Layer& hem = layer(FolkPart::Trim, 0.0095f, 0.0145f);
                for (u32 side = 0; side < 2; ++side) {
                    const u32 t = side ? kThighR : kThighL;
                    hem.cone(t, {0, -0.02f, 0.0f}, 0.096f, {mirrored(side) * 0.02f, length - 0.12f, 0.0f}, 0.112f, 0.1f), hem.cut(t, {0, length, 0}, {0, -1, 0}), hem.cut(t, {0, length + 0.028f, 0}, {0, 1, 0});
                }
                Layer& collar = layer(FolkPart::Trim, 0.0075f, 0.0165f);
                torso(collar);
                collar.cone(kNeck, {0, -0.12f, -0.1f}, 0.075f, {0, 0.02f, 0.0f}, 0.075f, 0.0f), collar.cut(kChest, {0, 0.165f, 0}, {0, -1, 0.35f}), collar.cut(kChest, {0, 0.215f, 0}, {0, 1, 0});
            } else {
                Layer& cuirass = layer(FolkPart::Cloth, 0.0115f, 0.024f);
                torso(cuirass);
                cuirass.cut(kHips, {0, 0.06f, 0}, {0, -1, 0}), cuirass.cut(kChest, {0, 0.185f, 0}, {0, 1, 0});
                for (u32 side = 0; side < 2; ++side) cuirass.cut(kChest, {mirrored(side) * 0.158f * w, 0.1f, 0}, {mirrored(side), 0.12f, 0});
            }
        }
        if (g == Look::Garment::Robe || g == Look::Garment::Shroud) {
            const auto skirt = [&](Layer& of) {
                torso(of);
                of.cone(kHips, {0, 0.02f, 0.004f}, 0.12f * w, {0, -0.74f, 0.02f}, 0.215f, 0.1f);
                for (u32 side = 0; side < 2; ++side) of.cone(side ? kThighR : kThighL, {0, -0.02f, 0}, 0.1f, {mirrored(side) * 0.05f, -0.4f, 0.0f}, 0.13f, 0.12f), of.cone(side ? kKneeR : kKneeL, {mirrored(side) * 0.05f, 0, 0}, 0.13f, {mirrored(side) * 0.07f, -0.4f, 0.01f}, 0.155f, 0.12f);
            };
            Layer& robe = layer(FolkPart::Cloth, 0.0145f, 0.014f);
            skirt(robe);
            robe.cut(kHips, {0, -0.86f, 0}, {0, -1, 0});
            if (g == Look::Garment::Robe) {
                Layer& hem = layer(FolkPart::Trim, 0.0115f, 0.0185f);
                skirt(hem), hem.cut(kHips, {0, -0.86f, 0}, {0, -1, 0}), hem.cut(kHips, {0, -0.81f, 0}, {0, 1, 0});
                Layer& front = layer(FolkPart::Trim, 0.0095f, 0.019f); // a band down the front
                skirt(front), front.cut(kHips, {0.03f, 0, 0}, {1, 0, 0}), front.cut(kHips, {-0.03f, 0, 0}, {-1, 0, 0}), front.cut(kHips, {0, 0, -0.03f}, {0, 0, 1}), front.cut(kHips, {0, -0.8f, 0}, {0, -1, 0}), front.cut(kChest, {0, 0.17f, 0}, {0, 1, 0});
            } else {
                for (u32 i = 0; i < 9; ++i) robe.cone(kHips, {sin(static_cast<f32>(i) * 0.7f) * 0.3f, -0.86f, 0.02f + cos(static_cast<f32>(i) * 0.7f) * 0.3f}, 0.05f, {sin(static_cast<f32>(i) * 0.7f) * 0.25f, -0.66f, 0.02f + cos(static_cast<f32>(i) * 0.7f) * 0.25f}, 0.01f, -0.01f);
            }
        }
        if (g != Look::Garment::Shroud) {
            Layer& belt = layer(FolkPart::Belt, 0.0085f, 0.027f);
            belt.egg(kHips, {0, 0.0f, 0.004f}, {0.152f * w * (look.female ? 1.04f : 1.0f), 0.115f, 0.108f * w}), belt.egg(kSpine, {0, 0.03f, 0}, {0.132f * w, 0.17f, 0.095f * w}, 0.06f);
            if (look.belly > 0.0f) belt.egg(kSpine, {0, -0.02f, -0.045f - 0.03f * look.belly}, {(0.13f + 0.03f * look.belly) * w, 0.14f, 0.09f + 0.07f * look.belly}, 0.06f);
            belt.cut(kHips, {0, 0.06f, 0}, {0, 1, 0}), belt.cut(kHips, {0, 0.018f, 0}, {0, -1, 0});
            Layer& buckle = layer(FolkPart::HatTrim, 0.0065f, 0.003f);
            buckle.egg(kHips, {0, 0.038f, -0.138f * w - 0.06f * look.belly}, {0.024f, 0.02f, 0.007f}), buckle.rigid = kHips;
        }
    }

    void rest() {
        if (look.scales) { // a belly of large plates
            Layer& belly = layer(FolkPart::Scales, 0.0085f, 0.006f);
            belly.cone(kNeck, {0, 0.08f, -0.012f}, 0.045f, {0, -0.06f, -0.03f}, 0.05f), belly.cut(kNeck, {0, 0, -0.012f}, {0, 0, 1}), belly.cut(kNeck, {0, -0.05f, 0}, {0, -1, 0});
        }
        if (look.tail) {
            Layer& tail = layer(FolkPart::Tail, 0.012f);
            const Vec3 way[] = {{0, -0.02f, 0.09f}, {0, -0.12f, 0.24f}, {0, -0.33f, 0.36f}, {0, -0.55f, 0.46f}, {0, -0.7f, 0.62f}, {0, -0.72f, 0.8f}};
            tail.curve(kHips, way, look.scales || look.snout == Look::Snout::Lizard ? 0.075f : 0.026f, 0.008f, 0.03f), tail.rigid = kHips;
        }
        if (look.shell) {
            Layer& shell = layer(FolkPart::Shell, 0.013f);
            shell.egg(kChest, {0, -0.06f, 0.12f}, {0.23f * w, 0.32f, 0.13f}), shell.cut(kChest, {0, 0, 0.07f}, {0, 0, -1}), shell.rigid = kChest;
        }
        if (look.wings) {
            Layer& wings = layer(FolkPart::Wings, 0.012f);
            for (u32 side = 0; side < 2; ++side) {
                const f32 m = mirrored(side);
                const Vec3 root{m * 0.06f, 0.1f, 0.11f}, elbow{m * 0.38f, 0.34f, 0.24f}, tip{m * 0.88f, 0.2f, 0.34f};
                wings.cone(kChest, root, 0.022f, elbow, 0.017f, 0.01f), wings.cone(kChest, elbow, 0.017f, tip, 0.007f, 0.01f);
                for (u32 i = 0; i < 4; ++i) { // skins or feathers that hang from the arm
                    const f32 t = static_cast<f32>(i) / 3.0f;
                    const Vec3 from = lerp(elbow, tip, t * 0.8f), to = Vec3{m * (0.2f + 0.52f * t), -0.42f + 0.2f * t, 0.22f + 0.06f * t}, middle = (from + to) * 0.5f, along = normalize(to - from);
                    wings.egg(kChest, middle, {0.105f, length(to - from) * 0.55f, 0.011f}, 0.02f, Quat::fromTo(kY, along));
                }
            }
            wings.rigid = kChest;
        }
    }
};

} // namespace

void makeFolkMesh(const animation::Skeleton& skeleton, const FolkLook& wanted, geometry::Mesh& mesh) {
    FolkLook look = wanted; // grown clothes are simpler
    if (look.garment == FolkLook::Garment::Dress) look.garment = FolkLook::Garment::Robe;
    else if (look.garment >= FolkLook::Garment::Apron) look.garment = FolkLook::Garment::Tunic;
    Sculptor sculptor(skeleton, &weighBody, &skeleton);
    sculptor.detail = look.detail;
    Tailor tailor{look, sculptor, look.width, look.face == FolkLook::Face::Skull};
    if (!look.headless) tailor.head();
    tailor.clothes();
    tailor.limbs();
    tailor.rest();
    sculptor.grow(mesh);
}

void makeFolkBones(const FolkLook& look, PersonKit& kit) {
    kit.look = {};
    kit.look.armor = look.garment == FolkLook::Garment::Armor, kit.look.coat = look.garment == FolkLook::Garment::Robe, kit.look.build = look.width, kit.look.fists = look.fists;
    kit.skeleton = makeHumanSkeleton();
    Array<u32> joints;
    makeHumanBones(kit.skeleton, kit.bones, kit.restBones, joints);
    kit.binding.setup(kit.skeleton, joints.span(), kit.restBones.span());
}

void makeFolk(Engine& engine, const FolkLook& look, PersonKit& kit) {
    makeFolkBones(look, kit);
    makeFolkMesh(kit.skeleton, look, kit.mesh);
    kit.materials.clear();
    if (engine.headless()) return;
    const bool metal = look.garment == FolkLook::Garment::Armor;
    const struct {
        u32 color;
        f32 roughness, metallic;
    } parts[] = {{look.skin, 0.55f, 0}, {look.hairColor, 0.7f, 0}, {look.beardColor, 0.75f, 0}, {look.eyes, 0.2f, 0}, {0xF4F1EA, 0.25f, 0}, {look.main, metal ? 0.36f : 0.86f, metal ? 0.85f : 0.0f}, {look.trim, 0.8f, 0},
                 {look.belt, 0.6f, 0}, {look.boots, 0.6f, 0}, {look.legs, 0.9f, 0}, {look.plates, 0.33f, 1}, {look.hands, 0.65f, 0}, {look.hat, 0.88f, 0}, {look.hatTrim, 0.4f, 0.8f}, {look.hornColor, 0.45f, 0},
                 {look.scales ? look.scales : look.skin, 0.5f, 0}, {look.faceColor, look.face == FolkLook::Face::Helm ? 0.35f : 0.9f, look.face == FolkLook::Face::Helm ? 1.0f : 0.0f}, {look.wings, 0.7f, 0}, {look.tail, 0.6f, 0}, {look.shell, 0.5f, 0},
                 {look.face == FolkLook::Face::Skull ? look.skin : 0xEFE6CF, 0.6f, 0}};
    static_assert(sizeof(parts) / sizeof(parts[0]) == static_cast<usize>(FolkPart::Count));
    for (u32 i = 0; i < static_cast<u32>(FolkPart::Count); ++i) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(parts[i].color), desc.roughness = parts[i].roughness, desc.metallic = parts[i].metallic;
        if (i == static_cast<u32>(FolkPart::Eyes) && look.glowing) desc.emissive = colorFromHex(look.eyes), desc.emissiveIntensity = 2600.0f;
        if (i == static_cast<u32>(FolkPart::Wings)) desc.doubleSided = true;
        kit.materials.push(engine.scene().addMaterial(desc));
    }
}

} // namespace nt::characters
