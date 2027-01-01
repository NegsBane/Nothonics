#include "RenderSync.h"

#include "Editing.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

using namespace render;
using ecs::QueryDesc;

namespace {

CVar<String> gStyle("render.style", "", "The art style of everything, whatever the game has set: Realistic, Anime or PixelArt. Empty: the game's");

Transform placed(const WorldTransform& world) { return Transform::fromMat4(world.matrix.toMat4()); }

LightDesc lightOf(const LightSource& source, const WorldTransform& world) {
    LightDesc desc = source.light;
    const Transform at = placed(world);
    desc.position = at.translation;
    desc.direction = at.rotation.rotate({0, 0, -1});
    return desc;
}

DecalDesc decalOf(const DecalProjector& projector, const WorldTransform& world) {
    DecalDesc desc = projector.decal;
    desc.transform = world.matrix.toMat4();
    return desc;
}

ParticleEmitterDesc emitterOf(const ParticleEmitter& emitter, const WorldTransform& world) {
    ParticleEmitterDesc desc = emitter.emitter;
    desc.position = world.matrix.transformPoint(desc.position);
    desc.direction = placed(world).rotation.rotate(desc.direction);
    return desc;
}

void beginPass(rhi::CommandList* commands, const rhi::ColorAttachment& color, const char* name) {
    rhi::RenderingDesc desc;
    desc.colors = {&color, 1};
    desc.debugName = name;
    rhi::cmdBeginRendering(commands, desc);
}

} // namespace

RenderSync::RenderSync(ecs::World& world, const Systems& systems, const AnimationSync& animations)
    : m_world(world), m_systems(systems), m_animations(animations) {
    m_allMeshes = world.query(QueryDesc().read<MeshRenderer>().read<WorldTransform>());
    m_changedMeshes = world.query(QueryDesc().changed<MeshRenderer>().read<WorldTransform>());
    m_movedMeshes = world.query(QueryDesc().changed<WorldTransform>().read<MeshRenderer>());
    m_allSkinned = world.query(QueryDesc().read<SkinnedMeshRenderer>().read<WorldTransform>());
    m_changedSkinned = world.query(QueryDesc().changed<SkinnedMeshRenderer>().read<WorldTransform>());
    m_allLights = world.query(QueryDesc().read<LightSource>().read<WorldTransform>());
    m_changedLights = world.query(QueryDesc().changed<LightSource>().read<WorldTransform>());
    m_movedLights = world.query(QueryDesc().changed<WorldTransform>().read<LightSource>());
    m_suns = world.query(QueryDesc().read<SunLight>().read<WorldTransform>());
    m_allDecals = world.query(QueryDesc().read<DecalProjector>().read<WorldTransform>());
    m_changedDecals = world.query(QueryDesc().changed<DecalProjector>().read<WorldTransform>());
    m_movedDecals = world.query(QueryDesc().changed<WorldTransform>().read<DecalProjector>());
    m_allEmitters = world.query(QueryDesc().read<ParticleEmitter>().read<WorldTransform>());
    m_changedEmitters = world.query(QueryDesc().changed<ParticleEmitter>().read<WorldTransform>());
    m_movedEmitters = world.query(QueryDesc().changed<WorldTransform>().read<ParticleEmitter>());
    m_allEffects = world.query(QueryDesc().read<EffectPlayer>().read<WorldTransform>());
    m_allProbes = world.query(QueryDesc().read<ReflectionProbe>().read<WorldTransform>());
    m_allCameras = world.query(QueryDesc().read<CameraView>().read<WorldTransform>());
    m_sprites = world.query(QueryDesc().read<SpriteRenderer>().read<WorldTransform>());
    m_tiles = world.query(QueryDesc().read<TileMapRenderer>().read<WorldTransform>());
    m_lights2D = world.query(QueryDesc().read<LightSource2D>().read<WorldTransform>());
    m_casters2D = world.query(QueryDesc().read<LightBlocker2D>().read<WorldTransform>());
    m_cameras2D = world.query(QueryDesc().read<Camera2DView>().read<WorldTransform>());
}

