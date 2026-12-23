#include <Game/LanternGame.h>
#include <Game/Sounds.h>
#include <Game/Storage.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using input::Control;
using physics::Shape2D;
using render::SpriteTexture;

namespace {
constexpr u32 kRows = 18, kLevels = 3;
constexpr f32 kGravity = 34.0f, kJumpSpeed = 14.6f, kRunSpeed = 7.0f; // a jump is 3.1 tiles high and 6 wide
constexpr Vec2 kHeroSize{1.05f, 1.4f};
constexpr f32 kFeet = 0.66f; // from the middle of the hero down to the ground
constexpr const char* kNames[kLevels] = {"The Green Hills", "The Road at Dusk", "The Old Cave"};
u32 pictureOf(Picture p) { return static_cast<u32>(p); }
f32 topOf(u32 height) { return static_cast<f32>(height); } // world y of the ground's top: the map stands on y = 0
} // namespace

Span<const LanternGame::Piece> LanternGame::piecesOf(u32 level) {
    static constexpr Piece kHills[] = {
        {6, 9, "......"}, {10, 3, "..P.....oo"}, {6, 4, "oo...o"}, {5, 5, "..oo."}, {8, 3, "..s....."}, {3, 0, ".oo"}, {8, 3, "o...^..o"}, {7, 4, "...O.O."}, {4, 0, "...."}, {9, 4, "...s...o."},
        {5, 6, ".ooo."}, {7, 3, "C.....^"}, {3, 0, ".o."}, {10, 4, "..B..s...."}, {4, 6, "oo.."}, {4, 0, ".oo."}, {8, 5, "...O.O.."}, {9, 3, "...s..s.."}, {6, 5, "..oo.."}, {10, 3, "....oo.D.."}, {6, 10, "......"},
    };
    static constexpr Piece kDusk[] = {
        {6, 9, "......"}, {9, 4, "..P..T..o"}, {4, 0, ".oo."}, {6, 4, "o..^^."}, {7, 5, ".T.s..."}, {9, 0, "....M...."}, {6, 5, "..oo.T"}, {4, 7, "o..o"}, {8, 5, "...s...."}, {7, 3, "T..J..."}, {5, 7, "ooooo"},
        {8, 4, "C.^...T."}, {4, 0, ".oo."}, {8, 5, "..s..O.."}, {3, 7, "oo."}, {10, 0, "....M....."}, {7, 5, "o.CT..o"}, {8, 3, "....^^.s"}, {6, 5, ".T.oo."}, {4, 0, ".oo."}, {10, 4, "..T..o.D.."}, {6, 11, "......"},
    };
    static constexpr Piece kCave[] = {
        {6, 14, "......"}, {8, 5, "..P...oo"}, {3, 0, ".o."}, {5, 6, "..T.."}, {5, 4, ".s..."}, {5, 6, "oo..^"}, {9, 0, "....M...."}, {6, 6, ".C..o."}, {6, 4, ".^^..."}, {7, 6, "..s...."}, {4, 0, ".oo."}, {7, 5, "...O.T."},
        {7, 3, "s..J..."}, {5, 8, "oo.oo"}, {11, 5, "C.....^^..."}, {10, 0, "....M....."}, {8, 6, ".C...s.."}, {4, 0, ".oo."}, {5, 7, "..T.."}, {8, 5, "..s..s.."}, {5, 7, "..^.."}, {4, 0, "...."}, {9, 6, "..oT..D.."}, {6, 14, "......"},
    };
    if (level == 0) return kHills;
    if (level == 1) return kDusk;
    return kCave;
}

