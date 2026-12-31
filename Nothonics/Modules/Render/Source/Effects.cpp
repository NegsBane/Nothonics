#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Render/Effects.h>
#include <Nothonics/Render/Renderer.h>

#include "EffectParticles.additiveFragment.h"
#include "EffectParticles.alphaFragment.h"
#include "EffectParticles.flameFragment.h"
#include "EffectParticles.flameVertex.h"
#include "EffectParticles.quadVertex.h"
#include "EffectParticles.trailVertex.h"
#include "FeatureCommon.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {

struct EffectPush { // must match EffectPush in EffectParticles.slang
    f32 softness;
    u32 lit;
    u32 padding[2];
};

f32 pick(Pcg32& random, EffectRange range) { return random.nextFloat(range.low, range.high); }

Vec3 onSphere(Pcg32& random) {
    const f32 z = random.nextFloat(-1.0f, 1.0f), angle = random.nextFloat(0.0f, kTwoPi), r = sqrt(max(1.0f - z * z, 0.0f));
    return {cos(angle) * r, z, sin(angle) * r};
}

} // namespace

struct ParticleEffects::Gpu {
    GpuObjects objects;
    FrameGroups groups;
    BindGroupLayout* layout = nullptr;
    Pipeline* quads[2] = {}; // alpha, additive
    Pipeline* trails[2] = {};
    Pipeline* flames = nullptr;
    Sampler* sampler = nullptr;
    Array<rhi::Texture*> textures;
};

ParticleEffects::ParticleEffects() = default;
ParticleEffects::~ParticleEffects() { shutdown(); }

bool ParticleEffects::initialize(Renderer& renderer, Scene* scene) {
    shutdown();
    m_scene = scene;
    m_gpu = makeUnique<Gpu>();
    Gpu& g = *m_gpu;
    g.objects.device = renderer.device();
    const BindGroupLayoutEntry entries[] = {textureBinding(0), samplerBinding(1), textureBinding(2, TextureSampleType::UnfilterableFloat)};
    g.layout = g.objects.layout(entries, "Particle effects");
    BindGroupLayout* const groups[] = {renderer.frameLayout(), renderer.sceneLayout(), g.layout};
    PipelineLayout* const layout = g.objects.pipelineLayout(groups, sizeof(EffectPush), "Particle effects");
    const VertexAttribute quad[] = {{0, Format::RGBA32Float, __builtin_offsetof(Quad, positionSize)},
                                    {1, Format::RGBA32Float, __builtin_offsetof(Quad, axisRotation)},
                                    {2, Format::RGBA32Float, __builtin_offsetof(Quad, uvRect)},
                                    {3, Format::RGBA32Float, __builtin_offsetof(Quad, color)}};
    const VertexAttribute vertex[] = {{0, Format::RGB32Float, __builtin_offsetof(Vertex, position)},
                                      {1, Format::RG32Float, __builtin_offsetof(Vertex, uv)},
                                      {2, Format::RGBA32Float, __builtin_offsetof(Vertex, color)}};
    const VertexBufferLayout quadLayout{sizeof(Quad), true, quad}, vertexLayout{sizeof(Vertex), false, vertex};
    ShaderModule* const shaders[] = {g.objects.shader(kEffectParticles_quadVertex), g.objects.shader(kEffectParticles_trailVertex),
                                     g.objects.shader(kEffectParticles_alphaFragment), g.objects.shader(kEffectParticles_additiveFragment),
                                     g.objects.shader(kEffectParticles_flameVertex), g.objects.shader(kEffectParticles_flameFragment)};
    for (u32 additive = 0; additive < 2 && !g.objects.failed; ++additive) {
        const ColorTargetState targets[] = {{kHdrFormat, additive ? BlendState::additive() : BlendState::alpha()}, {kMotionFormat, noWrites()}};
        GraphicsPipelineDesc desc;
        desc.layout = layout;
        desc.vertex = shaders[0];
        desc.fragment = shaders[2 + additive];
        desc.vertexBuffers = {&quadLayout, 1};
        desc.colorTargets = targets;
        desc.depth = depthTest(kDepthFormat, false);
        desc.debugName = "Effect billboards";
        g.quads[additive] = g.objects.keep(createGraphicsPipeline(g.objects.device, desc));
        desc.vertex = shaders[1];
        desc.vertexBuffers = {&vertexLayout, 1};
        desc.debugName = "Effect trails";
        g.trails[additive] = g.objects.keep(createGraphicsPipeline(g.objects.device, desc));
    }
    if (!g.objects.failed) {
        const ColorTargetState targets[] = {{kHdrFormat, BlendState::premultiplied()}, {kMotionFormat, noWrites()}};
        GraphicsPipelineDesc desc;
        desc.layout = layout;
        desc.vertex = shaders[4];
        desc.fragment = shaders[5];
        desc.vertexBuffers = {&quadLayout, 1};
        desc.colorTargets = targets;
        desc.depth = depthTest(kDepthFormat, false);
        desc.debugName = "Effect flames";
        g.flames = g.objects.keep(createGraphicsPipeline(g.objects.device, desc));
    }
    SamplerDesc sampler;
    sampler.addressU = sampler.addressV = sampler.addressW = AddressMode::ClampToEdge;
    sampler.debugName = "Particle effects";
    g.sampler = createSampler(g.objects.device, sampler);
    Image dot;
    dot.width = dot.height = 64;
    dot.pixels.resize(64 * 64 * 4);
    for (u32 y = 0; y < 64; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            const f32 dx = (static_cast<f32>(x) - 31.5f) / 31.5f, dy = (static_cast<f32>(y) - 31.5f) / 31.5f;
            const f32 soft = saturate(1.0f - dx * dx - dy * dy);
            u8* p = dot.at(x, y);
            p[0] = p[1] = p[2] = 255;
            p[3] = static_cast<u8>(soft * soft * 255.0f + 0.5f);
        }
    }
    if (g.objects.failed || !g.sampler || addTexture(dot) != kSoftDot) {
        NT_LOG_ERROR("Render", "Particle effects: GPU objects could not be created");
        shutdown();
        return false;
    }
    return true;
}

