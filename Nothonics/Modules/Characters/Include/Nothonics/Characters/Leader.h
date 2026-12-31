#pragma once

#include <Nothonics/Characters/Fray.h>
#include <Nothonics/Gameplay/Cameras.h>

namespace nt::characters {

// The one of a party whom the player leads, seen over the shoulder: on foot, in fights and in the saddle. The player can become
// any other one at any time; those who are not led follow and fight by themselves (Fray.h).
//
//   leader.create(engine, fray);  leader.lead(id);
//   each frame:       leader.wish = {...};  leader.update(dt);  fray.update(dt);
//   each fixed step:  leader.step(dt);      fray.step(dt);
//   after the engine: fray.late();          camera = leader.follow(dt);
class Leader {
public:
    struct Wish {
        Vec2 move{}, look{}; // right and ahead, up to 1 long; radians
        bool sprint = false, crouch = false, block = false, walk = false; // as long as they are set
        bool attack = false, heavy = false, thrust = false, cast = false, dodge = false, jump = false, mount = false; // once
    } wish;

    void create(runtime::Engine& engine, Fray& fray);
    // The camera glides over to it and goes on looking the way it looks. Only the first one after create() or leave() is
    // looked at from behind, the way they face
    void lead(u32 member);
    void leadNext(Span<const u32> party, i32 step = 1); // of those who stand
    u32 led() const { return m_led; }
    FrayMember* member() const { return m_fray ? m_fray->find(m_led) : nullptr; }

    void update(f32 dt);
    void step(f32 dt);
    Transform follow(f32 dt);
    // For whoever has just come somewhere: the camera is behind them at once and looks as near to this way as it can, with
    // nothing between them and into the room instead of at its wall (FollowCamera::clearYaw)
    void look(f32 yaw);

    // Those it can ride on. getOn takes the nearest one within reach.
    Array<Mount*> mounts;
    Mount* mount() const { return m_mount; }
    Mount* mountNear() const;       // for a hint
    void getOff();
    void leave(); // before Fray::clear(): nobody is led, until lead()

    gameplay::FollowCamera camera;
    gameplay::CameraShake shake;
    f32 kick = 1.0f;                // how far the camera goes along with a blow that the one who is led lands or takes. 0: not at all
    f32 room = 3.4f;                // of the camera behind somebody on foot
    f32 seesThrough = 1.25f;        // m around the way from the camera to them: tents, arches and trees that stand there give way
                                    // (Engine::seeThrough). 0: they stop the camera, as walls do
    f32 lift = 0.0f; // m: the camera looks from so much higher, over something that is behind them
    // Radians that wish.look may turn the view in one frame. A hand does not turn it further, but a device that reports
    // a jump does, and a frame that took a second: the rest of such a turn is left out
    f32 mostTurn = 1.5f;
    FrayMember* meant() const { return m_fray ? m_fray->find(m_meant) : nullptr; } // the enemy who would be struck
    // The enemy whom a shot or a spell is for that somebody sends without a bow in their hands: the one they mean, or the
    // one nearest to the middle of the picture. Null: nobody is there
    FrayMember* sought(f32 far = 24.0f) const;
    Vec3 aim() const;               // where a shot would go, from the middle of the picture
    // Whether the one who is led pushes against something that nobody sees, bodies on these layers: at the end of the
    // world, say, which a game wants to give a reason for. Ask each frame, after update(). True once for each push, after a
    // moment, and not while they slide along it. beyond: a point on the other side of it
    bool pushes(u32 layers, f32 dt, Vec3& beyond);

private:
    void clearView(Vec3 eye);
    Array<ecs::Entity> passing() const; // who does not stop the camera
    void stand(f32 soft);               // the camera's distance and height for whoever is led: goes there by this part of the way

    runtime::Engine* m_engine = nullptr;
    Fray* m_fray = nullptr;
    Mount* m_mount = nullptr;
    Array<u32> m_unseen; // who stood on the lens in the last frame
    u32 m_led = 0, m_meant = 0;
    f32 m_glide = 0.0f, m_fight = 0.0f;
    Vec3 m_from{}, m_wanted{};
    Vec3 m_kick{}, m_kickSpeed{};   // of the camera, by blows: a spring
    bool m_gallops = false, m_jumps = false;
    f32 m_pushed = 0.0f, m_free = 9.0f; // seconds of the push, and since the last one
    bool m_told = false;                // of this push
    Vec3 m_goes{};                      // the way they want to go, up to 1 long
};

} // namespace nt::characters
