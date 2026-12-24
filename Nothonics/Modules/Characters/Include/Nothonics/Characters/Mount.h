#pragma once

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Person.h>

namespace nt::characters {

// Somebody on the back of an animal: any Creature carries anybody who fits. The rider steers, and the animal turns and speeds
// up as animals can.
//
//   Mount mount;
//   mount.create(horse);
//   if (mount.reachable(person)) mount.getOn(person);
//   mount.ride(wanted, gallops, jumps, dt);       // each fixed step, along the ground, up to 1 long
//   mount.getOff();
class Mount {
public:
    struct Speeds {
        f32 walk = 1.8f, trot = 4.4f, gallop = 10.0f; // m/s, of one of size 1
        f32 turn = 2.6f;                              // rad/s, less at a gallop
        f32 jump = 5.6f;
    } speeds;

    void create(Creature& animal) { m_animal = &animal, wind = 1.0f; }
    Creature* animal() const { return m_animal; }
    Person* rider() const { return m_rider; }
    bool reachable(const Person& person, f32 reach = 1.7f) const; // from its flank: it is longer than wide
    void getOn(Person& person);
    void getOff(); // beside it, where there is room
    void ride(Vec3 wanted, bool gallops, bool jumps, f32 dt);
    void stand(f32 dt); // nobody rides it: it stays

    f32 wind = 1.0f; // 0 to 1: a gallop takes breath, and standing gives it back

private:
    Creature* m_animal = nullptr;
    Person* m_rider = nullptr;
    f32 m_speed = 0.0f;
};

} // namespace nt::characters