void ParticleEffects::shutdown() {
    for (UniquePtr<Effect>& effect : m_effects) {
        if (effect) clear(*effect);
    }
    m_effects.clear();
    m_generations.clear();
    m_scene = nullptr;
    if (!m_gpu) return;
    m_gpu->groups.destroy(m_gpu->objects.device);
    for (rhi::Texture* texture : m_gpu->textures) destroyTexture(m_gpu->objects.device, texture);
    if (m_gpu->sampler) destroySampler(m_gpu->objects.device, m_gpu->sampler);
    m_gpu->objects.destroy();
    m_gpu.reset();
}

EffectTexture ParticleEffects::addTexture(const Image& image) {
    if (!m_gpu || image.width == 0 || image.height == 0) return kSoftDot;
    Image level = image;
    asset::convertImage(level, 4);
    TextureDesc desc;
    desc.format = Format::RGBA8Srgb;
    desc.width = image.width;
    desc.height = image.height;
    desc.mipLevels = fullMipCount(image.width, image.height);
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    desc.debugName = "Particle texture";
    rhi::Texture* const texture = createTexture(m_gpu->objects.device, desc);
    if (!texture) return m_gpu->textures.empty() ? kInvalidId : kSoftDot;
    for (u32 mip = 0; mip < desc.mipLevels; ++mip) {
        uploadTexture(m_gpu->objects.device, texture, mip, 0, 1, level.pixels.data());
        if (mip + 1 == desc.mipLevels) break;
        Image next;
        asset::halveImage(level, true, next);
        level = static_cast<Image&&>(next);
    }
    for (u32 i = 0; i < m_gpu->textures.size(); ++i) { // the place of one that was removed
        if (!m_gpu->textures[i]) return m_gpu->textures[i] = texture, i;
    }
    m_gpu->textures.push(texture);
    return m_gpu->textures.size() - 1;
}

void ParticleEffects::removeTexture(EffectTexture texture) {
    if (!m_gpu || texture == kSoftDot || texture >= m_gpu->textures.size()) return;
    destroyTexture(m_gpu->objects.device, m_gpu->textures[texture]);
    m_gpu->textures[texture] = nullptr;
}

// --- Effects --------------------------------------------------------------------------------------------

const ParticleEffects::Effect* ParticleEffects::find(EffectId id) const {
    const u32 slot = id & 0xFFFF;
    return id != kInvalidEffect && slot < m_effects.size() && m_effects[slot] && m_generations[slot] == id >> 16 ? m_effects[slot].get() : nullptr;
}