RenderSync::~RenderSync() {
    for (const MeshRecord& record : m_meshes.records()) {
        if (record.instance != kInvalidId) m_systems.scene.removeInstance(record.instance);
    }
    for (const SkinnedRecord& record : m_skinned.records()) {
        if (record.deformable != kInvalidDeformable) m_systems.skinning.remove(record.deformable);
    }
    for (const LightRecord& record : m_lights.records()) m_systems.scene.removeLight(record.light);
    for (const DecalRecord& record : m_decals.records()) m_systems.scene.removeDecal(record.decal);
    for (const EmitterRecord& record : m_emitters.records()) {
        if (record.emitter != kInvalidEmitter) m_systems.particles.removeEmitter(record.emitter);
    }
    for (const EffectRecord& record : m_effects.records()) m_systems.effects.remove(record.effect);
    for (const CameraRecord& record : m_cameras.records()) {
        if (record.view != kMainView) m_systems.renderer.destroyView(record.view);
    }
    m_systems.scene.reflectionProbes.clear();
}

InstanceId RenderSync::instanceOf(Entity entity) const {
    if (const MeshRecord* record = m_meshes.find(entity)) return record->instance;
    const SkinnedRecord* record = m_skinned.find(entity);
    return record && record->deformable != kInvalidDeformable ? m_systems.skinning.instance(record->deformable) : kInvalidId;
}

ViewId RenderSync::viewOf(Entity camera) const {
    const CameraRecord* record = m_cameras.find(camera);
    return record ? record->view : kInvalidId;
}

// --- Meshes -----------------------------------------------------------------------------------------------------

void RenderSync::updateMeshes() {
    Scene& scene = m_systems.scene;
    m_changedMeshes.each<const MeshRenderer, const WorldTransform>([&](Entity entity, const MeshRenderer& mesh, const WorldTransform& world) {
        MeshRecord& record = m_meshes.at(entity);
        const bool drawn = mesh.visible && mesh.mesh != kInvalidMesh && !mesh.materials.empty();
        if (record.instance != kInvalidId && (!drawn || record.mesh != mesh.mesh || record.castShadows != mesh.castShadows)) {
            scene.removeInstance(record.instance);
            record.instance = kInvalidId;
        }
        if (!drawn) return;
        if (record.instance == kInvalidId) {
            record.instance = scene.addInstance(mesh.mesh, mesh.materials.span(), world.matrix.toMat4(), mesh.castShadows);
            record.mesh = mesh.mesh;
            record.castShadows = mesh.castShadows;
            if (record.instance == kInvalidId) return; // the scene is full, and says so
            if (mesh.figure) scene.setFigure(record.instance);
            if (mesh.yields) scene.setYields(record.instance);
        } else {
            scene.setInstanceMaterials(record.instance, mesh.materials.span());
        }
        scene.setInstanceLayers(record.instance, mesh.layers);
        scene.setGhostly(record.instance, mesh.clear, mesh.spirit);
    });
    m_meshes.sweep<MeshRenderer, WorldTransform>(m_world, m_allMeshes, [&](MeshRecord& record) {
        if (record.instance != kInvalidId) scene.removeInstance(record.instance);
    });
    m_movedMeshes.each<const WorldTransform>([&](Entity entity, const WorldTransform& world) {
        const MeshRecord* record = m_meshes.find(entity);
        if (record && record->instance != kInvalidId) scene.setTransform(record->instance, world.matrix.toMat4());
    });
}

