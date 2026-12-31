#pragma once

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Melee.h>
#include <Nothonics/Characters/Mount.h>
#include <Nothonics/Core/UniquePtr.h>

// Many against many: fighters and creatures on any number of sides. Blades, bites, arrows and spells meet whoever is in their
// way, and those whom no player leads fight by themselves: they follow their leader, choose somebody, come around him, take
// turns so that blows come one after the other, block, dodge, make as if to strike, step back out of reach after their
// blows, beat down a guard that stays up, and keep their distance when they shoot.
// Some hunt: they come for their enemies from anywhere, as a loose band. Others have an errand: they walk to a place and
// work there, until somebody disturbs them, and go back to it afterwards.
//
//   Fray fray;
//   fray.create(engine, rules);                     // rules: a FrayRules of the game, who knows what a blow is worth
//   const u32 hero = fray.add(fighter, 0), wolf = fray.add(creature, 1);
//   fray.find(hero)->led = true;                    // by the player: set its command each frame
//   each frame:       fray.update(dt);              // before the engine
//   each fixed step:  fray.step(dt);
//   after the engine: fray.late();
namespace nt::characters {

class Fray;
class Leader;

struct Strike {
    u32 by = 0, to = 0;       // members
    Vec3 at{}, push{};        // where, and which way it drives them: of length 1
    bool heavy = false;
    bool behind = false;      // did not see it coming
    i32 spell = -1;           // as the shot says; -1: hand to hand
    f32 worth = 1.0f;         // less at the edge of a blast
    bool shaft = false;       // with the shaft of a pole, from too near for its point: half of it, which `worth` has counted
};

struct Shot {
    Vec3 at{}, velocity{};
    f32 gravity = 0.0f;       // m/s^2 down
    f32 radius = 0.06f;
    f32 blast = 0.0f;         // hits all who are this near where it ends
    f32 life = 4.0f;          // seconds
    u32 by = 0;
    u32 seeks = 0;            // not 0: bends toward this member
    i32 spell = -1;
    bool stopped = true;      // by shields
    ecs::Entity shown;        // goes along, and is destroyed with it. An arrow that hits a wall stays a while
    render::EffectId trail = render::kInvalidEffect;
    bool sticks = false;
};

// Work that somebody does again and again where they stand, with a rest in between: see Fighter::work.
struct FrayWork {
    String clip;                // of recorded motion. Empty: none
    Vec3 at{};                  // what they work on, and turn to
    f32 times = 4.0f, speed = 1.0f;
    Quat grip{};                // how the tool is turned in the hand
    f32 rest = 2.0f;            // seconds until they go on, about
};

struct FrayMember {
    u32 id = 0, side = 0;
    Fighter* fighter = nullptr; // one of the two
    Creature* creature = nullptr;
    Mount* mount = nullptr;     // that it rides
    bool led = false;           // by a player
    Command command;            // what it does: write it for those who are led
    f32 health = 1.0f;          // the part that is left
    bool down = false;

    // How they fight by themselves
    f32 skill = 0.5f;           // 0 to 1
    f32 sight = 13.0f;          // m
    f32 keeps = 0.0f;           // not 0: shoots from about this far
    f32 swift = 3.2f;           // of a creature, m/s
    f32 pace = 1.0f;            // of its attacks
    u32 leader = 0;             // whom it follows. 0: stays at its post
    u32 place = 0;              // behind the leader
    bool beside = false;        // keeps abreast of the leader and not behind, so that one sees them: for a while of company
    Vec3 post{};
    f32 roams = 0.0f;           // how far around the post
    f32 holds = 0.0f;           // not 0: a guard, who fights only those who come so near to the post, m
    bool peaceful = false;      // never begins
    // Comes for its enemies from anywhere, wherever they are, without having seen them: FrayRules::way leads there. It counts
    // as awake from when it sees them. Those who hunt together stay together: whoever is far ahead of the others walks
    bool hunts = false;
    bool goes = false;          // walks to its post by itself. False again once it is there. Foes it can get to come first
    FrayWork work;              // of a fighter: done at the post, whenever nothing else is the matter
    bool awake = false;         // has seen somebody
    u32 target = 0;

    Vec3 feet() const { return fighter ? fighter->person.feet() : creature->feet(); }
    Vec3 middle() const { return feet() + Vec3{0, tall() * 0.6f, 0}; }
    Vec3 facing() const { return fighter ? fighter->facing() : creature->facing(); }
    f32 radius() const { return fighter ? fighter->person.radius() : creature->radius(); }
    f32 tall() const { return fighter ? 2.0f * fighter->person.height() : creature->height(); }
    ecs::Entity entity() const { return fighter ? fighter->person.entity : creature->entity; }

private:
    friend class Fray;
    friend class Leader;
    Fray* fray = nullptr;
    SmashingBlade smash;
    f32 rest = 0.6f, choose = 0.0f, react = 0.0f, guard = 0.0f, circle = 1.0f, circles = 0.0f, stuck = 0.0f, roam = 0.0f, fear = 0.0f;
    f32 beset = 9.0f;   // seconds since somebody has set out to strike at it: the next one waits a moment
    f32 backs = 0.0f;   // seconds that it steps back out of reach, after its blows
    f32 feints = 0.0f;  // seconds until a blow that was only made as if is taken back
    f32 watched = 0.0f; // seconds that its target has kept the guard up
    u32 attacks = 0, noticed = 0;
    u32 swing = 0;      // of its own blows: the one that `struck` is about
    bool helped = false;
    Array<u32> struck;  // whom that one has met
    Vec3 goal{}, next{}, was{};
    bool walks = false, runs = false, shooting = false;
};

// What the game knows about it.
class FrayRules {
public:
    // Something hits somebody: which part of all its health is lost. Below 0: it missed after all.
    virtual f32 worth(const Strike& strike) = 0;
    virtual void falls(FrayMember& who, const Strike& strike) = 0;
    virtual void stopped(const Strike& strike, bool parried) { static_cast<void>(strike), static_cast<void>(parried); }
    // The moment when somebody who shoots lets go: calls Fray::shoot. to: null for those who are led.
    virtual void shoots(FrayMember& by, FrayMember* to) { static_cast<void>(by), static_cast<void>(to); }
    virtual void ends(const Shot& shot, Vec3 at) { static_cast<void>(shot), static_cast<void>(at); }
    virtual void wakes(FrayMember& who) { static_cast<void>(who); } // has seen an enemy
    // Whether nothing is in the way for eyes and arrows, and where to go first on the way there. The place where they are:
    // there is no way, or none further. They stand there then.
    virtual bool sees(Vec3 from, Vec3 to) const;
    virtual Vec3 way(const FrayMember& who, Vec3 from, Vec3 to) { static_cast<void>(who), static_cast<void>(from); return to; }
    Fray* fray = nullptr;

protected:
    ~FrayRules() = default;
};

class Fray {
public:
    void create(runtime::Engine& engine, FrayRules& rules, u32 seed = 1);
    void clear();