bool LanternGame::build() {
    engine().physics2D().setGravity({0, -kGravity});
    for (u32 i = 0; i < pictureOf(Picture::Count); ++i) m_pictures[i] = engine().sprites().addTexture(drawPicture(static_cast<Picture>(i)), true);
    m_dot = engine().sprites().addTexture(drawDot(32));
    m_tilesTexture = engine().sprites().addTexture(drawTiles(), true);
    for (u32 i = 0; i < 3; ++i) m_hills[i] = engine().sprites().addTexture(drawHills(11 + i, 512, 128), true);
    m_jumpSound = makeSlide(260.0f, 560.0f, 0.16f);
    m_coinSound = makePing(1320.0f);
    m_hurtSound = makeSlide(520.0f, 110.0f, 0.5f);
    m_stompSound = makeThud(3);
    m_flagSound = makePing(660.0f);
    m_winSound = makePing(880.0f);
    m_springSound = makeSlide(180.0f, 900.0f, 0.28f);
    m_music = makeMusic(0);
    m_tune = engine().audio().play(m_music, {.volume = 0.25f, .loop = true});

    input::InputContext& c = controls();
    m_move = &c.addAction("run", input::ActionType::Axis);
    m_move->bindComposite1D(Control::key(platform::Key::A), Control::key(platform::Key::D));
    m_move->bindComposite1D(Control::key(platform::Key::Left), Control::key(platform::Key::Right));
    m_move->bind(Control::gamepadAxis(platform::GamepadAxis::LeftX)).process(input::Processor::deadZone(0.25f));
    m_jump = button("jump", platform::Key::Space, platform::GamepadButton::A);
    m_jump->bind(Control::key(platform::Key::W));
    m_jump->bind(Control::key(platform::Key::Up));
    m_pause = button("pause", platform::Key::P, platform::GamepadButton::Start);

    const String best = loadText("Lantern.best");
    m_best = 0.0f;
    if (!parseF32(best, m_best)) m_best = 0.0f; // nothing saved yet
    viewHeight = 13.0f;
    m_state = State::Title;
    m_lives = 3, m_collected = m_total = 0, m_time = 0.0f;
    start(0);
    return true;
}

void LanternGame::play(const audio::Sound& sound, f32 volume, f32 pitch) { engine().audio().play(sound, {.volume = volume, .pitch = pitch}); }

ecs::Entity LanternGame::sprite(SpriteTexture texture, Vec2 at, Vec2 size, f32 layer, LinearColor color) {
    SpriteRenderer look;
    look.texture = texture;
    look.sprite.size = size;
    look.sprite.layer = layer;
    look.sprite.color = color;
    const Entity e = world().create(LocalTransform{Transform::fromTranslation({at.x, at.y, 0})}, move(look));
    m_all.push(e);
    return e;
}

u32 LanternGame::groundAt(f32 x) const { return x < 0.0f ? 20 : static_cast<u32>(x) < m_columns ? m_ground[static_cast<u32>(x)] : 20; }

void LanternGame::leave() {
    for (const Entity e : m_all) {
        if (world().alive(e)) world().destroyRecursive(e);
    }
    m_all.clear(), m_ground.clear(), m_coins.clear(), m_slimes.clear(), m_movers.clear(), m_springs.clear(), m_spikes.clear(), m_flags.clear(), m_flagEntities.clear(), m_puffs.clear();
}