void RenderSync::updateSkinned() {
    SkinningSystem& skinning = m_systems.skinning;
    m_changedSkinned.each<const SkinnedMeshRenderer, const WorldTransform>(
        [&](Entity entity, const SkinnedMeshRenderer& mesh, const WorldTransform& world) {
            SkinnedRecord& record = m_skinned.at(entity);
            const bool drawn = mesh.visible && mesh.mesh && !mesh.materials.empty();
            const bool same = record.mesh == mesh.mesh && record.castShadows == mesh.castShadows && record.boundsScale == mesh.boundsScale && record.revision == mesh.revision;
            if (record.deformable != kInvalidDeformable && (!drawn || !same)) {
                skinning.remove(record.deformable);
                record.deformable = kInvalidDeformable;
            }
            if (!drawn) return;
            if (record.deformable == kInvalidDeformable) {
                const Span<const geometry::MorphShape> morphs = mesh.morphs ? mesh.morphs->shapes.span() : Span<const geometry::MorphShape>();
                record.deformable = skinning.add(*mesh.mesh, morphs, mesh.materials.span(), world.matrix.toMat4(), mesh.boundsScale, {}, mesh.castShadows);
                record.mesh = mesh.mesh;
                record.castShadows = mesh.castShadows;
                record.boundsScale = mesh.boundsScale;
                record.revision = mesh.revision;
                if (record.deformable == kInvalidDeformable) return;
            } else {
                m_systems.scene.setInstanceMaterials(skinning.instance(record.deformable), mesh.materials.span());
            }
            m_systems.scene.setInstanceLayers(skinning.instance(record.deformable), mesh.layers);
            m_systems.scene.setGhostly(skinning.instance(record.deformable), mesh.clear, mesh.spirit);
        });
    m_skinned.sweep<SkinnedMeshRenderer, WorldTransform>(m_world, m_allSkinned, [&](SkinnedRecord& record) {
        if (record.deformable != kInvalidDeformable) skinning.remove(record.deformable);
    });
    for (const SkinnedRecord& record : m_skinned.records()) {
        if (record.deformable == kInvalidDeformable) continue;
        const SkinnedMeshRenderer& mesh = *m_world.get<SkinnedMeshRenderer>(record.entity);
        const Entity animated = mesh.animated.isNull() ? record.entity : mesh.animated;
        const WorldTransform* at = m_world.get<WorldTransform>(animated);
        const InstanceId instance = skinning.instance(record.deformable);
        if (at) {
            const Mat4 transform = at->matrix.toMat4();
            if (!(m_systems.scene.transform(instance) == transform)) m_systems.scene.setTransform(instance, transform);
        }
        const AnimationSync::Record* animation = m_animations.find(animated);
        if (animation && !animation->skeleton) animation = nullptr;
        if (animation && !mesh.mesh->joints.empty()) {
            if (mesh.dualQuaternions) {
                m_dualQuats.resize(animation->model.size());
                animation::skinningDualQuats(*animation->skeleton, animation->model.span(), m_dualQuats.span());
                skinning.setJointDualQuats(record.deformable, m_dualQuats.span());
            } else {
                skinning.setJointMatrices(record.deformable, animation->skinning.span());
            }
        }
        if (!mesh.morphs) continue;
        const bool animatedMorphs = animation && !animation->pose.morphs.empty();
        skinning.setMorphWeights(record.deformable, animatedMorphs ? animation->pose.morphs.span() : mesh.morphs->weights.span());
    }
}

// --- Lights, decals, particles, probes ------------------------------------------------------------------------------

void RenderSync::updateLights() {
    Scene& scene = m_systems.scene;
    const auto apply = [&](Entity entity, const LightSource& source, const WorldTransform& world) {
        LightRecord& record = m_lights.at(entity);
        if (record.light == kInvalidId) record.light = scene.addLight(lightOf(source, world));
        else scene.setLight(record.light, lightOf(source, world));
    };
    m_changedLights.each<const LightSource, const WorldTransform>(apply);
    m_movedLights.each<const LightSource, const WorldTransform>(apply);
    m_lights.sweep<LightSource, WorldTransform>(m_world, m_allLights, [&](LightRecord& record) { scene.removeLight(record.light); });
    m_suns.each<const SunLight, const WorldTransform>([&](Entity, const SunLight& sun, const WorldTransform& world) {
        scene.sun = sun.sun;
        scene.sun.direction = placed(world).rotation.rotate({0, 0, 1});
    });
}

void RenderSync::updateDecals() {
    Scene& scene = m_systems.scene;
    const auto apply = [&](Entity entity, const DecalProjector& projector, const WorldTransform& world) {
        DecalRecord& record = m_decals.at(entity);
        if (record.decal == kInvalidId) record.decal = scene.addDecal(decalOf(projector, world));
        else scene.setDecal(record.decal, decalOf(projector, world));
    };
    m_changedDecals.each<const DecalProjector, const WorldTransform>(apply);
    m_movedDecals.each<const DecalProjector, const WorldTransform>(apply);
    m_decals.sweep<DecalProjector, WorldTransform>(m_world, m_allDecals, [&](DecalRecord& record) { scene.removeDecal(record.decal); });
}

