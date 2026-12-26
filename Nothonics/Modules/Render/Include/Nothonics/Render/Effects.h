#pragma once

// Particle effects that are composed of several emitters, and simulated on the CPU: explosions, fires with sparks and
// smoke, magic, debris, swords with trails. Particles change along curves, bounce off the world, and start other
// emitters when they are born, hit something or die. They draw as billboards, streaks, meshes, trails or flames, and a
// game can steer them. For very many simple particles (rain, dust, 100,000 sparks) use ParticleSystem, which runs on the GPU.
//
//   EffectDesc explosion;
//   EffectEmitter& debris = explosion.emitters.emplace();
//   debris.bursts.push({.time = 0.0f, .count = 30});
//   debris.draw = EffectDraw::Trails;
//   debris.collision = EffectCollision::World;
//   debris.sub.push({.when = SubEmitter::When::Hit, .emitter = 1, .count = 5});
//   EffectEmitter& sparks = explosion.emitters.emplace();
//   sparks.size.set({{0.0f, 0.05f}, {1.0f, 0.0f}});
//   ...
//   effects.play(explosion, position);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/FixedArray.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/Render/Scene.h>

namespace nt::render {

class Renderer;

// A value along a particle's life, from 0 to 1: straight lines between up to 8 keys.
template <typename T>
class LifeCurve {
public:
    static constexpr u32 kMostKeys = 8;
    struct Key {
        f32 at;
        T value;
    };
    LifeCurve(T constant) { m_keys.push(Key{0.0f, constant}); }
    LifeCurve(T start, T end) { m_keys.push(Key{0.0f, start}), m_keys.push(Key{1.0f, end}); }
    // In order of `at`.
    template <u32 N>
    void set(const Key (&keys)[N]) {
        static_assert(N <= 8, "At most 8 keys");
        m_keys.clear();
        for (const Key& key : keys) m_keys.push(key);
    }
    void setKeys(Span<const Key> keys) { // 1 to 8
        m_keys.clear();
        for (const Key& key : keys) m_keys.push(key);
    }
    Span<const Key> keys() const { return {m_keys.data(), m_keys.size()}; }
    T at(f32 time) const {
        u32 i = 0;
        while (i < m_keys.size() && m_keys[i].at <= time) ++i;
        if (i == 0) return m_keys[0].value;
        if (i == m_keys.size()) return m_keys[i - 1].value;
        const Key &a = m_keys[i - 1], &b = m_keys[i];
        return lerp(a.value, b.value, (time - a.at) / (b.at - a.at));
    }

private:
    FixedArray<Key, 8> m_keys;
};

struct EffectRange { // a random value between the two
    f32 low = 0.0f, high = 0.0f;
    constexpr EffectRange(f32 value) : low(value), high(value) {}
    constexpr EffectRange(f32 lowest, f32 highest) : low(lowest), high(highest) {}
};

enum class EffectShape : u8 {
    Cone,   // from a disk of `extent.x` radius, up to `spread` radians off the +y axis
    Sphere, // from a sphere of `extent.x` radius, outwards
    Box,    // from a box with these half extents, as from a cone
    Ring,   // from a circle of `extent.x` radius around y, outwards
};
enum class EffectDraw : u8 {
    Billboards, // turn towards the camera
    Streaks,    // along the velocity: `stretch` seconds of it long
    Meshes,     // instances of `mesh`, lit and casting shadows as any other
    Trails,     // ribbons along where the particles have been
    Flames,     // tongues of fire, that a shader makes: each particle is a sheet of them. See flameWidth
    None,       // only to start sub-emitters, or drawn by the game
};
enum class EffectCollision : u8 {
    None,
    Ground, // the plane y = `ground`
    World,  // what ParticleEffects::setCollision finds; the Engine asks the physics world
};

using EffectTexture = u32;
inline constexpr EffectTexture kSoftDot = 0;

struct EffectBurst {
    f32 time = 0.0f; // after the start of the emitter
    u32 count = 10;
};
struct SubEmitter {
    enum class When : u8 { Birth, Hit, Death };
    When when = When::Death;
    u32 emitter = 0; // of the effect; it goes on emitting by itself too, if it has a rate or bursts
    u32 count = 1;
    f32 inherit = 0.0f; // the part of the particle's velocity that the new ones have besides their own
};

struct EffectEmitter {
    // When. All in seconds.
    f32 delay = 0.0f;
    f32 duration = 1.0f; // of emission at `rate`
    f32 rate = 0.0f;     // particles per second
    FixedArray<EffectBurst, 8> bursts;
    u32 capacity = 256; // no more are alive at once