EffectId ParticleEffects::play(const EffectDesc& desc, const Mat4& transform, u64 seed) {
    u32 slot = 0;
    while (slot < m_effects.size() && m_effects[slot]) ++slot;
    if (slot >= 0xFFFF) return kInvalidEffect;
    if (slot == m_effects.size()) {
        m_effects.emplace();
        m_generations.push(0);
    }
    m_effects[slot] = makeUnique<Effect>();
    Effect& effect = *m_effects[slot];
    effect.desc = desc;
    effect.transform = transform;
    effect.before = transform.columns[3].xyz();
    effect.random = Pcg32(seed ? seed : ++m_seed * 0x9E3779B97F4A7C15ull);
    effect.emitters.resize(desc.emitters.size());
    for (const EffectEmitter& e : desc.emitters) {
        f32 last = e.rate > 0.0f ? e.duration : 0.0f;
        for (const EffectBurst& burst : e.bursts) last = max(last, burst.time);
        effect.total = max(effect.total, e.delay + last);
    }
    return static_cast<u32>(m_generations[slot]) << 16 | slot;
}

void ParticleEffects::move(EffectId id, const Mat4& transform) {
    if (Effect* effect = find(id)) effect->transform = transform;
}

void ParticleEffects::stop(EffectId id) {
    if (Effect* effect = find(id)) effect->stopped = true;
}

void ParticleEffects::remove(EffectId id) {
    Effect* effect = find(id);
    if (!effect) return;
    clear(*effect);
    m_effects[id & 0xFFFF].reset();
    ++m_generations[id & 0xFFFF];
}

void ParticleEffects::forgetMesh(MeshId mesh) {
    for (UniquePtr<Effect>& effect : m_effects) {
        if (!effect || mesh == kInvalidMesh) continue;
        for (u32 i = 0; i < effect->emitters.size(); ++i) {
            EffectEmitter& e = effect->desc.emitters[i];
            if (e.draw != EffectDraw::Meshes || e.mesh != mesh) continue;
            e.mesh = kInvalidMesh;
            for (EffectParticle& p : effect->emitters[i].particles) {
                if (p.instance != kInvalidId && m_scene) m_scene->removeInstance(p.instance);
                p.instance = kInvalidId;
            }
        }
    }
}

void ParticleEffects::clear(Effect& effect) {
    for (Emitter& emitter : effect.emitters) {
        for (EffectParticle& p : emitter.particles) {
            if (p.instance != kInvalidId && m_scene) m_scene->removeInstance(p.instance);
        }
        emitter.particles.clear();
    }
}

u32 ParticleEffects::effectCount() const {
    u32 count = 0;
    for (const UniquePtr<Effect>& effect : m_effects) count += effect ? 1 : 0;
    return count;
}

u32 ParticleEffects::particleCount() const {
    u32 count = 0;
    for (const UniquePtr<Effect>& effect : m_effects) {
        if (!effect) continue;
        for (const Emitter& emitter : effect->emitters) count += emitter.particles.size();
    }
    return count;
}

Span<EffectParticle> ParticleEffects::particles(EffectId id, u32 emitter) {
    Effect* effect = find(id);
    return effect && emitter < effect->emitters.size() ? effect->emitters[emitter].particles.span() : Span<EffectParticle>();
}

EffectParticle* ParticleEffects::spawn(EffectId id, u32 emitter, Vec3 position, Vec3 velocity) {
    Effect* effect = find(id);
    return effect && emitter < effect->emitters.size() ? add(*effect, emitter, position, velocity) : nullptr;
}

// --- Simulation -----------------------------------------------------------------------------------------

EffectParticle* ParticleEffects::add(Effect& effect, u32 index, Vec3 position, Vec3 velocity) {
    const EffectEmitter& e = effect.desc.emitters[index];
    Emitter& emitter = effect.emitters[index];
    if (emitter.particles.size() >= e.capacity) return nullptr;
    EffectParticle p;
    p.position = position;
    p.velocity = velocity;
    p.lifetime = max(pick(effect.random, e.lifetime), 1e-3f);
    p.scale = pick(effect.random, e.scale);
    p.rotation = pick(effect.random, e.rotation);
    p.spin = pick(effect.random, e.spin);
    p.seed = effect.random.nextU32();
    if (e.draw == EffectDraw::Trails) {
        if (emitter.freeTrails.empty()) {
            p.trail = emitter.trails.size();
            emitter.trails.emplace();
        } else {
            p.trail = emitter.freeTrails.back();
            emitter.freeTrails.pop();
        }
        emitter.trails[p.trail].first = emitter.trails[p.trail].count = 0;
    }
    return &emitter.particles.push(p);
}

