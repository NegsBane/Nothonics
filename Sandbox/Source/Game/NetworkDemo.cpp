#include <Game/NetworkDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

using namespace nt;
using namespace nt::network;

namespace sandbox {

namespace {
CVar<String> gJoin("sandbox.join", "", "Networking demo: join the server at this address at once, such as 127.0.0.1:27750, rtc://127.0.0.1:27752, ws://127.0.0.1:27751, or the https:// address that SandboxServer prints");
constexpr u32 kColors[] = {0x4F8CFF, 0xFF6B5E, 0x57C785, 0xFFC857, 0xB07CFF, 0x4FD1D9, 0xFF8FC7, 0xC7D36F};
} // namespace

bool NetworkDemo::onStart(DemoContext&) {
    m_name = "You";
#if NT_PLATFORM_WEB
    m_address = String::format("rtc://localhost:%u", static_cast<u32>(arena::kRtcPort));
#else
    m_address = String::format("127.0.0.1:%u", static_cast<u32>(arena::kUdpPort));
#endif
    if (const StringView join = gJoin.get(); !join.empty()) {
        m_address = String(join);
        playAt(join);
    } else {
        playHere();
    }
    return true;
}
void NetworkDemo::onStop(DemoContext&) {
    if (m_client) {
        const PeerStats s = m_client->host.stats(m_client->server);
        const char* const states[] = {"connecting", "playing", "over"};
        NT_LOG_INFO("Sandbox", "Arena: %s, %u players, ping %.0f ms, %u corrections", states[static_cast<u32>(m_client->state)], m_client->replication.replicas.count(), s.roundTrip * 1000.0, m_client->replication.prediction().corrections);
    }
    end();
}

void NetworkDemo::end() {
    m_client.reset();
    m_server.reset();
    m_all = {};
    m_clientLine.reset();
    m_serverLine.reset();
    m_quic.reset();
    m_rtc.reset();
    m_web.reset();
    m_udp.reset();
    m_flashes.clear();
    m_problem = {};
}

void NetworkDemo::playHere() {
    end();
    const SimulatedTransport::Desc line{.latency = 0.05f, .jitter = 0.01f, .loss = 0.02f};
    LocalNetwork::Port& port = m_network.add();
    m_serverLine = makeUnique<SimulatedTransport>(port, line);
    m_clientLine = makeUnique<SimulatedTransport>(m_network.add(), line);
    m_server = makeUnique<arena::Server>(*m_serverLine, 5u);
    m_client = makeUnique<arena::Client>(*m_clientLine, port.endpoint(), m_name.view());
}

void NetworkDemo::playForOthers() {
    end();
    m_udp = makeUnique<UdpTransport>();
    m_web = makeUnique<WebSocketTransport>();
    m_rtc = makeUnique<RtcTransport>();
    if (!m_udp->open(platform::NetAddress::any(arena::kUdpPort)) || !m_web->listen(platform::NetAddress::any(arena::kWebPort)) || !m_rtc->listen({.address = platform::NetAddress::any(arena::kRtcPort)})) {
        end();
        m_problem = String::format("The ports %u to %u are not free.", static_cast<u32>(arena::kUdpPort), static_cast<u32>(arena::kRtcPort));
        return;
    }
    LocalNetwork::Port& port = m_network.add();
    m_all.add(*m_udp);
    m_all.add(*m_web);
    m_all.add(*m_rtc);
    m_all.add(port);
    m_server = makeUnique<arena::Server>(m_all, 3u);
    m_client = makeUnique<arena::Client>(m_network.add(), port.endpoint(), m_name.view());
}

void NetworkDemo::playAt(StringView address) {
    end();
    if (address.startsWith("ws://") || address.startsWith("wss://")) {
        m_web = makeUnique<WebSocketTransport>();
        const Endpoint to = m_web->connect(address);
        m_client = makeUnique<arena::Client>(*m_web, to, m_name.view());
        return;
    }
    if (address.startsWith("rtc://")) {
        m_rtc = makeUnique<RtcTransport>();
        const Endpoint to = m_rtc->connect(String::format("ws%.*s", static_cast<int>(address.size() - 3), address.data() + 3));
        m_client = makeUnique<arena::Client>(*m_rtc, to, m_name.view());
        return;
    }
    if (address.startsWith("https://")) {
        m_quic = makeUnique<WebTransport>();
        const Endpoint to = m_quic->connect(address);
        m_client = makeUnique<arena::Client>(*m_quic, to, m_name.view());
        return;
    }
    platform::NetAddress to;
    m_udp = makeUnique<UdpTransport>();
    if (!platform::NetAddress::parse(address, to, arena::kUdpPort)) {
        m_problem = "This is not an address, such as 192.168.1.20 or rtc://192.168.1.20:27752.";
    } else if (!m_udp->open(to.isLoopback() ? platform::NetAddress::loopback(0, to.six) : platform::NetAddress::any(0, to.six))) {
        m_problem = "UDP is not possible here. Browsers can use rtc://, https:// and ws:// addresses.";
    } else {
        m_client = makeUnique<arena::Client>(*m_udp, UdpTransport::to(to), m_name.view());
    }
}

void NetworkDemo::onEvent(DemoContext&, const platform::Event& event) {
    using platform::EventType;
    switch (event.type) {
    case EventType::KeyDown:
    case EventType::KeyUp: {
        using enum platform::Key;
        const platform::Key keys[] = {W, A, S, D}, arrows[] = {Up, Left, Down, Right};
        for (u32 i = 0; i < 4; ++i) {
            if (event.key.key == keys[i] || event.key.key == arrows[i]) m_keys[i] = event.type == EventType::KeyDown;
        }
        if (event.key.key == Space) m_fire = event.type == EventType::KeyDown;
        break;
    }
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
        m_mouse = {static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)};
        if (event.mouseButton.button == platform::MouseButton::Left) m_fire = event.type == EventType::MouseButtonDown;
        break;
    case EventType::MouseMove: m_mouse = {static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)}; break;
    case EventType::FocusLost:
        for (bool& key : m_keys) key = false;
        m_fire = false;
        break;
    default: break;
    }
}

