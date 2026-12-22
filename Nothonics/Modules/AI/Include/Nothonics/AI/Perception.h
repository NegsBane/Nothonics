#pragma once

// What characters see and hear. Nobody notices everything at once: awareness of a target grows while it is seen, faster
// if it is near, and fades when it is gone. The place where it was last stays in memory for a while.
//
//   Perception perception;
//   ObserverId guard = perception.addObserver({.detects = kPlayers});
//   TargetId player = perception.addTarget({.group = kPlayers});
//   // every frame:
//   perception.moveObserver(guard, eyes, forward);
//   perception.moveTarget(player, chest);
//   perception.makeNoise(feet, 8.0f, player);                  // heard up to 8 meters away
//   const auto isBlocked = [&](Vec3 from, Vec3 to) { return physics.isBlocked(from, to); };
//   perception.update(dt, isBlocked);
//   for (const Percept& percept : perception.percepts(guard)) ...

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/SlotMap.h>
#include <Nothonics/Math/Vector.h>

namespace nt::ai {

using ObserverId = Handle;
using TargetId = Handle;

struct ObserverDesc {
    f32 sight = 20.0f;         // meters
    f32 viewAngle = 110.0f;    // degrees, from the left side to the right
    f32 nearby = 2.0f;         // meters: is noticed from behind too
    f32 hearing = 1.0f;        // times the loudness of noises; 0: deaf
    f32 reactionTime = 0.6f;   // seconds until a target in the distance is noticed; near ones take a quarter
    f32 forgetTime = 8.0f;     // seconds until a target that is gone is forgotten
    u32 detects = ~0u;         // groups of targets, as bits
};

struct TargetDesc {
    u32 group = 1;
    f32 visibility = 1.0f;     // 0: cannot be seen; 0.5: in the dark or crouching, takes twice as long and is seen half as far
};

enum class Sense : u8 { Sight, Hearing };

struct Percept {
    TargetId target;           // not valid: a noise that nobody made
    f32 awareness = 0.0f;      // 1: noticed
    bool noticed = false;      // stays until it is forgotten
    bool visible = false;      // now
    Sense sense = Sense::Sight; // the last one
    Vec3 position{};           // where it was last seen or heard
    Vec3 velocity{};           // as it was last seen
    f32 age = 0.0f;            // seconds since then
};

struct PerceptionEvent {
    enum class Kind : u8 { Noticed, LostSight, Heard, Forgotten } kind = Kind::Noticed;
    ObserverId observer;
    TargetId target;
    Vec3 position{};
};

class Perception {
public:
    ObserverId addObserver(const ObserverDesc& desc);
    void removeObserver(ObserverId id);
    ObserverDesc* observer(ObserverId id);
    void moveObserver(ObserverId id, Vec3 eyes, Vec3 forward);

    TargetId addTarget(const TargetDesc& desc);
    void removeTarget(TargetId id); // observers forget it
    TargetDesc* target(TargetId id);
    void moveTarget(TargetId id, Vec3 position);

    // Heard by the next update. radius: meters, for those with normal hearing; walls halve it.
    void makeNoise(Vec3 position, f32 radius, TargetId source = {}, u32 group = 1);

    // isBlocked: something opaque is between two places. maxRays: how often it may be asked in one update; if that is not
    // enough, observers take turns.
    void update(f32 dt, FunctionRef<bool(Vec3 from, Vec3 to)> isBlocked, u32 maxRays = 256);

    // Of the last update. The most certain first.
    Span<const Percept> percepts(ObserverId id) const;
    // The most certain one that was noticed, or nullptr.
    const Percept* best(ObserverId id) const;
    Span<const PerceptionEvent> events() const { return m_events.span(); } // of the last update
    // So that friends know what one knows: as if they had heard it.
    void tell(ObserverId id, TargetId target, Vec3 position);
    void shift(Vec3 offset); // with the world

private:
    struct Observer {
        ObserverDesc desc;
        Vec3 eyes{}, forward{0, 0, 1};
        Array<Percept> percepts;
    };
    struct Target {
        TargetDesc desc;
        Vec3 position{}, before{}, velocity{};
        bool placed = false;
    };
    struct Noise {
        Vec3 position;
        f32 radius;
        TargetId source;
        u32 group;
    };
    void look(ObserverId id, Observer& observer, f32 dt, FunctionRef<bool(Vec3, Vec3)> isBlocked, u32& rays);
    void hear(ObserverId id, Observer& observer, FunctionRef<bool(Vec3, Vec3)> isBlocked, u32& rays);
    Percept& perceptOf(Observer& observer, TargetId target);

    SlotMap<Observer> m_observers;
    SlotMap<Target> m_targets;
    Array<ObserverId> m_observerOrder;
    Array<TargetId> m_targetOrder;
    Array<Noise> m_noises;
    Array<PerceptionEvent> m_events, m_told;
    u32 m_next = 0; // the observer that looks first
};

} // namespace nt::ai
