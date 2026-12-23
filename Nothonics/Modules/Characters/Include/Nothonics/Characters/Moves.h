#pragma once

#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Characters/Humanoid.h>

namespace nt::characters {

// Clips for the people of PersonKit, computed: for AnimationPlayer, blend spaces, state machines and actions. Those who
// walk around as a Person do not need them; that one takes its steps by itself.
struct Moves {
    animation::KeyframeClip stand, walk, run, back, left, right; // loop
    animation::KeyframeClip jump, wave, bow;                     // once
    static constexpr f32 kWalk = 1.6f, kRun = 4.8f, kAside = 1.2f; // m/s that they are made for; back and aside are as fast

    void make(const animation::Skeleton& skeleton);
};

} // namespace nt::characters