void LanternGame::start(u32 level) {
    if (unattended()) NT_LOG_INFO("Lantern", "Level %u after %s, hurt %u times", level + 1, timeText(m_time).cStr(), m_hurts);
    leave();
    m_level = level;
    const Span<const Piece> pieces = piecesOf(level);
    m_columns = 0;
    for (const Piece& piece : pieces) m_columns += piece.width;

    m_set.texture = m_tilesTexture;
    m_map.resize(m_columns, kRows);
    m_behind.resize(m_columns, kRows);
    const TilePicture top = level == 2 ? TilePicture::Cave : TilePicture::Grass, inside = level == 2 ? TilePicture::Cave : TilePicture::Earth;
    const auto tileOf = [](TilePicture t) { return render::tile(static_cast<u32>(t)); };
    const auto blocks = [&](Entity e, const Shape2D& shape, physics::BodyType type, bool oneWay = false) {
        Collider2D collider;
        collider.shape = shape;
        collider.desc.oneWay = oneWay;
        collider.desc.material.friction = 0.6f;
        world().add(e, move(collider));
        if (type == physics::BodyType::Static) return;
        RigidBody2D body;
        body.desc.type = type;
        world().add(e, body);
    };

    u32 column = 0, before = 0;
    for (const Piece& piece : pieces) {
        const u32 height = piece.height;
        for (u32 i = 0; i < piece.width; ++i, ++column) {
            m_ground.push(height);
            for (u32 y = 0; y < height; ++y) m_map.set(column, kRows - 1 - y, tileOf(y + 1 == height ? top : inside));
            if (level == 2) {
                const u32 roof = 3 + (column * 7 + column / 3) % 2;
                for (u32 y = 0; y < roof; ++y) m_map.set(column, y, tileOf(TilePicture::Cave));
                for (u32 y = roof; y < kRows; ++y) m_behind.set(column, y, tileOf(TilePicture::Brick));
            }
            const char thing = piece.things[i];
            const u32 ground = height ? height : before;
            const Vec2 at{static_cast<f32>(column) + 0.5f, topOf(ground)};
            if (thing == 'P') m_begin = at + Vec2{0, kFeet};
            else if (thing == 'o') m_coins.push({sprite(m_pictures[pictureOf(Picture::Coin)], at + Vec2{0, height ? 0.7f : 1.9f}, {0.62f, 0.62f}, 3.0f), at + Vec2{0, height ? 0.7f : 1.9f}});
            else if (thing == 'O') {
                const Vec2 high = at + Vec2{0, 2.6f};
                const Entity plank = sprite(m_pictures[pictureOf(Picture::Plank)], high - Vec2{0, 0.2f}, {2.0f, 0.36f}, 1.0f);
                blocks(plank, Shape2D::makeBox({1.0f, 0.16f}), physics::BodyType::Static, true);
                m_coins.push({sprite(m_pictures[pictureOf(Picture::Coin)], high + Vec2{0, 0.7f}, {0.62f, 0.62f}, 3.0f), high + Vec2{0, 0.7f}});
            } else if (thing == 's') {
                // It walks as far as the ground is level and nothing stings
                f32 low = at.x, high = at.x;
                for (u32 k = i; k > 0 && piece.things[k - 1] != '^' && piece.things[k - 1] != 'B' && i - k < 4; --k) low -= 1.0f;
                for (u32 k = i + 1; k < piece.width && piece.things[k] != '^' && piece.things[k] != 'B' && piece.things[k] != 'J' && k - i < 5; ++k) high += 1.0f;
                m_slimes.push({sprite(m_pictures[pictureOf(Picture::Slime)], at + Vec2{0, 0.36f}, {1.05f, 0.75f}, 4.0f), at + Vec2{0, 0.36f}, low, high, 1.5f + 0.4f * static_cast<f32>(level)});
            } else if (thing == '^') {
                m_map.set(column, kRows - 1 - height, tileOf(TilePicture::Spikes));
                m_spikes.push(at + Vec2{0, 0.45f});
            } else if (thing == 'T') {
                const Entity torch = sprite(m_pictures[pictureOf(Picture::Torch)], at + Vec2{0, 0.85f}, {0.7f, 1.22f}, 0.0f);
                LightSource2D light;
                light.light.position = {0, 0.4f};
                light.light.radius = 7.5f, light.light.color = {1, 0.65f, 0.3f, 1}, light.light.intensity = 1.25f, light.light.size = 0.2f;
                world().add(torch, move(light));
            } else if (thing == 'B') {
                blocks(sprite(m_pictures[pictureOf(Picture::Crate)], at + Vec2{0, 0.5f}, {0.96f, 0.96f}, 2.0f), Shape2D::makeBox({0.47f, 0.47f}), physics::BodyType::Dynamic);
            } else if (thing == 'C') {
                m_flags.push(at + Vec2{0, kFeet});
                m_flagEntities.push(sprite(m_pictures[pictureOf(Picture::Flag)], at + Vec2{0.2f, 0.8f}, {1.2f, 1.6f}, 0.0f, {0.45f, 0.45f, 0.5f, 1}));
            } else if (thing == 'D') {
                m_door = at;
                const Entity door = sprite(m_pictures[pictureOf(Picture::Door)], at + Vec2{0, 1.05f}, {1.68f, 2.1f}, 0.0f);
                LightSource2D light;
                light.light.radius = 5.0f, light.light.color = {0.7f, 0.85f, 1, 1};
                world().add(door, move(light));
            } else if (thing == 'J') {
                m_springs.push(at);
                sprite(m_pictures[pictureOf(Picture::Spring)], at + Vec2{0, 0.28f}, {1.0f, 0.57f}, 2.0f);
            } else if (thing == 'M') {
                const f32 middle = static_cast<f32>(column - i) + static_cast<f32>(piece.width) * 0.5f, reach = static_cast<f32>(piece.width) * 0.5f - 1.4f;
                const Entity plank = sprite(m_pictures[pictureOf(Picture::Plank)], {middle, at.y - 0.2f}, {2.6f, 0.4f}, 1.0f);
                blocks(plank, Shape2D::makeBox({1.3f, 0.18f}), physics::BodyType::Kinematic);
                m_movers.push({plank, {middle - reach, at.y - 0.2f}, {middle + reach, at.y - 0.2f}, 4.0f});
            }
        }
        if (height) before = height;
    }

    const Vec2 corner{0, static_cast<f32>(kRows)};
    m_all.push(world().create(LocalTransform{Transform::fromTranslation({corner.x, corner.y, 0})}, TileMapRenderer{.map = &m_map, .set = &m_set, .layer = 1.5f}));
    if (level == 2) m_all.push(world().create(LocalTransform{Transform::fromTranslation({corner.x, corner.y, 0})}, TileMapRenderer{.map = &m_behind, .set = &m_set, .layer = -5.0f}));
    Array<render::TileRectangle> areas;
    constexpr render::Tile spikes = render::tile(static_cast<u32>(TilePicture::Spikes));
    m_map.solidAreas([](render::Tile t) { return t != render::kNoTile && t != spikes; }, areas);
    for (const render::TileRectangle& area : areas) {
        const Vec2 half = Vec2{static_cast<f32>(area.width), static_cast<f32>(area.height)} * 0.5f;
        const Entity e = world().create(LocalTransform{Transform::fromTranslation({static_cast<f32>(area.x) + half.x, corner.y - static_cast<f32>(area.y) - half.y, 0})}, LightBlocker2D{half});
        blocks(e, Shape2D::makeBox(half), physics::BodyType::Static);
        m_all.push(e);
    }

    // What is far away moves less than the camera
    const LinearColor colors[2][3] = {{colorFromHex(0x86B4D8), colorFromHex(0x6FA08C), colorFromHex(0x4F8A55)}, {colorFromHex(0x5A4A78), colorFromHex(0x48395F), colorFromHex(0x362A48)}};
    for (u32 i = 0; i < 3; ++i) {
        for (u32 k = 0; k < 3; ++k) m_backs[i][k] = level == 2 ? Entity{} : sprite(m_hills[i], {}, {32.0f, 9.0f}, -20.0f + static_cast<f32>(i), colors[level][i]);
    }
    const LinearColor skies[] = {colorFromHex(0xA9DCF5), colorFromHex(0x2A2146), colorFromHex(0x05050A)};
    engine().clearColor = skies[level];
    const LinearColor ambient[] = {{1, 1, 1, 1}, {0.42f, 0.36f, 0.5f, 1}, {0.07f, 0.07f, 0.11f, 1}};
    world().getMut<Camera2DView>(eye())->ambient = ambient[level];

    m_hero = sprite(m_pictures[pictureOf(Picture::HeroStand)], m_begin, kHeroSize, 5.0f);
    Collider2D body;
    body.shape = Shape2D::makeCapsule({0, -0.34f}, {0, 0.36f}, 0.32f);
    body.desc.material.friction = 0.0f;
    world().add(m_hero, move(body));
    RigidBody2D rigid;
    rigid.desc.fixedRotation = true;
    rigid.desc.allowSleeping = false;
    world().add(m_hero, rigid);
    m_heroLight = {};
    if (level > 0) {
        m_heroLight = sprite(m_pictures[pictureOf(Picture::Lamp)], {}, {0.4f, 0.46f}, 6.0f);
        LightSource2D light;
        light.light.radius = level == 2 ? 6.5f : 4.5f, light.light.color = {1, 0.85f, 0.55f, 1}, light.light.intensity = 1.1f, light.light.size = 0.15f;
        world().add(m_heroLight, move(light));
    }
    m_heroBody = {};
    m_safe = 0.0f, m_walked = 0.0f, m_facing = 1.0f, m_since = m_wanted = 1.0f, m_grounded = false;
    m_total += m_coins.size();
    m_follow.lowest = {0.0f, 0.0f};
    m_follow.highest = {static_cast<f32>(m_columns), static_cast<f32>(kRows)};
    m_follow.lookAhead = {0.35f, 0.0f};
    m_follow.pixelSize = 0.0f;
    const Vec2 screen = screenSize();
    m_follow.jump(m_begin, {viewHeight * screen.x / screen.y, viewHeight});
}

