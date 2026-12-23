#pragma once

#include <Game/Pixels.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Render/TileMap.h>

namespace sandbox {

// A small 2D game from the title to the end: run and jump through three places to the door, collect coins, jump onto
// slimes, and keep the best time.
class LanternGame final : public WorldDemo {
public:
    LanternGame() : WorldDemo("Lantern") {}

private:
    enum class State : nt::u8 { Title, Playing, Paused, Dying, Cleared, Won, Over };
    // The land from left to right: `width` columns of ground that is `height` tiles high, 0 for a gap. `things` has a letter
    // for each column, for what stands there: P player, o coin, O coin high up on a plank, s slime, ^ spikes, T torch,
    // B crate, C flag, D door, J spring, M a plank that moves across the gap.
    struct Piece {
        nt::u32 width, height;
        const char* things;
    };
    struct Coin {
        Entity entity;
        nt::Vec2 at;
        nt::f32 gone = -1.0f; // seconds since it was taken
    };
    struct Slime {
        Entity entity;
        nt::Vec2 at;
        nt::f32 low, high, speed; // where it walks
        nt::f32 flat = -1.0f;     // seconds since somebody jumped on it
    };
    struct Mover {
        Entity entity;
        nt::Vec2 from, to;
        nt::f32 seconds;
    };
    struct Puff { // dust and sparks
        Entity entity;
        nt::Vec2 at, velocity;
        nt::f32 left, whole;
    };

    bool flat() const override { return true; }
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context&) override {}
    void overlay(nt::ui::Context& ui) override;
    bool framed() const override { return false; }

    static nt::Span<const Piece> piecesOf(nt::u32 level);
    void start(nt::u32 level);
    void leave();
    void spawn(nt::Vec2 at);
    void hurt();
    void puffs(nt::Vec2 at, nt::u32 count, nt::LinearColor color, nt::f32 speed);
    void play(const nt::audio::Sound& sound, nt::f32 volume = 0.6f, nt::f32 pitch = 1.0f);
    void bot(nt::f32& run, bool& jump);
    bool standsOn(nt::Vec2 at, nt::f32 depth) const;
    nt::u32 groundAt(nt::f32 x) const;
    Entity sprite(nt::render::SpriteTexture texture, nt::Vec2 at, nt::Vec2 size, nt::f32 layer, nt::LinearColor color = {1, 1, 1, 1});

    nt::render::SpriteTexture m_pictures[static_cast<nt::u32>(Picture::Count)] = {};
    nt::render::SpriteTexture m_dot = 0, m_tilesTexture = 0, m_hills[3] = {};
    nt::render::TileMap m_map, m_behind;
    nt::render::TileSet m_set;
    nt::audio::Sound m_jumpSound, m_coinSound, m_hurtSound, m_stompSound, m_flagSound, m_winSound, m_springSound, m_music;
    nt::audio::VoiceId m_tune;

    // The level
    nt::Array<Entity> m_all; // everything that goes with it
    nt::Array<nt::u32> m_ground;
    nt::Array<Coin> m_coins;
    nt::Array<Slime> m_slimes;
    nt::Array<Mover> m_movers;
    nt::Array<nt::Vec2> m_springs, m_spikes, m_flags;
    nt::Array<Entity> m_flagEntities;
    nt::Array<Puff> m_puffs;
    Entity m_backs[3][3];
    nt::Vec2 m_door{}, m_begin{};
    nt::u32 m_level = 0, m_columns = 0;

    // The player
    Entity m_hero, m_heroLight;
    nt::physics::BodyId m_heroBody;
    nt::f32 m_since = 1.0f;     // seconds since they stood on something
    nt::f32 m_wanted = 1.0f;    // seconds since they wanted to jump
    nt::f32 m_walked = 0.0f, m_facing = 1.0f, m_safe = 0.0f, m_squash = 1.0f, m_wait = 0.0f, m_run = 0.0f;
    bool m_grounded = false, m_rising = false, m_botJump = false, m_botBack = false;
    nt::u32 m_lives = 3, m_collected = 0, m_total = 0, m_hurts = 0;
    nt::f32 m_time = 0.0f, m_best = 0.0f;

    State m_state = State::Title;
    nt::gameplay::FollowCamera2D m_follow;
    nt::input::Action *m_move = nullptr, *m_jump = nullptr, *m_pause = nullptr;
};

} // namespace sandbox