// One particle by the emitter's shape. `age`: how long ago in this frame.
void ParticleEffects::emit(Effect& effect, u32 index, const Mat4& at, Vec3 velocity, f32 age) {
    const EffectEmitter& e = effect.desc.emitters[index];
    Pcg32& random = effect.random;
    Vec3 from{}, direction{0, 1, 0};
    const f32 angle = random.nextFloat(0.0f, kTwoPi);
    if (e.shape == EffectShape::Sphere) {
        direction = onSphere(random);
        from = direction * (e.extent.x * pow(random.nextFloat(), 1.0f / 3.0f));
    } else if (e.shape == EffectShape::Ring) {
        direction = {cos(angle), 0.0f, sin(angle)};
        from = direction * e.extent.x;
    } else {
        const f32 cosine = random.nextFloat(cos(e.spread), 1.0f), sine = sqrt(max(1.0f - cosine * cosine, 0.0f));
        direction = {cos(angle) * sine, cosine, sin(angle) * sine};
        const f32 around = random.nextFloat(0.0f, kTwoPi), r = e.extent.x * sqrt(random.nextFloat());
        from = {cos(around) * r, 0.0f, sin(around) * r};
        if (e.shape == EffectShape::Box) {
            for (u32 c = 0; c < 3; ++c) (&from.x)[c] = random.nextFloat(-1.0f, 1.0f) * (&e.extent.x)[c];
        }
    }
    from += e.offset;
    const f32 speed = pick(random, e.speed);
    // Particles of an attached emitter live in the space of the effect.
    const Vec3 position = e.attached ? from : at.transformPoint(from);
    const Vec3 own = e.attached ? direction * speed : normalize(at.transformVector(direction)) * speed;
    EffectParticle* p = add(effect, index, position, own + velocity);
    if (!p) return;
    p->position += p->velocity * age;
    if (!e.attached) p->position -= effect.moved * age; // it was born where the effect was then: no clumps behind what flies
    p->age = age;
    for (const SubEmitter& sub : e.sub) {
        if (sub.when == SubEmitter::When::Birth) {
            for (u32 i = 0; i < sub.count; ++i) effect.spawns.push(Spawn{sub.emitter, p->position, p->velocity * sub.inherit, true});
        }
    }
}