void RenderSync::updateEmitters() {
    ParticleSystem& particles = m_systems.particles;
    Array<Entity> bursts;
    const auto apply = [&](Entity entity, const ParticleEmitter& emitter, const WorldTransform& world) {
        EmitterRecord& record = m_emitters.at(entity);
        if (record.emitter != kInvalidEmitter && record.capacity != emitter.emitter.capacity) {
            particles.removeEmitter(record.emitter);
            record.emitter = kInvalidEmitter;
        }
        if (record.emitter == kInvalidEmitter) {
            record.emitter = particles.addEmitter(emitterOf(emitter, world));
            record.capacity = emitter.emitter.capacity;
        } else {
            particles.setEmitter(record.emitter, emitterOf(emitter, world));
        }
        if (emitter.burst > 0 && record.emitter != kInvalidEmitter) bursts.push(entity);
    };
    m_changedEmitters.each<const ParticleEmitter, const WorldTransform>(apply);
    m_movedEmitters.each<const ParticleEmitter, const WorldTransform>(apply);
    for (const Entity entity : bursts) {
        ParticleEmitter& emitter = *m_world.getMut<ParticleEmitter>(entity);
        if (emitter.burst > 0) particles.burst(m_emitters.find(entity)->emitter, emitter.burst);
        emitter.burst = 0;
    }
    m_emitters.sweep<ParticleEmitter, WorldTransform>(m_world, m_allEmitters, [&](EmitterRecord& record) {
        if (record.emitter != kInvalidEmitter) particles.removeEmitter(record.emitter);
    });
}

void RenderSync::updateEffects() {
    ParticleEffects& effects = m_systems.effects;
    Array<Entity> changed;
    m_allEffects.each<const EffectPlayer, const WorldTransform>([&](Entity entity, const EffectPlayer& player, const WorldTransform& world) {
        EffectRecord& record = m_effects.at(entity);
        const bool playing = player.playing && player.effect;
        if (playing && (!record.playing || record.desc != player.effect)) {
            if (record.desc != player.effect) effects.stop(record.effect);
            record.effect = effects.play(*player.effect, world.matrix.toMat4());
            record.desc = player.effect;
        } else if (!playing && record.playing) {
            effects.stop(record.effect);
        }
        record.playing = playing;
        effects.move(record.effect, world.matrix.toMat4());
        if (player.id != record.effect) changed.push(entity);
    });
    for (const Entity entity : changed) m_world.getMut<EffectPlayer>(entity)->id = m_effects.find(entity)->effect;
    // What has flown off lives on after the entity.
    m_effects.sweep<EffectPlayer, WorldTransform>(m_world, m_allEffects, [&](EffectRecord& record) { effects.stop(record.effect); });
}

void RenderSync::updateProbes() {
    Array<ReflectionProbeDesc>& probes = m_systems.scene.reflectionProbes;
    m_allProbes.each<>([&](Entity entity) { m_probes.at(entity); });
    bool renumbered = false;
    m_probes.sweep<ReflectionProbe, WorldTransform>(m_world, m_allProbes, [&](ProbeRecord&) { renumbered = true; });
    probes.resize(m_probes.records().size());
    for (u32 i = 0; i < probes.size(); ++i) {
        const Entity entity = m_probes.records()[i].entity;
        const ReflectionProbe& probe = *m_world.get<ReflectionProbe>(entity);
        ReflectionProbeDesc& desc = probes[i];
        desc.position = m_world.get<WorldTransform>(entity)->matrix.translation();
        desc.boxMin = desc.position - probe.halfExtents;
        desc.boxMax = desc.position + probe.halfExtents;
        desc.intensity = probe.intensity;
        if (renumbered) m_world.getMut<ReflectionProbe>(entity)->capture = true; // pictures belong to numbers
    }
}

