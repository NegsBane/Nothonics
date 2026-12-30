#pragma once

#include <Game/GalleryScreen.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Packs/Medieval/Breakables.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>

namespace sandbox {

// The models of the asset packs, one at a time, to look at from all sides: choose a pack and a group of it, go through its
// models and their versions, and turn the camera around the one that is shown. GalleryScreen is the lists, the switches and
// the camera; this shows the model in its view, with the engine.
//
// What each pack shows:
//   Models     every kind of its sixteen groups, each version, from its files. Buildings also with their rooms and
//              furniture, and what has a simpler shape for the distance also as that. People, beasts and creatures stand in
//              their rest pose, and the parts of people (heads, hair, clothes) each alone.
//   Medieval   the things that break, as the code builds them of their boards, staves and bricks.
//   Seafaring  the ship that the code builds, the ship that the pack Models has in parts, and the figureheads.
//   Nature     trees, plants and rocks that the code grows, each seed another one.
// Models are shown as they are: nothing is changed, and nothing is written anywhere.
//
// Files arrive while everything goes on: the view says that it is loading, and a model that cannot be read says so.
//
// For pictures (see Main.cpp: --smoke, --pictures): +sandbox.galleryShow=Trees/Oak +sandbox.galleryVersion=2, and
// galleryYaw, galleryPitch (degrees), galleryZoom (notches of the wheel), galleryTurn, galleryGrid, galleryPerson,
// gallerySky (0 or 1), galleryPart (0 outside, 1 with rooms, 2 from afar) galleryStyle (Realistic or Anime) and
// galleryCoat (a color such as 76543f: that of a beast's fur, whose pictures are pale so that games can color them).
class GalleryDemo final : public WorldDemo {
public:
    GalleryDemo() : WorldDemo("Gallery") {}

    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    bool loading() const override { return m_waits; }
    bool takesLetters() const override { return true; }

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context&) override {}
    void overlay(nt::ui::Context& ui) override;
    bool framed() const override { return false; }
    void clear() override;

    // A mesh of something that is built in code, where it stands
    struct Piece {
        nt::render::MeshId mesh = nt::render::kInvalidMesh;
        nt::Array<nt::render::MaterialId> materials;
        nt::Transform at;
    };
    // Built once, and kept until the end
    struct Made {
        nt::u32 key = 0;
        nt::Array<Piece> pieces;
        nt::Aabb bounds = nt::Aabb::empty();
        nt::u32 triangles = 0;
    };
    struct Paint {
        nt::u32 color;
        nt::f32 roughness, metallic;
        bool bothSides;
        nt::render::MaterialId id;
    };

    void change();   // to what the screen has chosen
    void takeAway(); // what is shown
    void showKind(nt::u32 kind, nt::u32 version, GalleryScreen::Part part);
    void showShipOfModels(nt::u32 version);
    void showMade(const Made& made);
    const Made& made(const GalleryItem& item, nt::u32 version);
    void makeBreakable(Made& out, nt::u32 kind);
    void makeShip(Made& out);
    void makeFigure(Made& out, nt::u32 which);
    void makeNature(Made& out, NatureThing thing, nt::u32 seed);
    void add(Made& out, const nt::geometry::Mesh& mesh, nt::Span<const nt::render::MaterialId> materials, const nt::Transform& at = {});
    nt::render::MaterialId plain(nt::u32 srgb, nt::f32 roughness = 0.8f, nt::f32 metallic = 0.0f, bool bothSides = false);
    nt::u32 trianglesOf(nt::render::MeshId mesh);
    nt::u32 trianglesOf(const nt::runtime::Model& model);
    void scale(); // the grid and the person beside the model

    GalleryScreen m_screen;
    GalleryScreen::Shown m_shown; // what is there now
    bool m_first = true;
    GalleryScreen::Facts m_facts;
    nt::f32 m_dt = 0.0f;
    bool m_waits = false;
    bool m_sky = true;

    nt::packs::models::ModelLibrary m_models;
    bool m_hasModels = false;
    nt::Array<Entity> m_placed; // by the library
    nt::Array<Entity> m_own;    // made here
    nt::Array<nt::asset::AssetHandle<nt::runtime::Model>> m_files; // of what the library shows: whether they have arrived
    bool m_counted = false;

    nt::Array<nt::UniquePtr<Made>> m_made;
    nt::Array<Paint> m_paints;
    nt::UniquePtr<nt::packs::medieval::BreakableKit> m_breakables; // when the first of them is asked for
    bool m_breakablesFailed = false;
    Entity m_person[2]; // body and head
};

} // namespace sandbox
