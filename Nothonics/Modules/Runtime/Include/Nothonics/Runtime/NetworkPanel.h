#pragma once

#include <Nothonics/Network/Host.h>
#include <Nothonics/UI/Context.h>

namespace nt::runtime {

// A window for developers: the connections of a host, how good they are, and what they send. With a simulated network, also
// its faults, to try the game with a bad one.
class NetworkPanel {
public:
    bool open = false;
    Vec2 position{80, 120}; // where it opens
    void draw(ui::Context& ui, const network::Host& host, network::SimulatedTransport* simulation = nullptr);

private:
    static constexpr u32 kSamples = 120; // ten per second
    Array<network::PeerId> m_peers;
    network::PeerId m_chosen;
    f32 m_roundTrips[kSamples] = {}, m_rates[kSamples] = {}; // of the chosen one: ms, KB per second
    u32 m_count = 0;
    f64 m_sampled = -1.0;
};

} // namespace nt::runtime
