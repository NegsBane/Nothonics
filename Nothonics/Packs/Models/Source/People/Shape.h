#pragma once

#include "Making.h"

// How the body that all parts were modeled for becomes that of one person. Everything goes through one field, which knows nothing of
// parts: what lies on the skin stays on it. All that makes somebody broader depends on the height and the direction from the
// middle of a limb, never on how far out a point is, so nothing that lies above another comes to lie below it.
//
//   const shape::Body body(making.traits);
//   const Vec3 there = body.at(modeled, kAnkleR);            // where a point of the modeled body goes that hangs on that joint
//   grown.shaped = true;                                     // what is made from such points is not shaped again
//   const f32 strong = body.definition(shape::Region::Belly); // 0 … 1: how clearly muscles are seen there
namespace nt::packs::models::shape {

enum class Region : u32 { Arms, Chest, Belly, Back, Legs, Count };

class Body {
public:
    explicit Body(const custom::Traits& traits);

    // Where a point goes, and which way what was `normal` looks. By its joints and weights as in a mesh, or by the one joint it hangs on
    Vec3 at(Vec3 modeled, const geometry::JointIndices& joints, const Vec4& weights) const;
    Vec3 at(Vec3 modeled, u32 joint) const;
    Transform frame(Vec3 modeled, Vec3 normal, u32 joint) const; // y along the normal, scaled as the body is there

    // The joints of this person as the mesh is modeled: arms and legs apart (Skeleton::inverseBind)
    const Transform& joint(u32 which) const { return m_now[which]; }
    static const Transform& modeledJoint(u32 which);
    f32 head() const { return m_head; } // how much larger than the modeled ones they are
    f32 hands() const { return m_hand; }
    f32 feet() const { return m_foot; }
    f32 animal() const { return built.animal; } // 0, or 1 for legs that end in toes, hooves or claws under a high heel
    // How clearly muscles are seen: what the mesh is too coarse for belongs into the skin's normals
    f32 definition(Region region) const { return m_definition[static_cast<u32>(region)]; }
    f32 fat() const { return m_fat; }       // -1 very thin, 0 usual, 1 and more: fat. For the face, and for what is soft
    f32 muscle() const { return m_muscle; } // -1 … 1
    f32 cloth() const { return 0.0015f + 0.07f * (abs(m_bust) + 0.6f * abs(m_seat) + 0.3f * abs(m_belly)) + 0.004f * clamp(m_wide.at(0.95f) - 1.0f, 0.0f, 1.0f); } // how far underclothes are out, in meters

    characters::Proportions built;
    characters::Carriage carriage;
    f32 size = 1.0f; // for Person::create

    // The shape of a mesh in the space of the modeled skeleton: `relief` with the finest muscles, for bare skin; `solid`: small pieces
    // of it stay as they are, as buckles do; `under`: what else is worn over it.
    // rootOf: the joint of the body that each joint of the mesh hangs on
    f32 hem = 1.0f;     // how low the garment around the hips goes, on the modeled body: trousers lie closer under it
    bool hangs = false; // what is shaped hangs from the hips: on legs of an animal it falls straight down, over the knees and the heels
    enum Under : u32 { UnderSkirt = 1, UnderPlates = 2, UnderBracers = 4, Skin = 8, UnderCuffs = 16 }; // Skin: it is a piece of the body itself
    void shape(geometry::Mesh& mesh, Span<const u32> rootOf, bool relief, bool solid, u32 under = 0) const;

private:
    static constexpr u32 kSteps = 160;
    struct Table { // values along a length, in even steps
        f32 from = 0.0f, scale = 1.0f;
        f32 values[kSteps + 1];
        f32 at(f32 x) const {
            const f32 t = clamp((x - from) * scale, 0.0f, static_cast<f32>(kSteps) - 0.001f);
            const u32 i = static_cast<u32>(t);
            return values[i] + (values[i + 1] - values[i]) * (t - static_cast<f32>(i));
        }
    };
    struct Point {
        f32 x, y;
    };
    static void draw(Table& table, f32 from, f32 to, Span<const Point> points);

    Vec3 trunk(Vec3 p, bool relief) const;
    Vec3 arm(Vec3 p, u32 side, bool relief) const;
    Vec3 leg(Vec3 p, u32 side, bool relief) const;
    Vec3 skull(Vec3 p) const;
    Vec3 soft(Vec3 p) const;
    Vec3 squeezed(Vec3 p, u32 group, u32 under) const;
    Vec3 blended(Vec3 p, const f32 (&share)[6], bool relief) const; // trunk, left and right arm, left and right leg, head

    Transform m_now[characters::kJointCount];
    f32 m_scale = 1.0f; // of all, so that the head ends at the height of the modeled one
    f32 m_head = 1.0f, m_hand = 1.0f, m_foot = 1.0f, m_fat = 0.0f, m_muscle = 0.0f;
    f32 m_definition[static_cast<u32>(Region::Count)] = {};

    // Of the trunk by height, from the ground: heights, width, depth to the front and to the back, and how large the body is there
    Table m_up, m_wide, m_front, m_back, m_halfWide, m_halfDeep, m_middle;
    // Of arms from the shoulder and legs from the hip down
    Table m_armAlong, m_armGirth, m_handGirth, m_armRadius;
    Table m_legAlong, m_legWide, m_legFront, m_legBack, m_legRadius;
    f32 m_shoulders = 0.0f, m_lowered = 0.0f; // meters
    f32 m_bust = 0.0f, m_pecs = 0.0f, m_belly = 0.0f, m_flanks = 0.0f, m_seat = 0.0f, m_traps = 0.0f, m_lats = 0.0f;
    f32 m_delts = 0.0f, m_biceps = 0.0f, m_triceps = 0.0f, m_brachs = 0.0f, m_quads = 0.0f, m_hams = 0.0f, m_calves = 0.0f;
    f32 m_side = 0.0f; // the right one is larger, the left one if below 0
    f32 m_cut[static_cast<u32>(Region::Count)] = {}; // relief against that of the modeled body
    f32 m_even = 0.0f;  // 0 … 1: how evenly short shins go down
    f32 m_bones = 0.0f; // how clearly collarbones and the muscles of the neck are seen
    bool m_female = false;
};

} // namespace nt::packs::models::shape