void NetworkDemo::onUpdate(DemoContext& context, f64 deltaSeconds) {
    const f32 width = static_cast<f32>(context.extent.width), height = static_cast<f32>(context.extent.height);
    const f32 beside = min(m_window, width * 0.4f); // the window
    m_scale = min((width - beside) / 33.0f, height / 20.0f);
    m_middle = {beside + (width - beside) * 0.5f, height * 0.5f};
    if (m_autorun > 0.0) {
        m_autorun -= deltaSeconds;
        if (m_autorun <= 0.0) return context.requestQuit();
        const u32 phase = static_cast<u32>(m_time * 2.0);
        for (u32 i = 0; i < 4; ++i) m_keys[i] = phase % 4 == i;
        m_fire = phase & 1;
    }
    for (u32 steps = m_timestep.advance(deltaSeconds); steps > 0; --steps) {
        m_time += 1.0 / 60.0;
        if (m_server) m_server->step(m_time);
        if (!m_client) continue;
        arena::Input input;
        input.x = m_keys[3] - m_keys[1];
        input.y = m_keys[0] - m_keys[2];
        input.fire = m_fire;
        m_client->world.each<const Replicated, const arena::Body>([&](ecs::Entity, const Replicated& r, const arena::Body& body) {
            const Vec2 to = m_mouse - toScreen(body.at);
            if (r.mine) input.aim = atan2(-to.y, to.x);
        });
        m_client->step(m_time, input);
        for (const arena::Shot& shot : m_client->shots) m_flashes.push({shot, 0.0f});
        m_client->shots.clear();
        if (m_client->state == arena::Client::State::Over) {
            const String why = String::format("The connection is over: %s.", name(m_client->why));
            end();
            m_problem = why;
        }
    }
    for (u32 i = 0; i < m_flashes.size();) {
        m_flashes[i].age += static_cast<f32>(deltaSeconds);
        if (m_flashes[i].age > 0.25f) m_flashes.removeAt(i);
        else ++i;
    }
}