void LanternGame::spawn(Vec2 at) {
    world().getMut<LocalTransform>(m_hero)->value.translation = {at.x, at.y, 0};
    if (m_heroBody.valid()) engine().physics2D().setPose(m_heroBody, at, 0.0f), engine().physics2D().setVelocity(m_heroBody, {}, 0.0f);
    m_safe = 1.5f;
    m_since = m_wanted = 1.0f;
}

void LanternGame::puffs(Vec2 at, u32 count, LinearColor color, f32 speed) {
    Pcg32 random(frames() * 31 + count);
    for (u32 i = 0; i < count; ++i) {
        const f32 a = random.nextFloat() * kTwoPi, s = speed * (0.4f + 0.6f * random.nextFloat()), life = 0.3f + 0.4f * random.nextFloat();
        m_puffs.push({sprite(m_dot, at, Vec2{0.16f}, 7.0f, color), at, Vec2{cos(a), abs(sin(a))} * s, life, life});
    }
}

void LanternGame::hurt() {
    if (m_state != State::Playing || m_safe > 0.0f) return;
    play(m_hurtSound);
    puffs(engine().physics2D().position(m_heroBody), 18, colorFromHex(0xC8402B), 6.0f);
    m_state = State::Dying;
    m_wait = 0.9f;
    ++m_hurts;
    if (unattended()) NT_LOG_INFO("Lantern", "Hurt at column %.1f", static_cast<f64>(engine().physics2D().position(m_heroBody).x));
    else --m_lives;
    engine().physics2D().setVelocity(m_heroBody, {0, 9.0f}, 0.0f);
}

