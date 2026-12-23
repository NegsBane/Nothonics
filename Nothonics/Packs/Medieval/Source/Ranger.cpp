#include <Nothonics/Packs/Medieval/Ranger.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Surfaces.h>

namespace nt::packs::medieval {

using namespace basics;

bool Ranger::make(runtime::Engine& engine, const runtime::Model& model) {
    render::Scene& scene = engine.scene();
    enum Finish : u32 { Skin, Hair, Quilt, Cloth, Lining, DarkCloth, Leather, DarkLeather, Boots, Soles, Bronze, Copper, Roots, Vines, Green, Teal, Cork, Rope, Horn, Fresh, Dry, Lavender, White, Iris, Pupil, Caps, Petals, Drops, kFinishes };
    render::MaterialId finishes[kFinishes] = {};
    // Textures are in meters: a tile of 0.2 m repeats 5 times
    const auto tile = [&](Finish which, const SurfaceTextures& textures, f32 meters) { finishes[which] = addMaterial(scene, textures, 1.0f / meters); };
    tile(Skin, makeSkin(512, colorFromHex(0x9C6849)), 0.2f);
    tile(Hair, makeHair(512, colorFromHex(0x22150E)), 0.1f);
    tile(Quilt, makeQuilt(1024, 4, colorFromHex(0x343A21), colorFromHex(0x5F5C36)), 0.2f);
    tile(Cloth, makeTooledLeather(1024, 4, colorFromHex(0x383D24), colorFromHex(0x504F31)), 0.2f);
    tile(Lining, makeCanvas(256, 1, colorFromHex(0x2F341D)), 0.1f);
    tile(DarkCloth, makeQuilt(512, 4, colorFromHex(0x2A251E), colorFromHex(0x4A4032)), 0.2f);
    tile(Leather, makeTooledLeather(1024, 6, colorFromHex(0x4C2C1A), colorFromHex(0x8A5C38)), 0.2f);
    tile(DarkLeather, makeTooledLeather(512, 5, colorFromHex(0x38221A), colorFromHex(0x664630)), 0.2f);
    tile(Boots, makeTooledLeather(1024, 5, colorFromHex(0x2A1E16), colorFromHex(0x53402F)), 0.2f);
    tile(Copper, makeHammered(512, 14, colorFromHex(0x8E5230), colorFromHex(0x2E1A10)), 0.2f);
    tile(Bronze, makeHammered(256, 20, colorFromHex(0x8E7040), colorFromHex(0x3A2A18)), 0.1f);
    tile(Roots, makeBark(1024, colorFromHex(0x7E5F3F), colorFromHex(0x281A11)), 0.1f);
    tile(Vines, makeBark(512, colorFromHex(0x5C442C), colorFromHex(0x20150D)), 0.05f);
    tile(Rope, makeBark(256, colorFromHex(0xA88452), colorFromHex(0x4F3820)), 0.04f);
    tile(Horn, makeWood(256, colorFromHex(0xCDB48C), colorFromHex(0x4C3A28)), 0.12f);
    const auto plain = [&](Finish which, u32 color, f32 roughness, f32 metallic, bool thin = false) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color), desc.roughness = roughness, desc.metallic = metallic, desc.doubleSided = thin;
        finishes[which] = scene.addMaterial(desc);
    };
    plain(Soles, 0x1D1713, 0.85f, 0.0f), plain(Cork, 0x9C7650, 0.9f, 0.0f);
    plain(Fresh, 0x465A1E, 0.75f, 0.0f, true), plain(Dry, 0x6E5830, 0.85f, 0.0f, true), plain(Lavender, 0x5B4A6B, 0.85f, 0.0f, true);
    plain(White, 0xD8CFC4, 0.22f, 0.0f), plain(Iris, 0x4A4A24, 0.12f, 0.0f), plain(Pupil, 0x050404, 0.06f, 0.0f);
    // Glass full of something: dark and very smooth, so that it mirrors the sky
    plain(Green, 0x182E12, 0.06f, 0.0f), plain(Teal, 0x0E3634, 0.06f, 0.0f);
    static constexpr u32 kShine[] = {0x58DCCB, 0x7CC4D2, 0x9CF6E6};
    static constexpr Finish kShines[] = {Caps, Petals, Drops};
    for (u32 i = 0; i < 3; ++i) {
        render::MaterialDesc& desc = m_shine[i];
        desc = {};
        desc.baseColor = colorFromHex(kShine[i]), desc.roughness = 0.4f, desc.doubleSided = i == 1;
        desc.emissive = colorFromHex(kShine[i]);
        desc.emissiveIntensity = 0.0f;
        finishes[kShines[i]] = m_shines[i] = scene.addMaterial(desc);
    }

    struct Rule {
        const char* begins;
        Finish finish;
    };
    static constexpr Rule kRules[] = {
        {"skin", Skin}, {"nails", Skin}, {"eyes", White}, {"irises", Iris}, {"pupils", Pupil}, {"lashes", Hair}, {"brows", Hair}, {"beard", Hair}, {"hair", Hair},
        {"coat_lacing", DarkLeather}, {"coat_studs", Bronze}, {"pauldron_rivets", Bronze}, {"skirt_stitches", Rope}, {"coat_cuff", Lining}, {"coat_sleeve_left", Lining}, {"coat", Quilt}, {"hood", Quilt}, {"pauldron", Cloth}, {"skirt", Cloth},
        {"chest_strap", Leather}, {"strap_buckles", Bronze}, {"belt_buckles", Bronze}, {"belts", Leather},
        {"trousers", DarkCloth}, {"boot_straps", DarkLeather}, {"boot_buckles", Bronze}, {"boot", Boots}, {"soles", Soles},
        {"bottles_glass_green", Green}, {"bottles_glass_teal", Teal}, {"bottles_glass", Green}, {"bottles_copper", Copper}, {"bottle_corks", Cork}, {"bottle_metal", Bronze}, {"bottle_loops", DarkLeather},
        {"herbs_green", Fresh}, {"herbs_lavender", Lavender}, {"herbs", Dry}, {"herb_ties", Rope}, {"rope", Rope}, {"horn_rims", Bronze}, {"horn", Horn}, {"mortar", Horn}, {"pouch_fittings", Bronze}, {"pouches", DarkLeather},
        {"backpack_straps", DarkLeather}, {"backpack_buckles", Bronze}, {"backpack", Boots}, {"bedroll_straps", DarkLeather}, {"bedroll_buckles", Bronze}, {"bedroll", Lining}, {"quiver_rims", Leather}, {"quiver_straps", DarkLeather}, {"quiver", Leather},
        {"root", Roots}, {"vines", Vines}, {"mushroom_stems", Drops}, {"mushrooms", Caps}, {"flowers", Petals},
    };
    return kit.wear(model, [&](StringView part, render::MaterialId own) {
        for (const Rule& rule : kRules) {
            if (part.startsWith(rule.begins)) return finishes[rule.finish];
        }
        return own;
    });
}

void Ranger::glow(runtime::Engine& engine, f32 nits, f32 seconds) const {
    const f32 breath = 0.75f + 0.25f * sin(seconds * 1.3f);
    static constexpr f32 kShare[] = {1.0f, 0.35f, 0.6f};
    for (u32 i = 0; i < 3; ++i) {
        render::MaterialDesc desc = m_shine[i];
        desc.emissiveIntensity = nits * kShare[i] * breath;
        engine.scene().setMaterial(m_shines[i], desc);
    }
}

characters::Archer::Settings Ranger::archer() { return {.bowInRightHand = true, .quiver = {-0.311f, 0.551f, 0.177f}, .into = {0.218f, -0.976f, 0.013f}, .room = 0.26f}; }

} // namespace nt::packs::medieval