void NetworkDemo::onUi(DemoContext&, ui::Context& ui) {
    ui::DrawList& ground = ui.background();
    const f32 s = m_scale;
    m_window = 344.0f * ui.scale();
    const auto box = [&](Vec2 center, Vec2 half, ui::Color fill, ui::Color border) {
        ground.box({toScreen({center.x - half.x, center.y + half.y}), toScreen({center.x + half.x, center.y - half.y})}, {.fill = fill, .border = border, .borderWidth = 2.0f, .radius = 6.0f});
    };
    box({}, arena::kHalf, ui::Color::hex(0x1B2130), ui::Color::hex(0x3A4560));
    for (const arena::Wall& w : arena::walls()) box(w.center, w.half, ui::Color::hex(0x44506E), ui::Color::hex(0x5B6A90));
    for (const Flash& f : m_flashes) {
        const u8 left = static_cast<u8>(255.0f * (1.0f - f.age / 0.25f));
        // It comes out of the cannon as long as it is seen, though the shooter goes on.
        Vec2 from = f.shot.from;
        if (const ecs::Entity shooter = m_client ? m_client->replication.replicas.entityOf(f.shot.who) : ecs::Entity{}; !shooter.isNull()) {
            const Vec2 at = m_client->world.get<arena::Body>(shooter)->at, way = f.shot.to - at;
            from = at + way * min(arena::kRadius / max(length(way), 0.01f), 1.0f);
        }
        ground.line(toScreen(from), toScreen(f.shot.to), ui::Color::hex(0xFFE9A8, left), s * 0.08f);
        if (f.shot.hit) ground.circle(toScreen(f.shot.to), s * (0.15f + f.age * 2.0f), ui::Color::hex(0xFF6B5E, static_cast<u8>(left / 2)));
    }
    struct Row {
        StringView name;
        i32 score;
        u32 color;
    };
    Array<Row> table;
    if (m_client) {
        const ui::TextStyle label{ui.fontFamily(), 14.0f * ui.scale()};
        m_client->world.each<const Replicated, const arena::Body, const arena::Fighter, const arena::Named>([&](ecs::Entity, const Replicated& r, const arena::Body& b, const arena::Fighter& f, const arena::Named& n) {
            const u32 color = kColors[f.color % 8];
            table.push({n.text.view(), f.score, color});
            const Vec2 at = toScreen(b.at);
            const u8 alpha = f.life > 0 ? 255 : 60;
            ground.line(at, at + Vec2{cos(b.aim), -sin(b.aim)} * s * 0.85f, ui::Color::hex(0xE8ECF5, alpha), s * 0.2f);
            ground.circle(at, s * arena::kRadius, ui::Color::hex(color, alpha));
            if (r.mine) ground.box({at - Vec2{s * 0.62f}, at + Vec2{s * 0.62f}}, {.border = ui::Color::hex(0xFFFFFF, 160), .borderWidth = 2.0f, .radius = s * 0.62f});
            for (i32 i = 0; i < f.life; ++i) ground.circle(at + Vec2{(static_cast<f32>(i) - 2.0f) * s * 0.2f, s * 0.8f}, s * 0.07f, ui::Color::hex(0x8BE28B));
            ground.text(at + Vec2{-s * 0.5f, -s * 1.1f}, label, n.text.view(), ui::Color::hex(0xC4CCDC));
        });
    }
    if (m_ghosts && m_server) { // where they are for the server, right now
        m_server->world.each<const arena::Body>([&](ecs::Entity, const arena::Body& b) {
            const Vec2 at = toScreen(b.at);
            ground.box({at - Vec2{s * 0.5f}, at + Vec2{s * 0.5f}}, {.border = ui::Color::hex(0xFFFFFF, 90), .borderWidth = 1.5f, .radius = s * 0.5f});
        });
    }

    if (ui.beginWindow("Arena", {.position = {16, 16}, .size = {320, 0}})) {
        ui.textField("Name", m_name);
        if (ui.button("Play here")) playHere();
        ui.tooltip("With a server in this program, behind a network that is as bad as you like");
#if !NT_PLATFORM_WEB
        if (ui.button("Play with others")) playForOthers();
        ui.tooltip("Others in your network can join, also with a browser. Windows may ask whether that is allowed");
#endif
        ui.textField("Address", m_address);
        if (ui.button("Join")) playAt(m_address.view());
        if (!m_problem.empty()) ui.paragraph(m_problem.view());
        if (m_client && m_client->state == arena::Client::State::Connecting) ui.label("Connecting...", ui.style().textDim);
        if (m_client && m_client->state == arena::Client::State::Playing) {
            const PeerStats stats = m_client->host.stats(m_client->server);
            const PredictionStats& prediction = m_client->replication.prediction();
            ui.labelFormat("Ping %.0f ms, others %.0f ms ago", stats.roundTrip * 1000.0, m_client->replication.shownDelay() * 1000.0);
            ui.labelFormat("%u steps ahead, %u corrections", prediction.waiting, prediction.corrections);
        }
        if (m_server) ui.checkbox("Show what the server sees", m_ghosts);
        ui.checkbox("Network", m_panel.open);
        ui.paragraph("WASD: run. Mouse: aim and shoot. SandboxServer runs this game without a window.");
    }
    ui.endWindow();
    if (!table.empty() && ui.beginWindow("Score", {.position = {16, 16}, .size = {320, 0}, .anchored = true, .anchor = {0, 1}})) {
        for (const Row& row : table) ui.labelFormat("%d  %.*s", row.score, static_cast<int>(row.name.size()), row.name.data());
    }
    if (!table.empty()) ui.endWindow();
    if (m_server) m_panel.draw(ui, m_server->host, m_serverLine.get());
    else if (m_client) m_panel.draw(ui, m_client->host);
}

} // namespace sandbox