bool LanternGame::standsOn(Vec2 at, f32 depth) const {
    physics::RayHit2D hit;
    physics::QueryFilter filter;
    filter.ignore = m_heroBody;
    return const_cast<LanternGame*>(this)->engine().physics2D().shapeCast(Shape2D::makeCircle(0.29f, {0, -0.34f}), physics::Pose2D{at, {1, 0}}, {0, -depth}, hit, filter) && hit.normal.y > 0.6f;
}

// Plays by itself, for demonstrations and tests: runs to the right, and jumps over what is in the way.
void LanternGame::bot(f32& run, bool& jump) {
    const Vec2 at = engine().physics2D().position(m_heroBody);
    const u32 here = groundAt(at.x);
    run = 1.0f;
    jump = false;
    if (m_grounded) {
        const u32 next = groundAt(at.x + 0.9f);
        jump = next > here || (next == 0 && here != 0);
        for (const Vec2 spike : m_spikes) jump = jump || (spike.x > at.x && spike.x - at.x < 1.5f && abs(spike.y - at.y) < 1.5f);
        for (const Slime& slime : m_slimes) jump = jump || (slime.flat < 0.0f && slime.at.x > at.x - 0.3f && slime.at.x - at.x < 2.4f && abs(slime.at.y - at.y) < 1.2f);
        for (const Mover& mover : m_movers) {
            const Vec3 plank = world().get<LocalTransform>(mover.entity)->value.translation;
            const bool ahead = mover.from.x > at.x && mover.from.x - at.x < 5.0f, on = abs(plank.x - at.x) < 1.5f && here == 0;
            if (ahead && groundAt(at.x + 1.2f) == 0) { // waits for it
                run = plank.x - at.x < 3.2f && groundAt(at.x + 0.6f) != 0 ? 1.0f : groundAt(at.x + 0.7f) == 0 ? 0.0f : 0.4f;
                jump = plank.x - at.x < 3.0f;
                run = jump ? 1.0f : run;
            }
            if (on) {
                const bool there = groundAt(at.x + 3.0f) != 0;
                run = there ? 1.0f : clamp((plank.x - at.x) * 2.0f, -1.0f, 1.0f);
                jump = there;
            }
        }
    }
    if (m_grounded && groundAt(at.x + 0.9f) > here + 3) m_botBack = true; // too high: back to the spring
    if (m_botBack) {
        run = -1.0f, jump = false;
        for (const Vec2 spring : m_springs) {
            if (abs(spring.x - at.x) < 1.0f) run = 0.0f, m_botBack = at.y - spring.y < 1.5f;
        }
    }
    if (!m_grounded) { // not down into a gap
        const Vec2 v = engine().physics2D().velocity(m_heroBody);
        const u32 floorAhead = max(groundAt(at.x + 1.0f), max(groundAt(at.x - 1.0f), here));
        const f32 drop = max(at.y - kFeet - topOf(floorAhead), 0.0f);
        const f32 left = (v.y + sqrt(v.y * v.y + 2.0f * kGravity * drop)) / kGravity;
        const f32 lands = at.x + kRunSpeed * left;
        if (groundAt(lands) == 0 || groundAt(lands - 0.4f) == 0) {
            const bool back = groundAt(at.x) != 0 && v.y < 6.0f && groundAt(lands + 1.2f) == 0;
            run = back ? clamp(-v.x, -1.0f, 1.0f) : 1.0f;
        }
        for (const Mover& mover : m_movers) { // onto the plank, or from it to the other side
            const Vec3 plank = world().get<LocalTransform>(mover.entity)->value.translation;
            if (at.x > mover.from.x - 2.5f && at.x < mover.to.x + 1.5f && groundAt(at.x + 3.2f) == 0) run = clamp((plank.x - at.x) * 1.2f, -1.0f, 1.0f);
        }
    }
    m_botJump = jump || (m_botJump && !m_grounded); // holds it for the whole jump
}

