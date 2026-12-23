#pragma once

#include <Game/Arena.h>
#include <Game/Demo.h>

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Gameplay/FixedTimestep.h>
#include <Nothonics/Network/Rtc.h>
#include <Nothonics/Network/WebTransport.h>
#include <Nothonics/Runtime/NetworkPanel.h>

namespace sandbox {

// A game for several players (Arena.h): with a server in this program behind a network as bad as one likes, for others in
// the network, or at another computer.
class NetworkDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onStop(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    void onRender(DemoContext&, nt::rhi::CommandList*) override {}
    void onUi(DemoContext& context, nt::ui::Context& ui) override;
    void setAutorun(nt::u32 seconds) override { m_autorun = seconds; }

private:
    struct Flash {
        arena::Shot shot;
        nt::f32 age = 0.0f;
    };
    void playHere();
    void playForOthers();
    void playAt(nt::StringView address);
    void end();
    nt::Vec2 toScreen(nt::Vec2 world) const { return m_middle + nt::Vec2{world.x, -world.y} * m_scale; }

    // In the order they are made
    nt::network::LocalNetwork m_network;
    nt::UniquePtr<nt::network::SimulatedTransport> m_serverLine, m_clientLine;
    nt::UniquePtr<nt::network::UdpTransport> m_udp;
    nt::UniquePtr<nt::network::WebSocketTransport> m_web;
    nt::UniquePtr<nt::network::RtcTransport> m_rtc;
    nt::UniquePtr<nt::network::WebTransport> m_quic;
    nt::network::TransportGroup m_all;
    nt::UniquePtr<arena::Server> m_server;
    nt::UniquePtr<arena::Client> m_client;

    nt::gameplay::FixedTimestep m_timestep{1.0 / 60.0};
    nt::f64 m_time = 0.0, m_autorun = 0.0;
    nt::Vec2 m_middle{}, m_mouse{};
    nt::f32 m_scale = 40.0f, m_window = 344.0f;
    bool m_keys[4] = {}; // W A S D
    bool m_fire = false, m_ghosts = false;
    nt::Array<Flash> m_flashes;
    nt::runtime::NetworkPanel m_panel;
    nt::String m_address, m_name, m_problem;
};

} // namespace sandbox
