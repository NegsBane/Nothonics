#pragma once

// The world of a server, at its players. The server's entities with Replicated appear in the world of each client, with those
// of their components that are listed here, and follow every change: in as few bytes as possible, over a channel that may lose
// some. Both sides list the same types in the same order:
//
//   ReplicatedTypes types;
//   types.add<Position>([](auto& s, Position& p) { s.position(p.value, 1000.0f, 0.01f); },
//                       [](Position& out, const Position& a, const Position& b, f32 t) { out.value = lerp(a.value, b.value, t); },
//                       {.predicted = true});
//   types.add<Health>([](auto& s, Health& h) { s.whole(h.points, 0, 100); });
//   types.input<Steering>([](auto& s, Steering& i) { s.flag(i.left); s.flag(i.right); });
//
// Server, each fixed step:                                     Client:
//   for (NetEvent e; host.next(e);) server.handle(e) || ...;     each frame: the same with client.handle(e)
//   for each player:                                             client.simulate([&](const Steering& i) { move(mine, i); });
//       Steering i;                                              each fixed step: client.step(readKeys());
//       while (server.nextInput(peer, i)) move(player, i);       each frame: client.update(dt);
//   ...; server.tick(); host.flush();                            host.flush();
//
// How it feels right though the network is slow:
// - What the player steers moves at once: `simulate` runs on the client as on the server. When the server comes to another
//   result, the client starts from that and repeats the inputs that the server does not know yet.
// - All others are shown a little in the past, between two states that have arrived (types with a mix function).
// - The server turns the others back to what the player saw when they aimed: rewind().
// - What the others do, such as a shot, is shown when they are shown doing it: whenShown().

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/ECS/World.h>
#include <Nothonics/Network/BitStream.h>
#include <Nothonics/Network/Host.h>

namespace nt::network {

using ecs::Entity;

// Of a server: give it to the entities that others shall see. Clients have it on what the server has sent.
struct Replicated {
    u32 kind = 0; // for the game: what onSpawn makes of it, such as the number of a prefab
    PeerId owner = {}; // the player who steers it. On clients: null
    u32 id = 0;   // the same on all sides, for messages about it. Set by the server's first tick with it
    bool mine = false; // clients: this one steers it
};

enum class Audience : u8 { Everyone, Owner, Others }; // of the entity

struct ReplicatedOptions {
    Audience audience = Audience::Everyone;
    bool predicted = false; // `simulate` changes it on what is mine
};

class ReplicatedTypes {
public:
    static constexpr u32 kMost = 31;
    struct Type {
        ecs::ComponentId component = ecs::kInvalidComponent;
        u32 size = 0;
        void (*write)(BitWriter& s, const void* value) = nullptr; // null: there is nothing but that it is there
        void (*read)(BitReader& s, void* value) = nullptr;
        void (*measure)(BitMeasure& s, const void* value) = nullptr;
        void (*mix)(void* out, const void* a, const void* b, f32 t) = nullptr;
        ReplicatedOptions options;
    };

    // Functions without captures. `describe` works with `auto& s`: a BitWriter, a BitReader or a BitMeasure.
    template <typename T, typename Describe>
        requires(!__is_convertible_to(Describe, ReplicatedOptions))
    void add(Describe, ReplicatedOptions options = {}) {
        push<T, Describe>(options);
    }
    // Shown between two states. `mix` sets of `out` what `describe` describes, and nothing else.
    template <typename T, typename Describe, typename Mix>
        requires requires(Mix m, T& t) { m(t, t, t, 0.5f); }
    void add(Describe, Mix, ReplicatedOptions options = {}) {
        static_assert(__is_trivially_copyable(T) && alignof(T) <= 16, "states to mix are kept as bytes");
        push<T, Describe>(options);
        m_types.back().mix = [](void* out, const void* a, const void* b, f32 t) { Mix{}(*static_cast<T*>(out), *static_cast<const T*>(a), *static_cast<const T*>(b), t); };
    }
    template <typename T> // only that it is there
    void add(ReplicatedOptions options = {}) {
        Type t;
        t.component = ecs::componentId<T>();
        t.options = options;
        pushType(t);
    }
    // What players do in one fixed step
    template <typename T, typename Describe>
    void input(Describe) {
        static_assert(__is_trivially_copyable(T) && alignof(T) <= 16, "inputs are kept as bytes");
        m_input.size = sizeof(T);
        m_input.write = [](BitWriter& s, const void* v) { Describe{}(s, *static_cast<T*>(const_cast<void*>(v))); };
        m_input.read = [](BitReader& s, void* v) { Describe{}(s, *NT_PLACEMENT_NEW(v) T()); };
    }

