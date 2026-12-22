#pragma once

// Decisions by usefulness: every option gets a score from what the character knows, and the best one is chosen. It fits
// characters with many small needs, where a tree of rules would be too stiff.
//
//   UtilityChooser chooser;
//   const u32 eat = chooser.add("eat"), rest = chooser.add("rest"), flee = chooser.add("flee", 2.0f);
//   chooser.consider(eat, "hunger", 0, 100, Curve::power(2));
//   chooser.consider(rest, "energy", 0, 100, Curve::falling());
//   chooser.consider(flee, "distanceToEnemy", 0, 15, Curve::falling(3));
//   UtilityState state;
//   const u32 now = chooser.choose(memory, state, dt);

#include <Nothonics/AI/Blackboard.h>
#include <Nothonics/Core/Random.h>

namespace nt::ai {

// From how much there is of something (0 to 1) to how much that matters (0 to 1).
struct Curve {
    enum class Kind : u8 { Power, Logistic, Bell } kind = Kind::Power;
    f32 a = 1.0f, b = 0.0f;
    bool isFalling = false;

    static Curve power(f32 exponent = 1.0f) { return {Kind::Power, exponent, 0.0f, false}; } // 1: straight; more: matters late
    static Curve falling(f32 exponent = 1.0f) { return {Kind::Power, exponent, 0.0f, true}; } // the less, the more it matters
    static Curve step(f32 at, f32 steepness = 20.0f) { return {Kind::Logistic, at, steepness, false}; } // from not at all to very much
    static Curve bell(f32 at, f32 width) { return {Kind::Bell, at, width, false}; } // near one amount
    f32 operator()(f32 x) const;
};

struct UtilityState {
    u32 option = 0xFFFFFFFFu; // that was chosen
    f32 time = 0.0f;          // seconds since then
    Array<f32> waits;         // seconds until each can be chosen again
};

class UtilityChooser {
public:
    static constexpr u32 kNone = 0xFFFFFFFFu;

    // weight: options with more win over others that fit as well. cooldown: seconds after it was given up.
    u32 add(StringView name, f32 weight = 1.0f, f32 cooldown = 0.0f);
    // A number or bool in memory, from low (0) to high (1). All that are considered must fit: one that is 0 rules it out.
    void consider(u32 option, StringView value, f32 low, f32 high, const Curve& curve = {});
    // The current option gets this much more, so that a character does not change its mind all the time; 0.1 is 10 percent.
    f32 persistence = 0.1f;
    f32 leastTime = 0.0f;     // seconds that an option stays, if it is not ruled out

    f32 score(u32 option, const Blackboard& memory) const;
    // kNone if everything is ruled out.
    u32 choose(const Blackboard& memory, UtilityState& state, f32 dt) const;
    // One of those that are nearly as good as the best (within `variety`, 0 to 1 of its score), the better the more likely.
    u32 choose(const Blackboard& memory, UtilityState& state, f32 dt, Pcg32& random, f32 variety) const;

    u32 size() const { return m_options.size(); }
    Name name(u32 option) const { return m_options[option].name; }

private:
    struct Consideration {
        Name value;
        f32 low, high;
        Curve curve;
    };
    struct Option {
        Name name;
        f32 weight, cooldown;
        Array<Consideration> considerations;
    };
    Array<Option> m_options;
};

} // namespace nt::ai