void ParticleEffects::simulateEmitter(Effect& effect, u32 index, f32 from, f32 to, f32 dt) {
    const EffectEmitter& e = effect.desc.emitters[index];
    Emitter& emitter = effect.emitters[index];
    const auto start = [&](const EffectParticle& p, SubEmitter::When when) {
        const Vec3 position = e.attached ? effect.transform.transformPoint(p.position) : p.position;
        const Vec3 velocity = e.attached ? effect.transform.transformVector(p.velocity) : p.velocity;
        for (const SubEmitter& sub : e.sub) {
            for (u32 i = 0; sub.when == when && i < sub.count; ++i) effect.spawns.push(Spawn{sub.emitter, position, velocity * sub.inherit, true});
        }
    };
    const f32 ground = e.ground - m_origin.y;
    const f32 linger = e.draw == EffectDraw::Trails ? e.trailTime : 0.0f; // until the trail is gone
    for (u32 i = 0; i < emitter.particles.size();) {
        EffectParticle& p = emitter.particles[i];
        const bool lived = p.age < p.lifetime;
        if (lived) {
            const f32 life = p.age / p.lifetime;
            Vec3 acceleration = e.gravity;
            if (e.turbulence > 0.0f) {
                const Vec3 q = (p.position + m_origin) / max(e.turbulenceScale, 1e-3f) + Vec3{0, m_time * 0.5f, 0};
                acceleration += Vec3{m_noise.simplex(q), m_noise.simplex(q + Vec3{31.4f, 0, 0}), m_noise.simplex(q + Vec3{0, 0, 47.2f})} * e.turbulence;
            }
            p.velocity += acceleration * dt;
            p.velocity *= exp(-e.drag.at(life) * dt);
            Vec3 next = p.position + p.velocity * dt;
            bool hit = false;
            EffectHit at;
            if (e.collision == EffectCollision::Ground) {
                hit = next.y < ground && p.velocity.y < 0.0f;
                if (hit) {
                    const f32 part = p.position.y > ground ? (p.position.y - ground) / (p.position.y - next.y) : 0.0f;
                    at.position = lerp(p.position, next, part);
                    at.position.y = ground;
                }
            } else if (e.collision == EffectCollision::World && m_collide && lengthSquared(next - p.position) > 1e-10f) {
                hit = m_collide(p.position, next, at) && dot(at.normal, p.velocity) < 0.0f;
            }
            if (hit) {
                const f32 into = dot(p.velocity, at.normal);
                const Vec3 along = p.velocity - at.normal * into;
                p.velocity = along * (1.0f - e.friction) - at.normal * (into * e.bounce);
                p.spin *= 1.0f - e.friction;
                p.position = next = at.position + at.normal * 1e-3f;
                start(p, SubEmitter::When::Hit); // with the velocity it bounces off with
                if (e.dieOnHit) p.age = p.lifetime;
            }
            p.position = next;
            p.rotation += p.spin * dt;
        }
        p.age += dt;
        if (lived && p.age >= p.lifetime) start(p, SubEmitter::When::Death);
        if (e.draw == EffectDraw::Trails) {
            Trail& trail = emitter.trails[p.trail];
            while (trail.count > 0 && m_time - trail.points[trail.first].time > e.trailTime) trail.first = (trail.first + 1) % kTrailPoints, --trail.count;
            const f32 last = trail.count > 0 ? trail.points[(trail.first + trail.count - 1) % kTrailPoints].time : -1e9f;
            if (lived && m_time - last >= e.trailTime / static_cast<f32>(kTrailPoints - 2)) {
                if (trail.count == kTrailPoints) trail.first = (trail.first + 1) % kTrailPoints, --trail.count;
                trail.points[(trail.first + trail.count++) % kTrailPoints] = TrailPoint{p.position, m_time};
            }
        }
        if (p.age >= p.lifetime + linger) {
            if (e.draw == EffectDraw::Trails) emitter.freeTrails.push(p.trail);
            if (p.instance != kInvalidId) effect.spawns.push(Spawn{kInvalidId, Vec3{__builtin_bit_cast(f32, p.instance), 0, 0}, {}, false}); // removed later, on the main thread
            emitter.particles.removeAtSwap(i);
        } else {
            ++i;
        }
    }
    if (effect.stopped) return;
    // New ones, spread over the frame.
    from -= e.delay;
    to -= e.delay;
    if (to <= 0.0f) return;
    const f32 begin = max(from, 0.0f), end = min(to, e.duration);
    if (e.rate > 0.0f && end > begin) {
        const f32 before = emitter.due;
        emitter.due += (end - begin) * e.rate;
        const u32 count = static_cast<u32>(emitter.due);
        for (u32 i = 0; i < count; ++i) emit(effect, index, effect.transform, {}, min(to - begin - (static_cast<f32>(i + 1) - before) / e.rate, dt));
        emitter.due -= static_cast<f32>(count);
    }
    while (emitter.nextBurst < e.bursts.size() && e.bursts[emitter.nextBurst].time <= to) {
        for (u32 i = 0; i < e.bursts[emitter.nextBurst].count; ++i) emit(effect, index, effect.transform, {}, 0.0f);
        ++emitter.nextBurst;
    }
}

void ParticleEffects::simulate(Effect& effect, f32 dt) {
    if (dt > 0.0f) {
        const Vec3 now = effect.transform.columns[3].xyz(), moved = (now - effect.before) / dt;
        // Faster than anybody carries a fire: it has been put somewhere else
        effect.velocity = lengthSquared(moved) > 30.0f * 30.0f ? Vec3{} : lerp(moved, effect.velocity, exp(-7.0f * dt));
        effect.moved = lengthSquared(moved) > 120.0f * 120.0f ? Vec3{} : moved;
        effect.before = now;
    }
    f32 from = effect.time;
    effect.time += dt;
    for (u32 i = 0; i < effect.emitters.size(); ++i) simulateEmitter(effect, i, from, effect.time, dt);
    // Those that others started: they can start more.
    for (u32 i = 0; i < effect.spawns.size() && i < 65536; ++i) {
        const Spawn spawn = effect.spawns[i];
        if (spawn.emitter < effect.emitters.size()) {
            Mat4 at = Mat4::identity();
            const bool attached = effect.desc.emitters[spawn.emitter].attached;
            at.columns[3] = Vec4{spawn.position, 1.0f};
            emit(effect, spawn.emitter, at, spawn.velocity, 0.0f);
            if (attached && !effect.emitters[spawn.emitter].particles.empty()) {
                EffectParticle& p = effect.emitters[spawn.emitter].particles.back();
                p.position += affineInverse(effect.transform).transformPoint(spawn.position);
            }
        }
    }
    if (effect.desc.loops && !effect.stopped && effect.time >= max(effect.total, 1e-3f)) {
        effect.time = 0.0f;
        for (Emitter& emitter : effect.emitters) emitter.nextBurst = 0;
    }
}