void RenderSync::updateCameras() {
    m_cameras.sweep<CameraView, WorldTransform>(m_world, m_allCameras, [&](CameraRecord& record) {
        if (record.view != kMainView) m_systems.renderer.destroyView(record.view);
    });
    bool mainTaken = false;
    for (const CameraRecord& record : m_cameras.records()) mainTaken |= record.view == kMainView;
    m_allCameras.each<>([&](Entity entity) {
        CameraRecord& record = m_cameras.at(entity);
        if (record.view != kInvalidId) return;
        record.view = mainTaken ? m_systems.renderer.createView() : kMainView;
        mainTaken = true;
    });
}

void RenderSync::update() {
    updateMeshes();
    updateSkinned();
    updateLights();
    updateDecals();
    updateEmitters();
    updateEffects();
    updateProbes();
    updateCameras();
}

// --- Drawing ----------------------------------------------------------------------------------------------------------

void RenderSync::render(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state, LinearColor clearColor, f64 dt) {
    Renderer& renderer = m_systems.renderer;
    Scene& scene = m_systems.scene;
    for (u32 i = 0; i < m_probes.records().size(); ++i) {
        const Entity entity = m_probes.records()[i].entity;
        const ReflectionProbe* probe = m_world.get<ReflectionProbe>(entity);
        if (!probe || !probe->capture) continue;
        renderer.captureReflectionProbe(commands, scene, i);
        m_world.getMut<ReflectionProbe>(entity)->capture = false;
        break; // one per frame
    }

    struct Ordered {
        RenderView view;
        i32 order;
        bool toTexture;
    };
    Array<Ordered> cameras;
    bool covered = false;
    m_allCameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& world) {
        if (!draws(m_world, entity) || !camera.active) return;
        Ordered item{};
        item.order = camera.order;
        item.toTexture = camera.texture != kNoTexture;
        RenderView& view = item.view;
        view.scene = &scene;
        view.camera = camera.lens;
        const Transform at = placed(world);
        view.camera.position = at.translation;
        view.camera.rotation = at.rotation;
        view.target = item.toTexture ? scene.textures().target(camera.texture) : target;
        if (!view.target) return;
        view.targetState = item.toTexture ? rhi::ResourceState::ShaderRead : state;
        const rhi::TextureDesc& extent = rhi::textureDesc(view.target);
        const auto pixels = [](f32 fraction, u32 count) { return static_cast<u32>(clamp(fraction, 0.0f, 1.0f) * static_cast<f32>(count) + 0.5f); };
        const u32 left = pixels(camera.viewport.x, extent.width), top = pixels(camera.viewport.y, extent.height);
        const u32 right = pixels(camera.viewport.x + camera.viewport.z, extent.width);
        const u32 bottom = pixels(camera.viewport.y + camera.viewport.w, extent.height);
        if (right <= left || bottom <= top) return;
        view.rect = ViewRect{left, top, right - left, bottom - top};
        view.id = m_cameras.find(entity)->view;
        view.layers = camera.layers;
        view.settings = camera.settings;
        covered |= !item.toTexture && view.rect.width == extent.width && view.rect.height == extent.height;
        cameras.push(item);
    });
    sort(cameras.span(), [](const Ordered& a, const Ordered& b) {
        if (a.toTexture != b.toTexture) return a.toTexture;
        if (a.order != b.order) return a.order < b.order;
        return a.view.id < b.view.id;
    });
    m_views.clear();
    for (const Ordered& item : cameras) m_views.push(item.view);

    if (state != rhi::ResourceState::ColorAttachment) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, state, rhi::ResourceState::ColorAttachment});
    for (RenderView& view : m_views) {
        if (view.target == target) view.targetState = rhi::ResourceState::ColorAttachment;
    }
    // Cameras that leave parts of the screen free need a background.
    const bool sprites = m_cameras2D.count() > 0 && m_sprites.count() + m_tiles.count() > 0;
    m_time += dt;
    bool clear = !covered;
    if (clear && !m_views.empty()) {
        const rhi::ColorAttachment color{rhi::textureView(target), rhi::LoadOp::Clear, rhi::StoreOp::Store, clearColor};
        beginPass(commands, color, "Background");
        rhi::cmdEndRendering(commands);
        clear = false;
    }
    if (const String style(gStyle.get()); !style.empty()) (void)findArtStyle(style.view(), renderer.settings.style);
    if (!m_views.empty()) renderer.render(commands, m_views.span(), dt);
    if (sprites || clear) drawSprites(commands, target, clear, clearColor);
    if (state != rhi::ResourceState::ColorAttachment) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, rhi::ResourceState::ColorAttachment, state});
}