    Span<const Type> all() const { return m_types.span(); }
    const Type& input() const { return m_input; }
    ReplicatedTypes copy() const {
        ReplicatedTypes out;
        for (const Type& t : m_types) out.m_types.push(t);
        out.m_input = m_input;
        return out;
    }

private:
    template <typename T, typename Describe>
    void push(ReplicatedOptions options) {
        Type t;
        t.component = ecs::componentId<T>();
        t.size = sizeof(T);
        t.write = [](BitWriter& s, const void* v) { Describe{}(s, *static_cast<T*>(const_cast<void*>(v))); };
        t.read = [](BitReader& s, void* v) { Describe{}(s, *static_cast<T*>(v)); };
        t.measure = [](BitMeasure& s, const void* v) { Describe{}(s, *static_cast<T*>(const_cast<void*>(v))); };
        t.options = options;
        pushType(t);
    }
    void pushType(const Type& type);
    Array<Type> m_types;
    Type m_input;
};

struct ReplicationDesc {
    u32 channel = 1;             // an Unreliable one, both ways, for nothing else
    f64 tickRate = 60.0;         // fixed steps per second
    u32 interval = 3;            // steps from one state to the next: 20 per second
    u32 maxBytes = 4000;         // of a state for one player. What does not fit comes later, the more important first
    f64 forgetAfter = 1.0;       // seconds that something must be of no importance before it disappears there
    f64 maxRewind = 0.5;         // seconds
    f64 delay = 0.0;             // of what clients show, in seconds. 0: as small as the network allows
};

namespace detail {
struct Bits { // a value as it is sent
    Array<u8> data;
    u32 count = 0;
    bool operator==(const Bits& o) const;
};
struct alignas(16) Block {
    u8 bytes[16];
};
struct States { // of one component in the past, for types with a mix function
    Array<u32> ticks;
    Array<Block> values;
    void push(u32 tick, const void* value, u32 size);
    const void* at(u32 index, u32 size) const { return values.data() + index * ((size + 15) / 16); }
    void dropFirst(u32 count, u32 size);
    // Between those around this time; the first or last one outside
    void mix(const ReplicatedTypes::Type& type, f64 tick, void* out) const;
};
} // namespace detail

class ReplicationServer {
public:
    // Without a host: only recordings
    ReplicationServer(ecs::World& world, Host* host, const ReplicatedTypes& types, const ReplicationDesc& desc = {});
    ~ReplicationServer();
    ReplicationServer(const ReplicationServer&) = delete;
    ReplicationServer& operator=(const ReplicationServer&) = delete;

    // Who comes and goes, and messages of our channel. True: the message was for it.
    bool handle(const NetEvent& event);
    // At the end of each fixed step: every few of them the players get the new state.
    void tick();
    u32 ticks() const { return m_tick; }
    u32 nextTick() const { return m_tick + 1; } // of the state that the game is working on: send it with what happens now, for
                                                // ReplicationClient::whenShown

    // How much an entity matters to a player: twice as much is sent twice as often when not everything fits. 0: not at all,
    // it disappears there. Such as 0 beyond 100 m, or behind walls, so that nobody can cheat.
    Delegate<f32(PeerId player, Entity entity)> importance;

    // The next step of a player. Mostly one per fixed step; none when it is late, and two to catch up. False: no more now.
    // `view`: what time the player saw then, for rewind().
    template <typename T>
    bool nextInput(PeerId player, T& input, f64* view = nullptr) {
        NT_ASSERT(sizeof(T) == m_types.input().size, "another type than that of ReplicatedTypes::input");
        return takeInput(player, &input, view);
    }
    // For the time of `then`, the entities of all others are where that player saw them. Only components with a mix function,
    // and only those: world transforms and bodies stay.
    void rewind(PeerId player, f64 view, FunctionRef<void()> then);

    Entity entityOf(u32 id) const;

