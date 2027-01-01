#pragma once

#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Customization/Traits.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>

// How a person with a configuration of their own (custom::Traits) is put together. The Wardrobe chooses parts, waits for their
// files and sews them into one mesh; at each step it asks those who know about one side of the body:
//
//   shape   Body.cpp    bones, girths and lengths, posture: for the body and for everything that is worn on it
//   face    Face.cpp    heads, the shape of the face, ears, teeth, expressions, brows and lashes
//   hair    Hair.cpp    hair, beards, hair on the body
//   skin    Skin.cpp    what skin, scales, eyes, lips and teeth are painted with: complexion, makeup, marks, tattoos
//   beast   Beast.cpp   horns, tails, wings, claws, hooves, fur, feathers, shells, piercings, auras
//
// People without a configuration never come here: they are as they always were.
namespace nt::packs::models {

// What Parts.json says about the parts
enum Wear : u32 {
    HidesTorso = 1, HidesArms = 2, HidesLegs = 4, HidesFeet = 8, HidesHands = 16, HidesHair = 32, HidesFace = 64,
    NoHair = 128, NoEars = 256, Long = 512, Wide = 1024, Floating = 2048, HidesEars = 4096, FlatHair = 8192,
};

struct Choice {
    String name; // without the group
    u32 kind, version, bits;
};
struct Outfit {
    Array<Choice> parts;
    u32 bits = 0; // of all of them together: Wear

    // Which one of several versions: by luck, or exactly that one. They return the bits of the part; what does not exist is left out.
    u32 add(const char* name, u32 luck);
    u32 put(const char* name, u32 kind, u32 version);
    u32 exactly(const char* name, u32 version);
};

// What was made for one person alone. It goes when the person is dressed anew or released.
struct Belongings {
    Array<render::MaterialId> materials;
    Array<render::TextureId> textures;
    Array<render::MeshId> meshes;
};

namespace skin {
class Studio;  // Skin.h: pictures and materials of everybody
class Sitting; // and what is known of the skin of this one
}

struct Making {
    runtime::Engine& engine;
    ModelLibrary& library;
    const custom::Traits& traits;
    const characters::FolkLook& look; // what they wear, and in which colors
    characters::PersonKit& kit;       // its skeleton is that of this person already
    const animation::Skeleton& made;  // the one that all parts were modeled for
    const Outfit& outfit;
    u32 luck;                         // of the clothes; for the body there is traits.seed()
    Belongings& own;
    skin::Sitting& sitting;
};

// A part from a file: "HairLong", version 2, its node "Hair". `mesh` is in the space of `made`, in its rest pose (arms apart).
struct Part {
    StringView kind;
    u32 version;
    StringView node;
    bool body, head; // a piece of the body itself; something that sits on the head and moves with it
};

// A mesh that is made while the person is, or taken from elsewhere: joints by their place in kit.skeleton, submesh materials by
// their place in `materials`.
struct Grown {
    geometry::Mesh mesh;
    Array<render::MaterialId> materials;
    Part part{"", 1, "", false, false};
    bool shaped = false; // it has the shape of this person already
    bool faced = false;  // it has the shape of this face already, but not that of the body
};

// What material() returns for what belongs to somebody else
inline constexpr render::MaterialId kNotMine = 0xFFFFFFFFu;

namespace shape {
// Instead of makeFolkBones: skeleton, bones of the ragdoll, kit.size
void bones(const custom::Traits& traits, const characters::FolkLook& look, characters::PersonKit& kit);
// From the space of `made` to this person. All vertices of all parts come through here, clothes too.
void apply(const Making& making, const Part& part, geometry::Mesh& mesh);
// Of the whole mesh: where the vertices of a piece of clothing are
struct Worn {
    StringView kind, node;
    u32 first, count;       // vertices
    u32 triangles, corners; // and where its triangles are in the indices
};
void join(Span<const Worn> skins, geometry::Mesh& whole); // the light goes on from the neck of the head to that of the trunk
void front(const geometry::Mesh& whole, characters::PersonKit& kit); // measures PersonKit::front, before hair and beard are there
// Long garments get joints of their own around the legs, which swing and stay outside of them (Body.cpp): robes, dresses, coats
void hang(const Making& making, Span<const Worn> worn, geometry::Mesh& whole);
}

namespace face {
void choose(const custom::Traits& traits, const characters::FolkLook& look, u32 worn, Outfit& outfit); // worn: bits of the hat
bool shown(const Making& making, const Part& part); // false: this node is left out
void apply(const Making& making, const Part& part, geometry::Mesh& mesh); // before shape::apply; hats, hair and ears too
void grow(const Making& making, Array<Grown>& grown);
}

namespace hair {
void prepare(ModelLibrary& library); // once, before anybody is dressed
void joints(const custom::Traits& traits, characters::PersonKit& kit); // adds what swings: joints and kit.chains, right after shape::bones
void choose(const custom::Traits& traits, const characters::FolkLook& look, u32 worn, Outfit& outfit);
void apply(const Making& making, const Part& part, geometry::Mesh& mesh); // before face::apply
void grow(const Making& making, const geometry::Mesh& sewn, Array<Grown>& grown); // sewn: the rest of this person, in its shape
render::MaterialId material(const Making& making, const Part& part, StringView named); // kNotMine: not theirs
}

namespace skin {
bool prepare(const Making& making, StringView kind, u32 version, const runtime::Model& model); // what is worked out once for each body; false: not yet, call again
void lay(const Making& making, const Part& part, FunctionRef<StringView(u32)> named, geometry::Mesh& mesh); // first of all, where the part is as it was modeled; named: its materials
void lay(const Making& making, const Part& part, geometry::Mesh& mesh); // the same for something grown that is all skin, as ears: in the rest pose, before it is shaped
void cover(const Making& making, geometry::Mesh& mesh); // after beast::apply, before its shape: skin below underclothes is left out
render::MaterialId material(const Making& making, const Part& part, StringView named); // kNotMine: not theirs
void finish(const Making& making); // all is sewn: what has to be painted, is
}

namespace beast {
void joints(const custom::Traits& traits, characters::PersonKit& kit); // as those of hair
void chooseHead(const custom::Traits& traits, const characters::FolkLook& look, u32 worn, Outfit& outfit);
void chooseBody(const custom::Traits& traits, const characters::FolkLook& look, Outfit& outfit); // after the clothes: may change outfit.bits
bool shown(const Making& making, const Part& part);
void apply(const Making& making, const Part& part, geometry::Mesh& mesh); // before shape::apply
void grow(const Making& making, Array<Grown>& grown);
render::MaterialId material(const Making& making, const Part& part, StringView named);
void finish(const Making& making); // all is sewn: kit.extras, effects
// Where horns are close to the head, after face::apply: for hair, which makes room for them. Only while somebody is put together
struct Horned {
    Vec3 at;
    f32 radius;
    bool foot; // where it comes out of the head
};
void hornsNear(Array<Horned>& places);
}

} // namespace nt::packs::models