void RenderSync::drawSprites(rhi::CommandList* commands, rhi::Texture* target, bool clear, LinearColor clearColor) {
    SpriteBatch& batch = m_systems.sprites;
    const rhi::TextureDesc& size = rhi::textureDesc(target);
    Camera2D camera;
    bool found = false;
    LinearColor ambient{1, 1, 1, 1};
    m_cameras2D.each<const Camera2DView, const WorldTransform>([&](Entity entity, const Camera2DView& view, const WorldTransform& world) {
        if (!draws(m_world, entity) || !view.active || found) return;
        found = true;
        camera.center = world.matrix.translation().xy();
        camera.viewHeight = view.viewHeight;
        ambient = view.ambient;
    });
    const platform::Extent2D extent{size.width, size.height};
    bool lit = found && (ambient.r != 1.0f || ambient.g != 1.0f || ambient.b != 1.0f);
    if (found) {
        Lighting2D& lighting = m_systems.lighting2D;
        lighting.begin(camera, extent, ambient);
        m_lights2D.each<const LightSource2D, const WorldTransform>([&](Entity, const LightSource2D& source, const WorldTransform& world) {
            if (!source.enabled) return;
            Light2D light = source.light;
            light.position = world.matrix.transformPoint(Vec3{light.position, 0.0f}).xy();
            light.direction = world.matrix.transformVector(Vec3{light.direction, 0.0f}).xy();
            lighting.add(light);
            lit = true;
        });
        if (lit) {
            m_casters2D.each<const LightBlocker2D, const WorldTransform>([&](Entity, const LightBlocker2D& caster, const WorldTransform& world) {
                const Transform at = placed(world);
                const Vec2 position = at.translation.xy(), scale = at.scale.xy();
                ShadowCaster2D shape = caster.radius > 0.0f ? ShadowCaster2D::circle(position, caster.radius * max(scale.x, scale.y))
                                                                    : ShadowCaster2D::box(position, caster.halfExtents * scale, 2.0f * atan2(at.rotation.z, at.rotation.w));
                shape.lit = caster.lit;
                lighting.addCaster(shape);
            });
            lighting.prepare(commands);
        }
    }
    const rhi::ColorAttachment color{rhi::textureView(target), clear ? rhi::LoadOp::Clear : rhi::LoadOp::Load, rhi::StoreOp::Store, clearColor};
    beginPass(commands, color, "Sprites");
    if (found) {
        batch.beginFrame();
        const auto drawAll = [&](bool unlit) {
            batch.begin(camera, extent);
            m_sprites.each<const SpriteRenderer, const WorldTransform>([&](Entity, const SpriteRenderer& renderer, const WorldTransform& world) {
                if (!renderer.visible || renderer.unlit != unlit || renderer.texture == kInvalidSpriteTexture) return;
                const Transform at = placed(world);
                Sprite sprite = renderer.sprite;
                sprite.position = at.translation.xy();
                sprite.rotation = 2.0f * atan2(at.rotation.z, at.rotation.w);
                sprite.size = sprite.size * at.scale.xy();
                batch.draw(renderer.texture, sprite);
            });
            if (!unlit) {
                m_tiles.each<const TileMapRenderer, const WorldTransform>([&](Entity, const TileMapRenderer& tiles, const WorldTransform& world) {
                    if (tiles.visible && tiles.map && tiles.set) batch.drawTiles(*tiles.map, *tiles.set, {world.matrix.translation().xy(), tiles.tileSize, tiles.color, tiles.layer, m_time});
                });
            }
            batch.render(commands);
        };
        drawAll(false);
        if (lit) m_systems.lighting2D.render(commands);
        drawAll(true);
    }
    rhi::cmdEndRendering(commands);
}

} // namespace nt::runtime