void LanternGame::step(f32 dt) {
    for (const Mover& mover : m_movers) {
        const Vec2 at = lerp(mover.from, mover.to, 0.5f - 0.5f * cos(seconds() * kTwoPi / mover.seconds));
        world().getMut<LocalTransform>(mover.entity)->value.translation = {at.x, at.y, 0};
    }
    m_heroBody = engine().body2DOf(m_hero);
    if (!m_heroBody.valid()) return;
    physics::World2D& physics = engine().physics2D();
    const Vec2 at = physics.position(m_heroBody);
    Vec2 v = physics.velocity(m_heroBody);
    if (m_state == State::Dying) return;
    if (m_state != State::Playing) return physics.setVelocity(m_heroBody, {0, v.y}, 0.0f);

    f32 run = m_move->value();
    bool jump = m_wanted < 0.12f, held = m_jump->down();
    if (unattended()) bot(run, jump), held = m_botJump;
    m_run = run;

    const bool before = m_grounded;
    m_grounded = v.y < 3.0f && standsOn(at, 0.12f);
    m_since = m_grounded ? 0.0f : m_since + dt;
    m_wanted += dt;
    if (m_grounded && !before) m_squash = 0.72f, puffs(at - Vec2{0, kFeet}, 4, {0.8f, 0.75f, 0.65f, 0.8f}, 2.0f);
    // The plank below takes along
    f32 carried = 0.0f;
    for (const Mover& mover : m_movers) {
        const physics::BodyId plank = engine().body2DOf(mover.entity);
        const Vec2 middle = physics.position(plank);
        if (m_grounded && abs(middle.x - at.x) < 1.6f && at.y - kFeet - middle.y < 0.6f && at.y > middle.y) carried = physics.velocity(plank).x;
    }
    const f32 goal = run * kRunSpeed + carried, change = (m_since < 0.05f ? 70.0f : 42.0f) * dt;
    v.x += clamp(goal - v.x, -change, change);
    if (jump && m_since < 0.09f) { // also a moment after the edge
        v.y = kJumpSpeed;
        m_since = m_wanted = 1.0f;
        m_rising = true;
        m_squash = 1.3f;
        play(m_jumpSound, 0.35f);
    }
    if (m_rising && !held && v.y > 5.0f) v.y = 5.0f; // a short press is a small jump
    if (v.y <= 5.0f) m_rising = false;
    v.y = max(v.y, -18.0f);
    for (const Vec2 spring : m_springs) {
        if (abs(at.x - spring.x) < 0.75f && at.y - kFeet - spring.y < 0.65f && at.y > spring.y && v.y <= 0.5f) v.y = 20.0f, m_rising = false, m_squash = 1.4f, play(m_springSound, 0.5f);
    }
    // Slimes: from above they are flat, from the side they hurt
    for (Slime& slime : m_slimes) {
        if (slime.flat >= 0.0f || abs(slime.at.x - at.x) > 0.75f || abs(slime.at.y - at.y) > 0.95f) continue;
        if (v.y < 0.5f && at.y - kFeet > slime.at.y - 0.1f) {
            slime.flat = 0.0f;
            v.y = held ? 13.0f : 9.0f;
            play(m_stompSound);
            puffs(slime.at, 10, colorFromHex(0x5AA843), 4.0f);
        } else {
            hurt();
            return;
        }
    }
    physics.setVelocity(m_heroBody, v, 0.0f);
    for (const Vec2 spike : m_spikes) {
        if (abs(spike.x - at.x) < 0.62f && abs(spike.y - (at.y - 0.35f)) < 0.62f) return hurt();
    }
    if (at.y < -1.5f) m_safe = 0.0f, hurt();
}