    // A replay of all entities, from now on: see Replay
    void startRecording();
    void recordEvent(Span<const u8> data); // comes back at the same time
    bool recording() const { return m_recorder.get() != nullptr; }
    Array<u8> stopRecording();

private:
    struct Part {
        bool present = false;
        u32 version = 0, before = 0; // the ticks of the last change, and the one before
        detail::Bits bits;
        detail::States past;
    };
    struct Tracked {
        Entity entity;
        u32 id = 0, kind = 0;
        PeerId owner;
        u32 headVersion = 0, seen = 0, latest = 0; // latest: version of all
        bool gone = false;
        Array<Part> parts;
    };
    enum class Stage : u8 { Unknown, Told, Known, Leaving };
    struct Seen { // by one player
        Stage stage = Stage::Unknown;
        u32 since = 0, wanted = 0, goneSent = 0, clean = 0; // clean: all versions up to there are on the way
        f32 priority = 0.0f;
        Array<u32> sent, arrived; // ticks, for each type and the head
    };
    struct Item {
        u32 slot, id, mask;
        bool gone;
    };
    struct Message {
        u16 number = 0;
        u32 tick = 0;
        bool open = false;
        Array<Item> items;
    };
    struct Input {
        u32 number;
        f64 view;
        Array<detail::Block> data;
    };
    struct View;

    View* viewOf(PeerId player) const;
    void look();
    void write(View& view, u32 budget);
    void writeItem(BitWriter& s, const Tracked& t, u32 mask, bool isNew, bool mine) const;
    void arrived(View& view, Message& message);
    void lost(View& view, Message& message);
    void receive(View& view, Span<const u8> data);
    bool takeInput(PeerId player, void* input, f64* view);
    void record(u8 kind, Span<const u8> data);
    void keyframe();

    ecs::World& m_world;
    Host* m_host;
    ReplicatedTypes m_types;
    ReplicationDesc m_desc;
    Array<Tracked> m_tracked;
    Array<u32> m_free;
    HashMap<u32, u32> m_byId;
    Array<UniquePtr<View>> m_views;
    UniquePtr<View> m_recorder;
    Array<u8> m_recording;
    u32 m_tick = 0, m_nextId = 1, m_lastKeyframe = 0;
};

// Entities as a server or a recording tells of them
class Replicas {
public:
    Replicas(ecs::World& world, const ReplicatedTypes& types, const ReplicationDesc& desc);
    ~Replicas(); // the entities stay: see clear()
    Replicas(const Replicas&) = delete;
    Replicas& operator=(const Replicas&) = delete;

    // It has its components already. Add what the server does not send: the model, sounds...
    Delegate<void(Entity entity, const Replicated& what)> onSpawn;
    Delegate<void(Entity entity, const Replicated& what)> onDespawn; // it is destroyed after that, with its children

    Entity entityOf(u32 id) const; // null: not there, or not yet
    u32 count() const { return m_all.size(); }
    f64 viewTick() const { return m_view; } // what is shown
    void clear(); // destroys them

private:
    friend class ReplicationClient;
    friend class Replay;
    struct Part {
        bool present = false, known = false, settled = false; // settled: the last key is in the world
        u32 tick = 0;
        detail::Bits bits;
        detail::States keys;
    };
    struct Replica {
        Entity entity;
        u32 id = 0, kind = 0, since = 0, gone = 0, headTick = 0;
        bool mine = false;
        Array<Part> parts;
    };
    struct Header {
        u32 tick = 0;
        u16 number = 0;
        bool first = false;
        u32 input = 0; // the last one that the server has used
    };
    bool read(Span<const u8> data, Header& header);
    void show(f64 tick); // from there on, or back
    void put(Replica& r, u32 type);
    void spawn(Replica& r);
    void despawn(Replica& r);
    void remove(u32 index);

    ecs::World& m_world;
    ReplicatedTypes m_types;
    ReplicationDesc m_desc;
    Array<UniquePtr<Replica>> m_all;
    HashMap<u32, u32> m_byId;
    struct Gone {
        u32 id, tick;
    };
    Array<Gone> m_gone; // lately: late packets must not bring them back
    Array<detail::Block> m_scratch;
    f64 m_view = 0.0;
};

struct PredictionStats {
    u32 waiting = 0;     // inputs that the server has not used yet
    u32 corrections = 0; // how often the server came to another result
};

class ReplicationClient {
public:
    ReplicationClient(ecs::World& world, Host& host, PeerId server, const ReplicatedTypes& types, const ReplicationDesc& desc = {});

