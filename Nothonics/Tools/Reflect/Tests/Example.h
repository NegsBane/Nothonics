#pragma once

// What NtReflect has to understand

#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Vector.h>

namespace example {

enum class NT_REFLECT Mood : nt::u8 {
    Calm, // sees nothing, hears nothing
    Alert = 4,
    // Attacks "everybody"
    Angry,
};

struct NT_REFLECT Guard {
    enum class NT_REFLECT Weapon : nt::u8 { Sword, Bow };
    struct NT_REFLECT Sight {
        nt::f32 reach = 20.0f; // [0, 50 m]
        nt::f32 angle{0.5f};   // [rad] Half of what it sees
    };
    static constexpr nt::u32 kMost = 8;

    nt::String name = "Guard, first";
    nt::Vec3 post{1.0f, 2.0f, 3.0f}, target = nt::Vec3(0.0f);
    // [-1, 1] How much it likes
    // the player: "a lot" is 1
    nt::f32 trust = 0.0f;
    nt::i32 health = 100, armor = 1 < 2 ? 5 : 0;
    Mood mood = Mood::Calm;
    Weapon weapon = Weapon::Sword;
    Sight sight;
    bool seen = false; // [hidden]
    nt::f32 history[4] = {}; // [skip] no lists

    nt::f32 power() const { return static_cast<nt::f32>(health + m_secret) * trust; }

private:
    nt::i32 m_secret = 0;
};

// Without the mark, nothing knows it
struct Ghost {
    nt::f32 weight = 0.0f;
};

} // namespace example