    // Where, and how they start. Relative to the effect.
    Vec3 offset{};
    EffectShape shape = EffectShape::Cone;
    Vec3 extent{0.05f, 0.05f, 0.05f};
    f32 spread = 0.4f;
    EffectRange lifetime{1.0f, 2.0f};
    EffectRange speed{1.0f, 3.0f};
    EffectRange scale{0.8f, 1.2f};  // of `size`
    EffectRange rotation{0.0f, kTwoPi};
    EffectRange spin{0.0f};         // radians per second
    bool attached = false;          // particles move along with the effect

    // Along their lives.
    LifeCurve<f32> size{0.1f};      // meters
    LifeCurve<LinearColor> color{LinearColor{1, 1, 1, 1}, LinearColor{1, 1, 1, 0}};
    f32 intensity = 1.0f;           // of the color, for what glows: 2000 and more in daylight
    Vec3 gravity{0, -9.81f, 0};
    LifeCurve<f32> drag{0.0f};      // the part of the speed lost per second
    f32 turbulence = 0.0f;          // acceleration by a noise that swirls (m/s^2)
    f32 turbulenceScale = 1.0f;     // size of the swirls (m)

    EffectCollision collision = EffectCollision::None;
    f32 ground = 0.0f;
    f32 bounce = 0.4f;   // the part of the speed that is left, away from the surface
    f32 friction = 0.3f; // that is lost along it
    bool dieOnHit = false;

    FixedArray<SubEmitter, 4> sub;

    EffectDraw draw = EffectDraw::Billboards;
    bool additive = true;
    bool lit = false;       // by the sky and sun instead of glowing
    f32 softness = 0.3f;    // fades where the scene is this near behind (m)
    f32 stretch = 0.05f;
    EffectTexture texture = kSoftDot;
    u32 columns = 1, rows = 1; // pictures in the texture, played once along the life
    MeshId mesh = kInvalidMesh;
    MaterialId material = 0;
    bool castShadows = true;
    f32 trailTime = 0.4f;   // seconds that a trail lasts; its width is `size`, and it narrows to nothing
    // Flames stand on their particle, upright whichever way the effect is turned, and `size` high. Three to six at a time
    // that take turns make a fire. The color is that of the middle: tips are darker, folds nearly white. Its alpha says how
    // much there is of the flame, from 0 to 1: it grows out of the ground and sinks back. Attached ones lean when they are
    // carried. They cover part of what is behind them, unless they are additive.
    f32 flameWidth = 0.7f;    // of the height
    f32 flameWildness = 1.0f; // 0: one calm flame, as of a candle; 1: many tongues that lick around
};

struct EffectDesc {
    Array<EffectEmitter> emitters;
    bool loops = false; // all emitters start again when the last has ended
};

struct EffectParticle {
    Vec3 position{};
    f32 age = 0.0f;
    Vec3 velocity{};
    f32 lifetime = 0.0f; // set the age to this to end it
    f32 scale = 1.0f;
    f32 rotation = 0.0f;
    f32 spin = 0.0f;
    u32 seed = 0; // a random number of its own
    LinearColor tint{1, 1, 1, 1};
    u32 trail = 0;                       // internal
    InstanceId instance = kInvalidId;
};

struct EffectHit {
    Vec3 position{};
    Vec3 normal{0, 1, 0};
};

using EffectId = u32;
inline constexpr EffectId kInvalidEffect = 0xFFFFFFFFu;

class ParticleEffects : public RenderFeature {
public:
    ParticleEffects();
    ~ParticleEffects() override;
    // Without it, effects are only simulated: for servers and tools. The scene is for particles that are meshes.
    bool initialize(Renderer& renderer, Scene* scene = nullptr);
    void shutdown();

    // sRGB pictures; white ones take the particles' colors.
    EffectTexture addTexture(const Image& image);
    void removeTexture(EffectTexture texture); // particles that still have it become soft dots

