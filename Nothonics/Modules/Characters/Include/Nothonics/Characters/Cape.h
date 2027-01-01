#pragma once

#include <Nothonics/Characters/Person.h>
#include <Nothonics/Physics/Deformable.h>

namespace nt::characters {

// How a cape is cut: a part of a ring, so that it falls in folds. Meters and radians.
struct CapeCut {
    f32 length = 1.2f;              // from the neck down
    f32 hem = 1.5f;                 // how wide it is at the bottom, laid flat
    f32 from = -1.75f, to = 1.75f;  // where it is fastened around the neck: 0 is the middle of the back, kHalfPi the right shoulder
    f32 wide = 0.15f;               // how far out on the shoulders
    f32 gathers = 1.35f;            // how much more cloth there is at the neck than room for it: 1 is flat, more falls in folds
    f32 folds = 6.0f;               // how many
    f32 weight = 0.4f;              // kg/m^2
    f32 stiffness = 1.0f;           // against folds: wool 1, silk 0.3, leather 3

    // Where a point of the cloth is on the cut laid flat, from 0 to 1 across and down the smallest picture around it.
    // across: along the neck or the hem, 0 to 1; down: from the neck to the hem, 0 to 1.
    Vec2 picture(f32 across, f32 down) const;
    // The other way. Outside of 0 to 1: not on the cloth.
    Vec2 cloth(Vec2 picture) const;
    Vec2 size() const; // of that picture

private:
    struct Fan {
        f32 radius, angle; // of the neck, and of the whole ring part
        Vec2 low, high;
    };
    Fan fan() const;
};

// A cape on somebody's shoulders: cloth that hangs, trails behind who walks, flies behind who runs and jumps, and stirs a
// little in the air when they stand still. It lies on the body and the arms, and on the ground. Not to be moved in memory;
// goes before the wearer does.
class Cape {
public:
    Cape() = default;
    Cape(const Cape&) = delete;
    Cape& operator=(const Cape&) = delete;
    ~Cape() { destroy(); }

    // inside: the lining. render::kInvalidId: the same as the outside, which then has to be doubleSided.
    void create(runtime::Engine& engine, Person& wearer, const CapeCut& cut, render::MaterialId outside, render::MaterialId inside = render::kInvalidId);
    void destroy();
    bool exists() const { return m_engine != nullptr; }
    void reset(); // hangs down, at rest
    void setMaterials(render::MaterialId outside, render::MaterialId inside);

    Vec3 wind{};          // where the wearer is, m/s
    f32 breeze = 0.45f;   // air that is never quite still, m/s
    physics::Deformable cloth; // with settings to change
    ecs::Entity entity;   // with the SoftBody
    const CapeCut& cut() const { return m_cut; }
    // Where it is fastened, in the space of the wearer's chest, from the left to the right: for collars and clasps.
    Span<const Vec3> fastened() const { return m_line.span(); }

    static constexpr u32 kColumns = 29, kRows = 26;

private:
    static void before(f32 dt, void* user);
    static void shown(Span<Vec3> particles, void* user);
    void limbs(const Transform& place);
    Transform place() const; // of the wearer's feet

    runtime::Engine* m_engine = nullptr;
    Person* m_wearer = nullptr;
    CapeCut m_cut;
    f32 m_size = 1.0f, m_wide = 1.0f; // of the wearer, and how broad the shoulders are
    Array<Vec3> m_line, m_pins; // around the neck; and in folds
    Array<physics::RoundedCone> m_limbs;
    geometry::Mesh m_mesh;
    Array<physics::SoftBinding> m_binding;
    Transform m_last;
    f32 m_time = 0.0f;
};

// What somebody's body is made of for cloth: balls and cones around the bones, as thick as what they wear.
void limbsOf(const HumanoidLook& look, Span<const Transform> joints, Array<physics::RoundedCone>& out);
// Of whoever is built in another way than most
void limbsOf(const HumanoidLook& look, const Proportions& built, Span<const Transform> joints, Array<physics::RoundedCone>& out);
// Which of them are hips and legs, a bit for each, and all that come after the body's own
u32 legsAmong(const HumanoidLook& look);

} // namespace nt::characters
