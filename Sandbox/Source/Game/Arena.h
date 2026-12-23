#pragma once

#include <Nothonics/ECS/World.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Network/Replication.h>

// A small game for several players, seen from above: run around walls and shoot at each other. The same rules run on the
// server and, for the own player, on each client.
namespace sandbox::arena {

inline constexpr nt::u64 kProtocol = 0x4152454E41000002; // another number for each version that does not fit the others
inline constexpr nt::u16 kUdpPort = 27750, kWebPort = 27751, kRtcPort = 27752, kQuicPort = 27753;
inline constexpr nt::f32 kRadius = 0.5f, kRange = 40.0f;
inline constexpr nt::Vec2 kHalf{16.0f, 9.0f}; // of the ground, in meters
inline constexpr nt::i32 kFullLife = 5;
inline constexpr nt::f64 kReload = 0.35; // seconds

enum Channel : nt::u32 { kTalk, kState, kEffects };

struct Wall {
    nt::Vec2 center, half;
};
nt::Span<const Wall> walls();

// Components
struct Body {
    nt::Vec2 at{};
    nt::f32 aim = 0.0f; // radians
};
struct Fighter {
    nt::i32 life = kFullLife, score = 0;
    nt::u8 color = 0;
};
struct Named {
    nt::String text;
};
struct Input {
    nt::i32 x = 0, y = 0; // -1 to 1
    nt::f32 aim = 0.0f;
    bool fire = false;
};
struct Shot { // for the picture and the sound
    nt::Vec2 from{}, to{};
    bool hit = false;
    nt::u32 who = 0, tick = 0; // Replicated::id of the shooter, and when
};

nt::network::ReplicatedTypes types();
nt::network::HostDesc hostDesc();
void step(Body& body, const Input& input); // 1/60 s
// How far a line goes until it meets a wall, up to `length`
nt::f32 reach(nt::Vec2 from, nt::Vec2 direction, nt::f32 length);

class Server {
public:
    Server(nt::network::Transport& transport, nt::u32 bots);
    void step(nt::f64 now); // 60 times per second

    nt::network::Host host;
    nt::ecs::World world;
    nt::network::ReplicationServer replication;

private:
    struct Player {
        nt::network::PeerId peer; // null: a bot
        nt::ecs::Entity entity;
        nt::f64 mayFire = 0.0, back = 0.0; // times
        Input input;
        nt::u32 thinks = 0;
    };
    void enter(nt::network::PeerId peer, nt::StringView name);
    void think(Player& bot);
    void use(Player& player, const Input& input, nt::f64 view);
    void fire(Player& player, nt::f64 view);
    nt::Vec2 freePlace();

    nt::Array<Player> m_players;
    nt::Pcg32 m_random{7};
    nt::f64 m_now = 0.0;
    nt::u32 m_colors = 0;
};

class Client {
public:
    Client(nt::network::Transport& transport, const nt::network::Endpoint& server, nt::StringView name);
    void step(nt::f64 now, const Input& input); // 60 times per second

    enum class State : nt::u8 { Connecting, Playing, Over };
    State state = State::Connecting;
    nt::network::DisconnectReason why = nt::network::DisconnectReason::None;
    nt::ecs::World world;
    nt::network::Host host;
    nt::network::PeerId server;
    nt::network::ReplicationClient replication;
    nt::Array<Shot> shots; // new ones, at the moment they are to be seen; the user clears it

private:
    void fire(nt::f64 now);
    nt::f64 m_mayFire = 0.0;
};

} // namespace sandbox::arena
