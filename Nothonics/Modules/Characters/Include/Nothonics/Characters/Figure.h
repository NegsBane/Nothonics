#pragma once

#include <Nothonics/Characters/Humanoid.h>
#include <Nothonics/Geometry/Model.h>

// Sculptures that come alive: ties a model that was made of separate parts, in any modeling program, to the skeleton of the
// people here (makeHumanSkeleton), so that a Person can walk around in it.
//
// The figure stands with its soles at y = 0, 1.8 m high, and looks along -z. Its limbs are in the pose that the skeleton is bound
// in: arms straight and raised sideways by 0.9 radians, legs turned outward by 0.12. NtModel --rig does this with files.
namespace nt::characters {

struct FigurePart {
    // How a part gives way, and how its texture lies on it. Texture coordinates are in meters.
    enum class Kind : u8 {
        Limb,  // around the bone that is nearest to it
        Skirt, // hangs from the hips; the legs push it along
        Piece, // small things: the texture is laid on from six sides
        Plain, // for one color all over: no texture
        Head,  // the texture goes once around it: u is the angle, 0.5 in front, and v goes from the chin's height minus 0.1 m up by 0.4 m
    };
    StringView name;   // how the names of such parts begin; the first one that fits counts
    u32 joints = 0;    // bits by Joint that may move it; 0: all
    Kind kind = Kind::Limb;
    f32 coarse = 1.0f; // times what NtModel --simplify allows: less than 1 for faces, more for what is small or many
};
constexpr u32 jointBit(Joint joint) { return 1u << joint; }

// One line for each kind of part: how its name begins, then "limb", "skirt", "piece", "plain" or "head", then the joints that may move it,
// as "chest,shoulder.l", and FigurePart::coarse if it is not 1. '#' begins a comment. The names point into `text`.
bool parseFigureParts(StringView text, Array<FigurePart>& out, String* error = nullptr);
const FigurePart* findFigurePart(Span<const FigurePart> parts, StringView name); // null: none fits

// One mesh with a submesh and a material for each part, named like it, with a skin whose joints are those of the skeleton.
bool bindFigure(const geometry::ModelData& model, Span<const FigurePart> parts, geometry::ModelData& out, String* error = nullptr);

// How much each joint moves a point of a body in the pose that the skeleton is bound in. joints: bits, 0 for all.
void weighHuman(Span<const Mat4> inverseBind, Vec3 at, u32 joints, geometry::JointIndices& indices, Vec4& weights);

} // namespace nt::characters
