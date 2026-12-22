#pragma once

#include <Nothonics/Core/Types.h>

namespace nt {

// A signed span of time with nanosecond resolution (about ±292 years).
struct Duration {
    i64 nanoseconds = 0;

    static constexpr Duration fromNanoseconds(i64 value) { return {value}; }
    static constexpr Duration fromMicroseconds(i64 value) { return {value * 1000}; }
    static constexpr Duration fromMilliseconds(f64 value) { return {static_cast<i64>(value * 1e6)}; }
    static constexpr Duration fromSeconds(f64 value) { return {static_cast<i64>(value * 1e9)}; }

    constexpr f64 seconds() const { return static_cast<f64>(nanoseconds) * 1e-9; }
    constexpr f64 milliseconds() const { return static_cast<f64>(nanoseconds) * 1e-6; }
    constexpr f64 microseconds() const { return static_cast<f64>(nanoseconds) * 1e-3; }

    constexpr Duration operator+(Duration other) const { return {nanoseconds + other.nanoseconds}; }
    constexpr Duration operator-(Duration other) const { return {nanoseconds - other.nanoseconds}; }
    constexpr Duration operator-() const { return {-nanoseconds}; }
    constexpr Duration operator*(f64 scale) const { return {static_cast<i64>(static_cast<f64>(nanoseconds) * scale)}; }
    constexpr Duration operator/(f64 divisor) const { return {static_cast<i64>(static_cast<f64>(nanoseconds) / divisor)}; }
    constexpr Duration& operator+=(Duration other) { return *this = *this + other; }
    constexpr Duration& operator-=(Duration other) { return *this = *this - other; }

    friend constexpr bool operator==(Duration, Duration) = default;
    friend constexpr bool operator<(Duration a, Duration b) { return a.nanoseconds < b.nanoseconds; }
    friend constexpr bool operator<=(Duration a, Duration b) { return a.nanoseconds <= b.nanoseconds; }
    friend constexpr bool operator>(Duration a, Duration b) { return a.nanoseconds > b.nanoseconds; }
    friend constexpr bool operator>=(Duration a, Duration b) { return a.nanoseconds >= b.nanoseconds; }
};

// A point on the monotonic clock (unaffected by wall-clock changes; the epoch is arbitrary).
struct Instant {
    i64 nanoseconds = 0;

    static Instant now();

    Duration elapsed() const { return now() - *this; }

    constexpr Duration operator-(Instant other) const { return {nanoseconds - other.nanoseconds}; }
    constexpr Instant operator+(Duration duration) const { return {nanoseconds + duration.nanoseconds}; }
    constexpr Instant operator-(Duration duration) const { return {nanoseconds - duration.nanoseconds}; }

    friend constexpr bool operator==(Instant, Instant) = default;
    friend constexpr bool operator<(Instant a, Instant b) { return a.nanoseconds < b.nanoseconds; }
    friend constexpr bool operator<=(Instant a, Instant b) { return a.nanoseconds <= b.nanoseconds; }
    friend constexpr bool operator>(Instant a, Instant b) { return a.nanoseconds > b.nanoseconds; }
    friend constexpr bool operator>=(Instant a, Instant b) { return a.nanoseconds >= b.nanoseconds; }
};

class Stopwatch {
public:
    Stopwatch() : m_start(Instant::now()) {}
    void restart() { m_start = Instant::now(); }
    Duration elapsed() const { return Instant::now() - m_start; }

private:
    Instant m_start;
};

// Identifier of the calling OS thread (1 on single-threaded WebAssembly).
u64 currentThreadId();

} // namespace nt