void LanternGame::frame(f32 dt) {
    m_wanted = m_jump->pressed() ? 0.0f : m_wanted;
    if (m_pause->pressed() && (m_state == State::Playing || m_state == State::Paused)) m_state = m_state == State::Playing ? State::Paused : State::Playing;
    engine().setPaused(m_state == State::Paused);
    if (unattended() && m_state == State::Title && frames() > 40) m_state = State::Playing;
    if (m_state == State::Paused || !m_heroBody.valid()) return;
    const Vec2 at = engine().physics2D().position(m_heroBody);
    m_safe = max(m_safe - dt, 0.0f);

    if (m_state == State::Playing) {
        m_time += dt;
        for (Coin& coin : m_coins) {
            if (coin.gone < 0.0f && length(coin.at - at) < 0.85f) coin.gone = 0.0f, ++m_collected, play(m_coinSound, 0.4f, 1.0f + 0.04f * static_cast<f32>(m_collected % 6));
        }
        for (u32 i = 0; i < m_flags.size(); ++i) {
            if (abs(m_flags[i].x - at.x) > 0.8f || abs(m_flags[i].y - at.y) > 5.0f || m_begin == m_flags[i] || m_flags[i].x < m_begin.x) continue;
            m_begin = m_flags[i];
            world().getMut<SpriteRenderer>(m_flagEntities[i])->sprite.color = {1, 1, 1, 1};
            play(m_flagSound);
            puffs(m_begin, 12, colorFromHex(0xFFD23F), 4.0f);
        }
        if (abs(m_door.x - at.x) < 0.5f && abs(m_door.y + 0.7f - at.y) < 0.8f) {
            play(m_winSound, 0.8f);
            m_state = m_level + 1 < kLevels ? State::Cleared : State::Won;
            m_wait = 1.2f;
            if (m_state == State::Won) NT_LOG_INFO("Lantern", "Played through in %s, hurt %u times", timeText(m_time).cStr(), m_hurts);
            if (m_state == State::Won && !unattended() && (m_best <= 0.0f || m_time < m_best)) m_best = m_time, saveText("Lantern.best", String::format("%.2f", static_cast<f64>(m_time)));
        }
    } else if (m_state == State::Dying) {
        m_wait -= dt;
        if (m_wait <= 0.0f) {
            m_state = m_lives > 0 ? State::Playing : State::Over;
            spawn(m_begin);
        }
    } else if (m_state == State::Cleared) {
        m_wait -= dt;
        if (m_wait <= 0.0f) start(m_level + 1), m_state = State::Playing;
        return;
    }

    // Everything that moves by itself
    for (Coin& coin : m_coins) {
        SpriteRenderer& look = *world().getMut<SpriteRenderer>(coin.entity);
        if (coin.gone >= 0.0f) {
            coin.gone += dt;
            look.sprite.color.a = saturate(1.0f - coin.gone * 3.0f);
            world().getMut<LocalTransform>(coin.entity)->value.translation.y = coin.at.y + coin.gone * 4.0f;
        } else {
            look.sprite.size.x = 0.62f * max(abs(cos(seconds() * 3.0f + coin.at.x)), 0.15f);
        }
    }
    for (Slime& slime : m_slimes) {
        SpriteRenderer& look = *world().getMut<SpriteRenderer>(slime.entity);
        if (slime.flat >= 0.0f) {
            slime.flat += dt;
            look.sprite.size = {1.35f, 0.75f * max(1.0f - slime.flat * 5.0f, 0.18f)};
            look.sprite.color.a = saturate(1.6f - slime.flat * 2.0f);
        } else {
            slime.at.x += slime.speed * dt;
            if (slime.at.x > slime.high) slime.speed = -abs(slime.speed);
            if (slime.at.x < slime.low) slime.speed = abs(slime.speed);
            const f32 wobble = 1.0f + 0.12f * sin(seconds() * 9.0f + slime.low);
            look.sprite.size = {1.05f / wobble * (slime.speed > 0.0f ? 1.0f : -1.0f), 0.75f * wobble};
            if (look.sprite.size.x < 0.0f) look.sprite.size.x = -look.sprite.size.x, look.sprite.uv = {1, 0, 0, 1};
            else look.sprite.uv = {0, 0, 1, 1};
        }
        world().getMut<LocalTransform>(slime.entity)->value.translation = {slime.at.x, slime.at.y - 0.375f + look.sprite.size.y * 0.5f, 0};
    }
    m_puffs.removeIf([&](Puff& puff) {
        puff.left -= dt;
        puff.velocity.y -= 12.0f * dt;
        puff.at += puff.velocity * dt;
        if (puff.left <= 0.0f) {
            world().destroy(puff.entity);
            m_all.removeIf([&](Entity e) { return e == puff.entity; });
            return true;
        }
        world().getMut<LocalTransform>(puff.entity)->value.translation = {puff.at.x, puff.at.y, 0};
        world().getMut<SpriteRenderer>(puff.entity)->sprite.color.a = puff.left / puff.whole;
        return false;
    });
}

