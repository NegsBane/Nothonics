#pragma once

#include <Game/Person.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Gameplay/Cameras.h>

namespace sandbox {

// Walking, running, jumping and crouching through a course of stairs, slopes, platforms and things to push, seen over the
// shoulder or through the eyes.
class CharacterDemo final : public WorldDemo {
public:
    CharacterDemo() : WorldDemo("Character") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void clear() override { m_person.destroy(); }

    void buildCourse();

    struct Platform {
        Entity entity;
        nt::Vec3 from, to;
        nt::f32 seconds, turn;
    };
    PersonKit m_kit;
    Person m_person;
    nt::gameplay::FollowCamera m_follow;
    nt::gameplay::FirstPersonCamera m_eyes;
    nt::Array<Platform> m_platforms;
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_jump = nullptr, *m_crouch = nullptr, *m_view = nullptr, *m_again = nullptr;
    bool m_firstPerson = false, m_wantsJump = false, m_drawing = false;
    nt::u32 m_waypoint = 0;
};

} // namespace sandbox