// Mesh particles are instances of the scene.
void ParticleEffects::syncMeshes(Effect& effect) {
    for (const Spawn& spawn : effect.spawns) {
        if (spawn.emitter == kInvalidId && m_scene) m_scene->removeInstance(__builtin_bit_cast(u32, spawn.position.x));
    }
    effect.spawns.clear();
    if (!m_scene) return;
    for (u32 i = 0; i < effect.emitters.size(); ++i) {
        const EffectEmitter& e = effect.desc.emitters[i];
        if (e.draw != EffectDraw::Meshes || e.mesh == kInvalidMesh) continue;
        for (EffectParticle& p : effect.emitters[i].particles) {
            // Around an axis of its own.
            const Vec3 axis = normalize(Vec3{static_cast<f32>(p.seed & 255) - 127.5f, static_cast<f32>(p.seed >> 8 & 255) - 127.5f, static_cast<f32>(p.seed >> 16 & 255) - 127.5f});
            const f32 scale = max(e.size.at(saturate(p.age / p.lifetime)) * p.scale, 1e-4f);
            Mat4 transform = Transform{p.position, Quat::fromAxisAngle(axis, p.rotation), Vec3{scale, scale, scale}}.toMat4();
            if (e.attached) transform = effect.transform * transform;
            if (p.instance == kInvalidId) p.instance = m_scene->addInstance(e.mesh, e.material, transform, e.castShadows);
            else m_scene->setTransform(p.instance, transform);
        }
    }
}

void ParticleEffects::shiftOrigin(Vec3 offset) {
    m_origin += offset;
    for (UniquePtr<Effect>& effect : m_effects) {
        if (!effect) continue;
        effect->transform.columns[3] -= Vec4{offset, 0.0f};
        effect->before -= offset;
        for (u32 i = 0; i < effect->emitters.size(); ++i) {
            if (effect->desc.emitters[i].attached) continue;
            for (EffectParticle& p : effect->emitters[i].particles) p.position -= offset;
            for (Trail& trail : effect->emitters[i].trails) {
                for (TrailPoint& point : trail.points) point.position -= offset;
            }
        }
    }
}

void ParticleEffects::update(f32 deltaSeconds) {
    const f32 dt = clamp(deltaSeconds, 0.0f, 0.1f);
    m_time += dt;
    jobs::parallelFor(m_effects.size(), 1, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            if (m_effects[i]) simulate(*m_effects[i], dt);
        }
    }, jobs::Priority::Normal, "particle effects");
    for (u32 i = 0; i < m_effects.size(); ++i) {
        if (!m_effects[i]) continue;
        Effect& effect = *m_effects[i];
        syncMeshes(effect);
        bool over = effect.stopped || (!effect.desc.loops && effect.time >= effect.total);
        for (const Emitter& emitter : effect.emitters) over = over && emitter.particles.empty();
        if (over) remove(static_cast<u32>(m_generations[i]) << 16 | i);
    }
}

// --- Drawing --------------------------------------------------------------------------------------------