void LanternGame::follow(f32 dt) {
    if (!m_heroBody.valid() || !world().alive(m_hero)) return;
    const Vec3 shown = world().get<WorldTransform>(m_hero)->matrix.translation();
    const Vec2 v = engine().physics2D().velocity(m_heroBody), screen = screenSize();
    if (m_state != State::Dying) m_follow.update(dt, shown.xy(), {viewHeight * screen.x / screen.y, viewHeight});
    center = m_follow.position();

    // The hero's picture: which way, which step, and how it is squashed
    if (abs(m_run) > 0.1f && m_state == State::Playing) m_facing = m_run > 0.0f ? 1.0f : -1.0f;
    m_walked += abs(v.x) * dt;
    m_squash += (1.0f - m_squash) * (1.0f - exp(-11.0f * dt));
    const Picture steps[] = {Picture::HeroStep, Picture::HeroPass, Picture::HeroStep, Picture::HeroStand};
    const Picture picture = m_state == State::Dying || !m_grounded ? Picture::HeroJump : abs(v.x) > 0.6f ? steps[static_cast<u32>(m_walked * 1.7f) % 4] : Picture::HeroStand;
    SpriteRenderer& look = *world().getMut<SpriteRenderer>(m_hero);
    look.texture = m_pictures[pictureOf(picture)];
    look.sprite.size = {kHeroSize.x / m_squash, kHeroSize.y * m_squash};
    look.sprite.origin = {0.5f, 0.5f + (kFeet / kHeroSize.y) * (1.0f - 1.0f / m_squash)}; // stays on its feet
    look.sprite.uv = m_facing > 0.0f ? Vec4{0, 0, 1, 1} : Vec4{1, 0, 0, 1};
    look.visible = m_safe <= 0.0f || modulo(m_safe * 9.0f, 1.0f) < 0.6f;
    if (!m_heroLight.isNull()) world().getMut<LocalTransform>(m_heroLight)->value.translation = {shown.x + 0.42f * m_facing, shown.y - 0.05f + 0.03f * sin(m_walked * 5.0f), 0};

    for (u32 i = 0; i < 3; ++i) {
        // Layer i follows the camera by this part, and its pictures go on without an end.
        const f32 with = 0.85f - 0.2f * static_cast<f32>(i), width = 32.0f, off = center.x * with + static_cast<f32>(i) * 11.0f;
        const f32 base = off + floor((center.x - off) / width) * width;
        for (u32 k = 0; k < 3; ++k) {
            if (m_backs[i][k].isNull()) continue;
            world().getMut<LocalTransform>(m_backs[i][k])->value.translation = {base + (static_cast<f32>(k) - 0.5f) * width, center.y * (0.7f - 0.12f * static_cast<f32>(i)) + 1.6f - 1.2f * static_cast<f32>(i), 0};
        }
    }
}

void LanternGame::overlay(ui::Context& ui) {
    const Vec2 screen = screenSize();
    const f32 unit = screen.y / 1080.0f;
    if (m_state != State::Title) {
        hearts(ui, m_lives, 3);
        write(ui, Vec2{36.0f, 100.0f} * unit, 34.0f, String::format("%u coins", m_collected), ui::Color::hex(0xFFD23F), ui::TextAlign::Left);
        write(ui, {screen.x - 36.0f * unit, 46.0f * unit}, 36.0f, timeText(m_time), kWhite, ui::TextAlign::Right);
        write(ui, {screen.x * 0.5f, 44.0f * unit}, 28.0f, kNames[m_level], kWhite);
    }
    u32 chosen = 0;
    const auto again = [&] {
        m_lives = 3, m_collected = m_total = 0, m_time = 0.0f;
        start(0);
        m_state = State::Playing;
        m_wanted = 1.0f;
    };
    const String best = m_best > 0.0f ? String::format("Best time: %s.", timeText(m_best).cStr()) : String();
    if (m_state == State::Title) {
        const String text = String::format("Find the doors before the light goes out. Jump onto slimes, stay away from spikes. A, D or arrows: run. Space: jump, longer for higher. P: pause. %s", best.cStr());
        const char* const choices[] = {"Play", "Back to the Sandbox"};
        if (menu(ui, "Lantern", text.cStr(), choices, chosen, m_jump->pressed())) chosen ? leaveDemo() : again();
    } else if (m_state == State::Paused) {
        const char* const choices[] = {"Go on", "From the beginning", "Back to the Sandbox"};
        if (menu(ui, "Pause", kNames[m_level], choices, chosen, m_jump->pressed())) {
            if (chosen == 0) m_state = State::Playing, m_wanted = 1.0f;
            else if (chosen == 1) again();
            else leaveDemo();
        }
    } else if (m_state == State::Cleared) {
        write(ui, screen * Vec2{0.5f, 0.35f}, 84.0f, "Through the door!", ui::Color::hex(0xFFD23F));
    } else if (m_state == State::Over || m_state == State::Won) {
        const bool won = m_state == State::Won;
        const String text = won ? String::format("Out again after %s, with %u of %u coins. %s", timeText(m_time).cStr(), m_collected, m_total, best.cStr()) : String::format("The light went out in %s, after %u coins.", kNames[m_level], m_collected);
        const char* const choices[] = {"Play again", "Back to the Sandbox"};
        if (menu(ui, won ? "You made it!" : "Dark", text.cStr(), choices, chosen, m_jump->pressed())) chosen ? leaveDemo() : again();
    }
}

} // namespace sandbox