    u32 add(Fighter& fighter, u32 side); // 1 and up
    u32 add(Creature& creature, u32 side);
    void remove(u32 id);
    FrayMember* find(u32 id);
    Span<UniquePtr<FrayMember>> members() { return m_members.span(); }
    FrayMember* memberOf(ecs::Entity entity);
    bool hostile(u32 sideA, u32 sideB) const { return sideA != sideB && !(sideA < 32 && sideB < 32 && (m_friends[sideA] >> sideB & 1u)); }
    void befriend(u32 a, u32 b) { m_friends[a] |= 1u << b, m_friends[b] |= 1u << a; }

    void update(f32 dt);
    void step(f32 dt);
    void late();

    void shoot(const Shot& shot) { m_shots.push(shot); }
    void strike(const Strike& strike); // by other means: traps, blasts
    void blast(u32 by, Vec3 at, f32 radius, i32 spell);
    void heal(u32 id, f32 health);     // the part that is left; gets up if it lay there
    void wound(u32 id, f32 health, Vec3 push = {}); // the same for less, without a blow: poison, rules that are elsewhere. 0: falls
    // Whom a player means: near the way they look.
    FrayMember* aimed(const FrayMember& by, Vec3 from, Vec3 way, f32 far, f32 narrow = 0.94f);
    FrayMember* nearest(const FrayMember& to, f32 far, bool awakeOnly = false);
    // The blows that have hurt somebody in the last update(), for cameras and whatever else wants to feel them.
    Span<const Strike> landed() const { return m_landed.span(); }
    bool fighting(u32 side) const; // somebody who is awake is after them
    // For companions who are only there while there is a fight. Whether somebody could come to stand at a place near a
    // member: there is ground about as high as theirs, room for a body, nobody on it, no wall between the two, and no enemy
    // of the member within `clear` meters. Puts `at` on the ground.
    bool roomAt(const FrayMember& near, Vec3& at, f32 clear = 2.2f) const;
    // A place with room for the index-th of them: behind an eye that looks along `ahead` first, where nobody sees them come
    // (unseen), else around the member, from behind to the front. allowed: what the game knows of a place (water, a deck).
    // False: there is none.
    bool roomNear(const FrayMember& near, u32 index, Vec3 eye, Vec3 ahead, FunctionRef<bool(Vec3)> allowed, Vec3& at, bool& unseen) const;

    // Before something solid comes to stand there: whoever stands in that part of the ground steps aside, to the nearest
    // place that no wall parts from theirs. A body that something is put into is pushed out where it likes, through a wall too.
    void makeWay(Vec3 middle, Vec2 half);

    u32 turns = 2;     // how many attack the same one at a time
    f32 between = 0.4f; // seconds from one of them setting out to the next
    bool frozen = false; // nobody thinks
    // Whoever is led hits also what the blade has passed by: a rat below it, a bat above it, somebody who ran. A cone before them, as
    // far as the weapon reaches and so much farther, m. Less than 0: the blade alone decides
    f32 forgives = 0.45f;
    runtime::Engine* engine() const { return m_engine; }

private:
    static void meets(void* user, const BladeHit& hit, BladePasses& passes);
    void think(FrayMember& who, f32 dt);
    void thinkCreature(FrayMember& who, FrayMember* target, f32 far, bool sees, f32 dt);
    void thinkFighter(FrayMember& who, FrayMember* target, f32 far, bool sees, f32 dt);
    void go(FrayMember& who, Vec3 to, f32 near, bool runs, f32 dt);
    void bites(FrayMember& who);
    void helps(FrayMember& who); // whose blade has met nobody: the blow is for whoever is before them
    void moveShots(f32 dt);
    void endShot(Shot& shot, Vec3 at, bool wall);
    u32 attackersOf(const FrayMember& target, const FrayMember& but) const;
    f32 chance() { return m_random.nextFloat(); }

    runtime::Engine* m_engine = nullptr;
    FrayRules* m_rules = nullptr;
    Array<UniquePtr<FrayMember>> m_members;
    Array<Strike> m_strikes; // that are still to be settled
    Array<Strike> m_landed;  // that have hurt somebody in this frame
    Array<Shot> m_shots;
    struct Stuck {
        ecs::Entity shown;
        f32 left;
    };
    Array<Stuck> m_stuck;
    struct Broken {
        ecs::Entity entity;
        Vec3 at;
    };
    Array<Broken> m_broken;
    Pcg32 m_random{1};
    u32 m_last = 0;
    u32 m_friends[32] = {};
};

} // namespace nt::characters