    Replicas replicas;

    bool handle(const NetEvent& event);
    // What an input does to the entities that are mine, in one fixed step: only to them, and only from what they and the
    // unchanging world are, exactly as on the server. It is called again for inputs of the past.
    template <typename F>
    void simulate(F function) {
        m_simulate = [function](const void* input) mutable { function(*static_cast<typename FirstArgument<decltype(&F::operator())>::Type*>(input)); };
    }
    bool repeating() const { return m_repeating; } // in `simulate`: no sounds now, they were heard already
    // Each fixed step: simulates, and tells the server. `simulate` gets the input as exact as it is sent.
    template <typename T>
    void step(const T& input) {
        NT_ASSERT(sizeof(T) == m_types.input().size, "another type than that of ReplicatedTypes::input");
        stepWith(&input);
    }
    // Each frame, with real time: moves all others.
    void update(f64 deltaSeconds);

    const PredictionStats& prediction() const { return m_stats; }
    // Calls it as soon as the others are shown as they were at that tick: in update(), or at once. Messages about shots and
    // steps come before that, while those who make them are still seen where they were.
    template <typename F>
    void whenShown(u32 tick, F what) {
        if (isShown(tick)) return what();
        m_later.push({tick, [held = makeUnique<F>(nt::move(what))] { (*held)(); }});
    }
    bool isShown(u32 tick) const { return m_anything && static_cast<f64>(tick) <= replicas.viewTick(); }
    f64 shownDelay() const { return m_delay; } // seconds that the others are behind the newest state

private:
    template <typename T>
    struct FirstArgument;
    template <typename C, typename R, typename A>
    struct FirstArgument<R (C::*)(const A&) const> {
        using Type = const A;
    };
    template <typename C, typename R, typename A>
    struct FirstArgument<R (C::*)(const A&)> {
        using Type = const A;
    };
    struct Frame {
        u32 number = 0;
        Array<detail::Block> input;
        Array<BitMeasure::Value> state; // of what is mine and predicted, after it
    };
    void stepWith(const void* input);
    void send();
    Array<BitMeasure::Value> predicted() const; // as it is now
    Array<BitMeasure::Value> confirmed();
    void correct(u32 input);

    ecs::World& m_world;
    Host& m_host;
    PeerId m_server;
    ReplicatedTypes m_types;
    ReplicationDesc m_desc;
    Delegate<void(const void* input)> m_simulate;
    Array<Frame> m_frames; // that the server does not know yet
    Frame m_confirmed;     // the last one that it knows
    u32 m_nextInput = 1;
    bool m_repeating = false, m_anything = false, m_mustAnswer = false;
    u16 m_newest = 0;
    u64 m_before = 0; // which of the 64 before that one have arrived
    u32 m_newestTick = 0;
    f64 m_sinceNewest = 0.0;
    f64 m_jitter = 0.0, m_delay = 0.0;
    PredictionStats m_stats;
    struct Later {
        u32 tick;
        Delegate<void()> what;
    };
    Array<Later> m_later;
};

// A recording of ReplicationServer, shown in a world with the same types.
class Replay {
public:
    Replay(ecs::World& world, const ReplicatedTypes& types, Array<u8> recording);

    Replicas replicas;
    Delegate<void(Span<const u8> data)> onEvent; // of recordEvent(). Not for what seek() jumps over

    bool valid() const { return m_valid; }
    f64 length() const { return m_length; } // seconds
    f64 time() const { return m_time; }
    bool atEnd() const { return m_time >= m_length; }
    void update(f64 deltaSeconds); // scaled as the player wants, but not backwards
    void seek(f64 seconds);

private:
    struct Entry {
        u8 kind;
        u32 tick, at, size;
    };
    static ReplicationDesc descOf(Span<const u8> recording);
    void play(f64 tick);
    Array<u8> m_data;
    Array<Entry> m_entries;
    u32 m_next = 0, m_first = 0;
    f64 m_length = 0.0, m_time = 0.0, m_tickRate = 60.0;
    bool m_valid = false;
};

} // namespace nt::network