void ParticleEffects::transparent(FeatureContext& context) {
    if (!m_gpu || !context.sceneDepth) return;
    struct Batch {
        const Effect* effect;
        u32 emitter;
        f32 distance;
        u32 first, count;
    };
    Array<Batch> batches;
    const Vec3 eye = context.view->position;
    u32 quadCount = 0, vertexCount = 0;
    for (const UniquePtr<Effect>& effect : m_effects) {
        if (!effect) continue;
        const f32 distance = lengthSquared(effect->transform.columns[3].xyz() - eye);
        for (u32 i = 0; i < effect->emitters.size(); ++i) {
            const EffectDraw draw = effect->desc.emitters[i].draw;
            const Emitter& emitter = effect->emitters[i];
            if (emitter.particles.empty() || draw == EffectDraw::Meshes || draw == EffectDraw::None) continue;
            Batch batch{effect.get(), i, distance, draw == EffectDraw::Trails ? vertexCount : quadCount, emitter.particles.size()};
            if (draw == EffectDraw::Trails) {
                batch.count = 0;
                for (const EffectParticle& p : emitter.particles) batch.count += emitter.trails[p.trail].count * 6; // the particle itself is the last point
                vertexCount += batch.count;
            } else {
                quadCount += batch.count;
            }
            batches.push(batch);
        }
    }
    if (batches.empty()) return;
    // Far effects first; the emitters of one in their order.
    sort(batches.span(), [](const Batch& a, const Batch& b) { return a.distance != b.distance ? a.distance > b.distance : a.effect != b.effect ? a.effect < b.effect : a.emitter < b.emitter; });
    Device* const device = m_gpu->objects.device;
    const TransientAllocation quads = quadCount ? allocateTransient(device, static_cast<u64>(quadCount) * sizeof(Quad), 16) : TransientAllocation{};
    const TransientAllocation vertices = vertexCount ? allocateTransient(device, static_cast<u64>(vertexCount) * sizeof(Vertex), 16) : TransientAllocation{};
    if ((quadCount && !quads.cpu) || (vertexCount && !vertices.cpu)) return;

    CommandList* const cmd = context.commands;
    cmdBeginMarker(cmd, "Particle effects");
    Pipeline* bound = nullptr;
    Array<u32> order;
    Array<f32> depths;
    for (const Batch& batch : batches) {
        const EffectEmitter& e = batch.effect->desc.emitters[batch.emitter];
        const Emitter& emitter = batch.effect->emitters[batch.emitter];
        const auto colorOf = [&](const EffectParticle& p, f32 life) {
            LinearColor c = e.color.at(life);
            const f32 glow = e.lit ? 1.0f : e.intensity;
            return LinearColor{c.r * p.tint.r * glow, c.g * p.tint.g * glow, c.b * p.tint.b * glow, c.a * p.tint.a};
        };
        // Pixel art: nothing is thinner than a square, or it would be a line of dots
        const bool squares = context.constants->flags & gpu::kFramePixelArt;
        const auto squareAt = [&](Vec3 p) {
            const Mat4& projection = context.constants->projection;
            const f32 away = context.constants->lod.y != 0.0f ? max(-context.constants->view.transformPoint(p).z, 1e-3f) : 1.0f;
            return 2.0f / (abs(projection(1, 1)) * context.constants->viewport.y) * away;
        };
        const auto place = [&](Vec3 p) { return e.attached ? batch.effect->transform.transformPoint(p) : p; };
        const auto flameOf = [&](const EffectParticle& p, f32 life) {
            const f32 high = max(e.size.at(life) * p.scale, 1e-3f), rises = sqrt(9.81f * high), wild = saturate(e.flameWildness);
            // What has risen is where the fire has been.
            Vec3 lean = e.attached ? batch.effect->velocity * (-0.9f * high / rises) : Vec3{};
            if (const f32 far = length(lean); far > high) lean *= high / far;
            // Out of a bowl that has been tipped over comes a narrower one.
            const f32 level = e.attached ? abs(normalize(batch.effect->transform.transformVector({0, 1, 0})).y) : 1.0f;
            const f32 time = p.age * rises / high * (0.2f + 0.4f * wild);
            return Quad{Vec4{place(p.position), high}, Vec4{lean, static_cast<f32>(p.seed & 1023)}, Vec4{time, e.flameWidth * lerp(0.6f, 1.0f, level), wild, e.additive ? 0.0f : 1.0f}, colorOf(p, life)};
        };
        if (e.draw == EffectDraw::Trails) {
            Vertex* out = static_cast<Vertex*>(vertices.cpu) + batch.first;
            for (const EffectParticle& p : emitter.particles) {
                const Trail& trail = emitter.trails[p.trail];
                const f32 life = saturate(p.age / p.lifetime), width = e.size.at(life) * p.scale;
                const LinearColor color = colorOf(p, life);
                const auto pointAt = [&](u32 i) { return place(i < trail.count ? trail.points[(trail.first + i) % kTrailPoints].position : p.position); };
                const auto ageAt = [&](u32 i) { return i < trail.count ? saturate((m_time - trail.points[(trail.first + i) % kTrailPoints].time) / e.trailTime) : max(p.age - p.lifetime, 0.0f) / e.trailTime; };
                Vertex previous[2];
                for (u32 i = 0; i <= trail.count; ++i) {
                    const Vec3 here = pointAt(i), along = pointAt(min(i + 1, trail.count)) - pointAt(i > 0 ? i - 1 : 0);
                    const Vec3 across = cross(along, here - eye);
                    const f32 age = saturate(ageAt(i)), size = length(across);
                    const f32 least = squares ? squareAt(here) * 1.05f : 0.0f;
                    const bool thin = width * (1.0f - age) < least * 1.5f;
                    const Vec3 side = size > 1e-9f ? across * ((thin ? least : width * (1.0f - age)) * 0.5f / size) : Vec3{};
                    LinearColor faded = color;
                    faded.a *= 1.0f - age;
                    Vertex now[2] = {{here - side, {1.0f - age, 0.0f}, faded}, {here + side, {1.0f - age, 1.0f}, faded}};
                    if (thin) now[0].uv = now[1].uv = Vec2{0.25f + 0.5f * (1.0f - age), 0.5f};
                    if (i > 0) {
                        *out++ = previous[0], *out++ = previous[1], *out++ = now[1];
                        *out++ = previous[0], *out++ = now[1], *out++ = now[0];
                    }
                    previous[0] = now[0], previous[1] = now[1];
                }
            }
        } else {
            order.resize(batch.count);
            depths.resize(batch.count);
            for (u32 i = 0; i < batch.count; ++i) {
                order[i] = i;
                depths[i] = lengthSquared(place(emitter.particles[i].position) - eye);
            }
            if (!e.additive) sort(order.span(), [&](u32 a, u32 b) { return depths[a] != depths[b] ? depths[a] > depths[b] : a < b; });
            Quad* out = static_cast<Quad*>(quads.cpu) + batch.first;
            const u32 pictures = max(e.columns * e.rows, 1u);
            for (u32 i = 0; i < batch.count; ++i) {
                const EffectParticle& p = emitter.particles[order[i]];
                const f32 life = saturate(p.age / p.lifetime);
                const u32 picture = min(static_cast<u32>(life * static_cast<f32>(pictures)), pictures - 1);
                const f32 u = static_cast<f32>(picture % e.columns) / static_cast<f32>(e.columns), v = static_cast<f32>(picture / e.columns) / static_cast<f32>(e.rows);
                const Vec3 velocity = e.attached ? batch.effect->transform.transformVector(p.velocity) : p.velocity;
                Quad& quad = out[i];
                if (e.draw == EffectDraw::Flames) {
                    quad = flameOf(p, life);
                    continue;
                }
                quad.positionSize = Vec4{place(p.position), e.size.at(life) * p.scale};
                quad.axisRotation = e.draw == EffectDraw::Streaks ? Vec4{velocity * (e.stretch * 0.5f), 0.0f} : Vec4{0, 0, 0, p.rotation};
                quad.uvRect = Vec4{u, v, u + 1.0f / static_cast<f32>(e.columns), v + 1.0f / static_cast<f32>(e.rows)};
                quad.color = colorOf(p, life);
            }
        }
        if (batch.count == 0) continue;
        const bool isTrail = e.draw == EffectDraw::Trails;
        Pipeline* const pipeline = e.draw == EffectDraw::Flames ? m_gpu->flames : (isTrail ? m_gpu->trails : m_gpu->quads)[e.additive ? 1 : 0];
        if (pipeline != bound) {
            cmdBindPipeline(cmd, pipeline);
            cmdBindGroup(cmd, 0, context.frameGroup);
            cmdBindGroup(cmd, 1, context.sceneGroup);
            bound = pipeline;
        }
        rhi::Texture* const texture = m_gpu->textures[e.texture < m_gpu->textures.size() && m_gpu->textures[e.texture] ? e.texture : kSoftDot];
        const BindGroupEntry entries[] = {textureEntry(0, textureView(texture)), samplerEntry(1, m_gpu->sampler), textureEntry(2, context.sceneDepth)};
        cmdBindGroup(cmd, 2, m_gpu->groups.make(device, context.frameIndex, m_gpu->layout, entries, "Particle effect"));
        cmdPushConstants(cmd, EffectPush{e.softness, e.lit ? 1u : 0u, {}});
        const TransientAllocation& data = isTrail ? vertices : quads;
        cmdBindVertexBuffer(cmd, 0, data.buffer, data.offset);
        if (isTrail) cmdDraw(cmd, batch.count, 1, batch.first, 0);
        else cmdDraw(cmd, 6, batch.count, 0, batch.first);
    }
    cmdEndMarker(cmd);
}

} // namespace nt::render