    // The description is copied. Effects that do not loop end by themselves when their last particle is gone; an id that
    // has ended is not valid, and is ignored by all functions.
    EffectId play(const EffectDesc& desc, const Mat4& transform, u64 seed = 0);
    EffectId play(const EffectDesc& desc, Vec3 position) { return play(desc, Mat4::translation(position)); }
    void move(EffectId id, const Mat4& transform);
    void stop(EffectId id);   // emits nothing more; what is there lives on
    void remove(EffectId id); // with all its particles
    bool alive(EffectId id) const { return find(id) != nullptr; }
    u32 effectCount() const;
    u32 particleCount() const;

    // The mesh is about to go: particles that are made of it are gone at once.
    void forgetMesh(MeshId mesh);

    // For a game that steers particles itself, between two updates. Empty if there is no such emitter.
    Span<EffectParticle> particles(EffectId id, u32 emitter);
    // Adds one to an emitter, in the world. Null when it is full.
    EffectParticle* spawn(EffectId id, u32 emitter, Vec3 position, Vec3 velocity);

    // Whether something is in the way between two points. Called from several threads at once.
    using Collide = Delegate<bool(Vec3 from, Vec3 to, EffectHit& hit)>;
    void setCollision(Collide collide) { m_collide = static_cast<Collide&&>(collide); }

    // Advances everything, once per frame.
    // (Ground heights keep counting from where the origin was at first.)
    void shiftOrigin(Vec3 offset) override;
    void update(f32 deltaSeconds);

    void transparent(FeatureContext& context) override;

private:
    struct TrailPoint {
        Vec3 position;
        f32 time;
    };
    static constexpr u32 kTrailPoints = 24;
    struct Trail {
        TrailPoint points[kTrailPoints];
        u32 first = 0, count = 0;
    };
    struct Emitter {
        Array<EffectParticle> particles;
        Array<Trail> trails;
        Array<u32> freeTrails;
        f32 due = 0.0f;   // particles owed by the rate
        u32 nextBurst = 0;
    };
    struct Spawn {
        u32 emitter;
        Vec3 position, velocity;
        bool own; // by a sub-emitter's shape and speed, plus the velocity
    };
    struct Effect {
        EffectDesc desc;
        Mat4 transform = Mat4::identity();
        Vec3 before{}, velocity{}; // where it was in the last update, and how fast it moves, smoothed
        Vec3 moved{};              // how fast it came here in this update: what it emits meanwhile is spread along that way
        Array<Emitter> emitters;
        Array<Spawn> spawns;
        Pcg32 random;
        f32 time = 0.0f;
        f32 total = 0.0f; // until the last emitter ends
        bool stopped = false;
        u32 generation = 0;
    };
    struct Vertex { // of trails
        Vec3 position;
        Vec2 uv;
        LinearColor color;
    };
    struct Quad {
        Vec4 positionSize;
        Vec4 axisRotation; // along which it is stretched (half its length), or zero; rotation. Flames: how far the tip leans; a number of its own
        Vec4 uvRect;       // flames: time, width, wildness, how much covers
        LinearColor color;
    };
    struct Texture {
        rhi::Texture* texture = nullptr;
    };
    struct Gpu;

    const Effect* find(EffectId id) const;
    Effect* find(EffectId id) { return const_cast<Effect*>(static_cast<const ParticleEffects*>(this)->find(id)); }
    void simulate(Effect& effect, f32 dt);
    void simulateEmitter(Effect& effect, u32 index, f32 from, f32 to, f32 dt);
    EffectParticle* add(Effect& effect, u32 emitter, Vec3 position, Vec3 velocity);
    void emit(Effect& effect, u32 emitter, const Mat4& at, Vec3 velocity, f32 age);
    void syncMeshes(Effect& effect);
    void clear(Effect& effect);

    UniquePtr<Gpu> m_gpu;
    Scene* m_scene = nullptr;
    Array<UniquePtr<Effect>> m_effects; // by the lower 16 bits of an id; null: free
    Array<u16> m_generations;
    Collide m_collide;
    Noise m_noise{7};
    f32 m_time = 0.0f;
    Vec3 m_origin{}; // shifted so far
    u64 m_seed = 1;
};

} // namespace nt::render
