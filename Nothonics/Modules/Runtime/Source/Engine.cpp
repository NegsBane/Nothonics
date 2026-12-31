#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/Project.h>

#include "AudioSync.h"
#include "BreakableSync.h"
#include "CutsceneSync.h"
#include "AssetSync.h"
#include "Editing.h"
#include "ModelSync.h"
#include "SceneSync.h"
#include "NavigationSync.h"
#include "PanelSync.h"
#include "PhysicsSync.h"
#include "RenderSync.h"
#include "ScreenSync.h"
#include "SoftSync.h"
#include "FlickerSync.h"
#include "MoverSync.h"
#include "VehicleSync.h"
#include "VesselSync.h"
#include "WaterSync.h"
#include "DetailSync.h"
#include "TerrainSync.h"
#include "WorldState.h"

#include <Nothonics/Core/Profiler.h>
#include <Nothonics/ECS/TransformSystem.h>
#include <Nothonics/Platform/Locale.h>
#include <Nothonics/Platform/Time.h>

namespace nt::runtime {

namespace {

void registerTextLoader(asset::AssetManager& assets) {
    asset::AssetLoader<gameplay::StringTable> loader;
    loader.load = [](gameplay::StringTable& table, asset::LoadContext& context) {
        const Span<const u8> data = context.data();
        String error;
        return table.read(StringView(reinterpret_cast<const char*>(data.data()), data.size()), &error) || context.fail("%s", error.cStr());
    };
    assets.registerLoader<gameplay::StringTable>(loader);
}

void registerScriptLoader(asset::AssetManager& assets) {
    asset::AssetLoader<ScriptFile> loader;
    loader.load = [](ScriptFile& file, asset::LoadContext& context) {
        const Span<const u8> data = context.data();
        script::CompileError error;
        const String path(context.path());
        return script::compile({reinterpret_cast<const char*>(data.data()), data.size()}, path.view(), file.code, &error) ||
               context.fail("line %u, column %u: %s", error.line, error.column, error.message.cStr());
    };
    assets.registerLoader<ScriptFile>(loader);
}

void registerProjectLoader(asset::AssetManager& assets) {
    asset::AssetLoader<ProjectSettings> loader;
    loader.load = [](ProjectSettings& settings, asset::LoadContext& context) {
        const Span<const u8> data = context.data();
        String error;
        return readProject(StringView(reinterpret_cast<const char*>(data.data()), data.size()), settings, &error) || context.fail("%s", error.cStr());
    };
    assets.registerLoader<ProjectSettings>(loader);
}

} // namespace

void Engine::setFixedStep(f64 seconds) {
    m_timestep = gameplay::FixedTimestep(seconds, m_maxSteps);
    m_time.fixedStep = seconds;
}

Engine::Engine() { addEngineComponents(m_components); }
Engine::~Engine() { shutdown(); }

Result<void> Engine::initialize(rhi::Device* device, const EngineDesc& desc) {
    shutdown();
    m_device = device;
    m_editing = desc.editing;
    if (device) {
        m_graphics = makeUnique<Graphics>();
        Graphics& g = *m_graphics;
        const auto start = [&]() -> Result<void> {
            if (Result<void> r = g.renderer.initialize(device, desc.renderer); !r) return r;
            if (!g.scene.initialize(device, desc.scene)) return makeError("Could not create the scene");
            if (!g.skinning.initialize(g.renderer, g.scene, desc.skinning)) return makeError("Could not start skinning");
            if (!g.particles.initialize(g.renderer, desc.maxParticles)) return makeError("Could not start the particles");
            if (!g.effects.initialize(g.renderer, &g.scene)) return makeError("Could not start the particle effects");
            if (!g.debug.initialize(g.renderer)) return makeError("Could not start debug drawing");
            if (Result<void> r = g.sprites.initialize(device, desc.maxSprites, desc.renderer.outputFormat); !r) return r;
            if (Result<void> r = g.lighting2D.initialize(device, desc.renderer.outputFormat); !r) return r;
            if (Result<void> r = g.filter.initialize(device, desc.renderer.outputFormat, desc.renderer.outputColorSpace); !r) return r;
            if (!desc.ui) return {};
            if (!g.panels.initialize(g.renderer)) return makeError("Could not start the panels");
            return g.ui.initialize(device, desc.renderer.outputFormat, desc.renderer.outputColorSpace);
        };
        if (Result<void> started = start(); !started) {
            shutdown();
            return started;
        }
        g.renderer.addFeature(&g.skinning, &g.scene);
        g.renderer.addFeature(&g.particles, &g.scene);
        g.renderer.addFeature(&g.effects, &g.scene);
        if (desc.ui) g.renderer.addFeature(&g.panels, &g.scene);
        g.renderer.addFeature(&g.debug, &g.scene);
    }
    m_audio = makeUnique<audio::AudioSystem>();
    audio::AudioSystemDesc audioDesc = desc.audio;
    audioDesc.device = audioDesc.device && device;
    if (!m_audio->initialize(audioDesc)) {
        shutdown();
        return makeError("Could not start the audio system");
    }
    if (desc.ui) m_ui = makeUnique<ui::Context>();
    m_uiOpen = false;
    m_screen = {1280.0f, 720.0f};
    if (device) {
        const platform::Extent2D window = rhi::swapchainExtent(device);
        if (window.width > 0 && window.height > 0) m_screen = {static_cast<f32>(window.width), static_cast<f32>(window.height)};
    }
    m_physics = makeUnique<physics::World>(desc.physics);
    m_physics2D = makeUnique<physics::World2D>(desc.physics2D);
    m_ground = makeUnique<navigation::NavWorld>(desc.navigation);
    m_crowd = makeUnique<navigation::Crowd>(*m_ground, desc.crowd);
    if (device) {
        m_graphics->effects.setCollision([world = m_physics.get()](Vec3 from, Vec3 to, render::EffectHit& hit) {
            const Vec3 way = to - from;
            const f32 distance = length(way);
            physics::RayHit found;
            if (distance < 1e-6f || !world->raycast(from, way / distance, distance, found)) return false;
            hit = {found.position, found.normal};
            return true;
        });
    }
    m_world = makeUnique<ecs::World>();
    m_assets = makeUnique<asset::AssetManager>(desc.assets);
    m_modelSync = makeUnique<ModelSync>(*m_world, device ? &m_graphics->scene : nullptr);
    m_assetSync = makeUnique<AssetSync>(*m_world, device ? &m_graphics->renderer : nullptr, device ? &m_graphics->scene : nullptr, device ? &m_graphics->sprites : nullptr, device ? &m_graphics->effects : nullptr,
                                       device && desc.ui ? &m_graphics->ui : nullptr, device);
    asset::registerLoaders(*m_assets);
    if (device) m_graphics->scene.textures().setAssets(m_assets.get());
    audio::registerLoaders(*m_assets);
    registerLoaders(*m_assets, *m_modelSync);
    registerLoaders(*m_assets, *m_assetSync);
    registerLoaders(*m_assets, m_components);
    m_sceneSync = makeUnique<SceneSync>(*m_world, m_components);
    registerLoaders(*m_assets, *m_sceneSync);
    registerTextLoader(*m_assets);
    registerScriptLoader(*m_assets);
    registerProjectLoader(*m_assets);
    m_physicsSync = makeUnique<PhysicsSync>(*m_world, *m_physics, *m_physics2D);
    m_worldState = makeUnique<WorldState>(*m_world, m_components, *m_assets, *m_physicsSync, *m_physics, *m_physics2D, m_origin);
    m_levels = makeUnique<Levels>(*this, *m_worldState);
    m_scripts = makeUnique<Scripts>(*this);
    m_worldState->scriptState = [scripts = m_scripts.get()](Entity entity, Data& state) { scripts->stateOf(entity, state); };
    m_worldState->shared = [scripts = m_scripts.get()](Fields& fields) { scripts->describe(fields); };
    m_sceneSync->made = [state = m_worldState.get()](Entity owner, Entity root) { state->sceneMade(owner, root); };
    m_navigationSync = makeUnique<NavigationSync>(*m_world, *m_ground, *m_crowd, *m_physicsSync);
    m_breakableSync = makeUnique<BreakableSync>(*m_world, *m_physics);
    m_vehicleSync = makeUnique<VehicleSync>(*m_world, *m_physics, *m_physicsSync);
    m_vesselSync = makeUnique<VesselSync>(*m_world, *m_physics, *m_physicsSync, *m_breakableSync);
    m_softSync = makeUnique<SoftSync>(*m_world, *m_physics, device ? &m_graphics->scene : nullptr, device ? &m_graphics->skinning : nullptr);
    m_waterSync = makeUnique<WaterSync>(*m_world, m_physicsSync->fields(), device ? &m_graphics->renderer : nullptr, device ? &m_graphics->scene : nullptr);
    m_terrainSync = makeUnique<TerrainSync>(*m_world, *m_physics, device ? &m_graphics->renderer : nullptr, device ? &m_graphics->scene : nullptr);
    m_detailSync = makeUnique<DetailSync>(*m_world, *m_physics, device ? &m_graphics->renderer : nullptr, device ? &m_graphics->scene : nullptr);
    m_modelSync->forgotten = [details = m_detailSync.get(), effects = device ? &m_graphics->effects : nullptr](const Model& model) {
        details->forget(model);
        if (effects) model.forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId>, const Mat4&) { effects->forgetMesh(mesh); });
    };
    m_animationSync = makeUnique<AnimationSync>(*m_world);
    m_audioSync = makeUnique<AudioSync>(*m_world, *m_audio, *m_physics, *m_physicsSync);
    m_cutsceneSync = makeUnique<CutsceneSync>(*m_world, *m_audio, *m_animationSync);
    m_animationSync->voiceTime = [this](Entity entity) {
        const audio::VoiceId voice = m_audioSync->voiceOf(entity);
        return voice.valid() && m_audio->isPlaying(voice) ? static_cast<f32>(m_audio->position(voice)) : -1.0f;
    };
    if (device) {
        Graphics& g = *m_graphics;
        m_renderSync = makeUnique<RenderSync>(*m_world, RenderSync::Systems{g.renderer, g.scene, g.skinning, g.particles, g.effects, g.sprites, g.lighting2D}, *m_animationSync);
    }
    if (m_ui) m_panelSync = makeUnique<PanelSync>(*m_world, *m_ui, *m_physics, device ? &m_graphics->panels : nullptr, device ? &m_graphics->ui : nullptr, m_texts);
    if (m_ui) m_screenSync = makeUnique<ScreenSync>(*m_world, m_texts);
    m_subtitles.clear();
    m_overlay.clear();
    m_smashing.m_breaks = {};
    m_shots.m_shots.clear();
    m_spoken = {};
    m_cutsceneEvents = {};
    m_maxSteps = desc.maxStepsPerFrame;
    m_maxStepTime = device ? desc.maxStepTimePerFrame : 0.0;
    m_stepTime = 0.0;
    m_time = {};
    setFixedStep(desc.fixedStep);
    m_origin = {};
    m_originShift = {};
    m_maxOriginDistance = desc.maxOriginDistance;
    m_timeScale = 1.0;
    m_paused = m_stepOnce = false;
    m_world->setResource(m_time);
    m_world->setResource(EngineResource{this});
    return {};
}

void Engine::shutdown() {
    if (m_device) rhi::waitIdle(m_device);
    states.clear();
    states.applyChanges(); // they may use everything
    timers.clear();
    realTimers.clear();
    fixedSystems.clear();
    physicsSystems.clear();
    frameSystems.clear();
    lateSystems.clear();
    m_screenSync.reset();
    m_panelSync.reset();
    m_cutsceneSync.reset();
    m_audioSync.reset();
    m_renderSync.reset();
    m_animationSync.reset();
    if (m_modelSync) m_modelSync->forgotten = {};
    m_detailSync.reset();
    m_terrainSync.reset();
    m_softSync.reset();
    m_waterSync.reset();
    m_vesselSync.reset();
    m_vehicleSync.reset();
    m_breakableSync.reset();
    m_navigationSync.reset();
    m_scripts.reset();
    m_levels.reset();
    if (m_worldState) m_worldState->stop();
    m_worldState.reset();
    if (m_sceneSync) m_sceneSync->made = {};
    m_textFiles.clear();
    m_texts = {};
    m_languageChosen = false;
    m_physicsSync.reset();
    if (m_modelSync) m_modelSync->stop();
    if (m_assetSync) m_assetSync->stop();
    if (m_sceneSync) m_sceneSync->stop();
    m_world.reset();
    if (m_graphics) m_graphics->scene.textures().setAssets(nullptr);
    m_assets.reset(); // after the entities that hold and show assets, before the scene they are in
    m_modelSync.reset();
    m_assetSync.reset();
    m_sceneSync.reset();
    m_crowd.reset();
    m_ground.reset();
    m_physics2D.reset();
    m_physics.reset();
    if (m_graphics) {
        Graphics& g = *m_graphics;
        g.panels.shutdown();
        g.filter.shutdown();
        g.ui.shutdown();
        g.lighting2D.shutdown();
        g.sprites.shutdown();
        g.debug.shutdown();
        g.particles.shutdown();
        g.effects.shutdown();
        g.skinning.shutdown();
        g.scene.shutdown();
        g.renderer.shutdown();
        m_graphics.reset();
    }
    m_audio.reset();
    m_ui.reset();
    m_uiOpen = false;
    m_device = nullptr;
}

bool Engine::handleEvent(const platform::Event& event) {
    finishUi(); // events are for the next frame, also if the last one was not rendered
    if (m_ui) {
        bool taken = m_ui->handleEvent(event);
        if (m_editing) {
            if (taken) return true;
            m_input.handleEvent(event);
            return false;
        }
        if (taken || m_ui->wantsMouse()) m_screenSync->pointerGone();
        else taken = m_screenSync->handleEvent(event);
        if (taken || m_ui->wantsMouse() || m_screenSync->covered()) m_panelSync->pointerGone();
        if (taken || (!(m_screenSync->covered() && event.type == platform::EventType::MouseMove) && m_panelSync->handleEvent(event))) return true;
    }
    m_input.handleEvent(event);
    return false;
}

void Engine::fixedStep() {
    NT_PROFILE_FUNCTION();
    const f64 step = m_time.fixedStep;
    timers.update(step);
    m_scripts->fixedStep(step);
    updateMovers(*m_world, static_cast<f32>(step));
    fixedSystems.run(*m_world, step);
    m_navigationSync->step(static_cast<f32>(step));
    m_terrainSync->update();
    m_detailSync->update();
    m_breakableSync->beforeStep();
    m_vehicleSync->step(static_cast<f32>(step));
    m_waterSync->step(static_cast<f32>(step));
    m_vesselSync->step(static_cast<f32>(step));
    m_physicsSync->step(static_cast<f32>(step));
    m_breakableSync->afterStep(static_cast<f32>(step));
    m_shots.step(static_cast<f32>(step));
    m_vesselSync->afterStep();
    m_softSync->step(static_cast<f32>(step));
    ++m_time.fixedSteps;
    m_time.simulated = static_cast<f64>(m_time.fixedSteps) * step;
    m_world->setResource(m_time);
    m_scripts->afterStep();
    physicsSystems.run(*m_world, step);
}

void Engine::shiftOrigin(Vec3 offset) {
    constexpr f32 kGrid = 64.0f;
    m_originShift += Vec3{floor(offset.x / kGrid + 0.5f), floor(offset.y / kGrid + 0.5f), floor(offset.z / kGrid + 0.5f)} * kGrid;
}

WorldPosition Engine::toWorld(Vec3 p) const {
    return {m_origin.x + static_cast<f64>(p.x), m_origin.y + static_cast<f64>(p.y), m_origin.z + static_cast<f64>(p.z)};
}
Vec3 Engine::fromWorld(const WorldPosition& p) const {
    return {static_cast<f32>(p.x - m_origin.x), static_cast<f32>(p.y - m_origin.y), static_cast<f32>(p.z - m_origin.z)};
}

bool Engine::screenCamera(Vec3& position) const {
    i32 order = 0x7FFFFFFF;
    bool found = false;
    ecs::Query cameras = m_world->query(ecs::QueryDesc().read<CameraView>().read<WorldTransform>());
    cameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& world) {
        if (!camera.active || !draws(*m_world, entity) || camera.texture != render::kNoTexture || camera.order >= order) return;
        order = camera.order;
        position = world.matrix.translation();
        found = true;
    });
    return found;
}

void Engine::applyOriginShift() {
    Vec3 at{};
    if (m_maxOriginDistance > 0.0f && m_originShift == Vec3{} && screenCamera(at) && length(at) > m_maxOriginDistance) shiftOrigin(at);
    const Vec3 offset = m_originShift;
    if (offset == Vec3{}) return;
    NT_PROFILE_FUNCTION();
    m_originShift = {};
    m_origin = toWorld(offset);
    ecs::Query locals = m_world->query(ecs::QueryDesc().write<LocalTransform>());
    locals.each<LocalTransform>([&](Entity entity, LocalTransform& transform) {
        if (ecs::parentOf(*m_world, entity).isNull()) transform.value.translation -= offset;
    });
    ecs::Query worlds = m_world->query(ecs::QueryDesc().write<WorldTransform>());
    worlds.each<WorldTransform>([&](Entity, WorldTransform& transform) {
        for (u32 i = 0; i < 3; ++i) transform.matrix.rows[i].w -= offset[i];
    });
    m_physics->shiftOrigin(offset);
    m_physics2D->shiftOrigin(offset.xy());
    m_physicsSync->shiftOrigin(offset);
    m_navigationSync->shiftOrigin(offset);
    m_breakableSync->shiftOrigin(offset);
    m_softSync->shiftOrigin(offset);
    m_waterSync->shiftOrigin(offset);
    m_shots.shiftOrigin(offset);
    m_terrainSync->shiftOrigin(offset);
    m_audioSync->shiftOrigin(offset);
    m_cutsceneSync->shiftOrigin(offset);
    m_audio->shiftOrigin(offset);
    m_overlay.shiftOrigin(offset);
    if (m_graphics) m_graphics->renderer.shiftOrigin(m_graphics->scene, offset);
    m_world->send(OriginShifted{offset});
}

void Engine::update(f64 deltaSeconds) {
    NT_PROFILE_FUNCTION();
    m_input.update(deltaSeconds);
    if (m_input.playingBack()) deltaSeconds = m_input.playbackDeltaTime();
    m_assets->update();
    updateTexts();
    m_sceneSync->update(); // first: it makes entities for the others
    m_levels->update(deltaSeconds);
    m_modelSync->update();
    m_assetSync->update(m_time.fixedSteps);
    applyOriginShift();

    u32 steps = 0;
    f64 delta = 0.0;
    if (m_levels->standsStill() || m_editing) {
        m_stepOnce = false;
    } else if (!m_paused) {
        delta = deltaSeconds * m_timeScale;
        const f64 fit = m_maxStepTime > 0.0 && m_stepTime > 0.0 ? m_maxStepTime / m_stepTime : 1e6;
        steps = m_timestep.advance(delta, fit < static_cast<f64>(m_maxSteps) ? static_cast<u32>(fit) : m_maxSteps);
        // What is dropped is dropped for everything: animations stay together with the bodies.
        if (m_timestep.dropped()) delta = min(delta, static_cast<f64>(steps) * m_time.fixedStep);
    } else if (m_stepOnce) {
        delta = m_time.fixedStep;
        steps = 1;
    }
    m_stepOnce = false;
    m_time.delta = delta;
    m_time.realDelta = deltaSeconds;
    m_time.elapsed += delta;
    ++m_time.frame;
    m_world->setResource(m_time);
    if (m_ui) {
        finishUi();
        m_ui->beginFrame(m_screen, deltaSeconds);
        m_panelSync->beginFrames(m_screen, deltaSeconds, panelPointerInCenter);
        if (!m_editing) m_screenSync->update(m_screen, m_ui->scale(), deltaSeconds);
        m_uiOpen = true;
    }

    realTimers.update(deltaSeconds);
    states.update(deltaSeconds);
    if (!m_editing) m_scripts->begin();
    if (steps > 0) {
        const f64 begin = platform::secondsNow();
        for (u32 i = 0; i < steps; ++i) fixedStep();
        const f64 took = (platform::secondsNow() - begin) / static_cast<f64>(steps);
        m_stepTime += (took - m_stepTime) * 0.25; // one that is slow once, for new things, does not count much
    }
    if (!m_editing) m_scripts->update(delta, m_levels->standsStill() ? 0.0 : deltaSeconds);
    frameSystems.run(*m_world, delta);
    m_smashing.update(static_cast<f32>(delta));
    updateFlickers(*m_world, static_cast<f32>(m_time.elapsed), static_cast<f32>(delta));
    m_overlay.update(*m_world, static_cast<f32>(delta));
    m_subtitles.update(static_cast<f32>(delta));
    m_cutsceneSync->update(static_cast<f32>(delta), !m_editing);
    m_world->read(m_spoken, [&](const SubtitleEvent& e) { m_subtitles.show(translated(e.speaker.view()).view(), translated(e.text.view()).view(), e.seconds, e.player.bits()); });
    m_world->read(m_cutsceneEvents, [&](const CutsceneEvent& e) {
        if (e.name == Name("end")) m_subtitles.clear(e.player.bits());
    });
    m_animationSync->update(static_cast<f32>(delta));

    m_physicsSync->showInterpolated(static_cast<f32>(m_timestep.alpha()));
    m_navigationSync->showInterpolated(static_cast<f32>(m_timestep.alpha()));
    m_breakableSync->show(static_cast<f32>(m_timestep.alpha()));
    m_vehicleSync->show();
    m_shots.show(static_cast<f32>(m_timestep.alpha()));
    m_softSync->show(static_cast<f32>(m_timestep.alpha()));
    m_waterSync->show(static_cast<f32>(m_timestep.alpha()), static_cast<f32>(m_time.fixedStep), m_vesselSync->dry());
    ecs::propagateTransforms(*m_world);
    if (lateSystems.systemCount() > 0 || m_scripts->hasLate()) {
        m_scripts->lateUpdate(delta);
        lateSystems.run(*m_world, delta);
        ecs::propagateTransforms(*m_world);
    }
    m_physicsSync->restore();
    m_breakableSync->restore();
    m_navigationSync->restore();
    if (!m_editing) m_audioSync->update(static_cast<f32>(deltaSeconds), (m_paused || m_levels->standsStill()) && steps == 0);
    m_audio->update(deltaSeconds);
    if (m_renderSync) {
        m_terrainSync->update(); // sculpting shows even while paused
        m_detailSync->update();
        m_detailSync->follow();
        m_renderSync->update();
        if (m_panelSync) m_panelSync->place();
        m_graphics->effects.update(static_cast<f32>(m_time.delta));
    }
    m_world->update();
}

void Engine::render(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state) {
    if (!m_renderSync || !commands || !target) return;
    NT_PROFILE_FUNCTION();
    if (drawPhysics) drawPhysicsLines();
    if (drawNavigation) drawNavigationLines();
    const rhi::TextureDesc& size = rhi::textureDesc(target);
    m_screen = {static_cast<f32>(size.width), static_cast<f32>(size.height)};
    if (m_ui) {
        finishUi();
        m_panelSync->draw(commands);
    }
    // With a color-blind mode, a picture of its own takes the target's place first.
    render::ColorFilter& filter = m_graphics->filter;
    rhi::Texture* const picture = filter.begin(commands, target);
    const rhi::ResourceState pictureState = picture ? rhi::ResourceState::ColorAttachment : state;
    m_renderSync->render(commands, picture ? picture : target, pictureState, clearColor, m_time.delta);
    if (m_ui) renderUi(commands, picture ? picture : target, pictureState);
    if (picture) filter.end(commands, target, state);
}

void Engine::finishUi() {
    if (m_uiOpen) {
        m_panelSync->endFrames();
        if (!m_editing) m_overlay.draw(*this, m_ui->background(), *m_ui->fontFamily(), m_screen);
        m_screenSync->draw(m_ui->background(), -0x7FFFFFFF, kOverCover);
        if (m_levels->cover() > 0.0f) m_ui->background().fill({{0, 0}, m_screen}, m_levels->coverColor().faded(m_levels->cover()));
        m_screenSync->draw(m_ui->background(), kOverCover, 0x7FFFFFFF);
        m_subtitles.draw(m_ui->foreground(), *m_ui->fontFamily(), {{0, 0}, m_screen}, m_ui->scale());
        m_ui->endFrame();
    }
    m_uiOpen = false;
}

// --- Saved games and texts --------------------------------------------------------------------------------------------

String Engine::saveState(Array<String>* warnings) {
    String text;
    JsonWriter json(text);
    json.beginObject().key("format").integer(1).key("levels");
    m_levels->write(json);
    json.key("state");
    m_worldState->write(json, warnings);
    json.endObject();
    return text;
}

bool Engine::loadState(StringView text, const LevelTransition& transition, String* error) {
    UniquePtr<JsonDocument> document = makeUnique<JsonDocument>();
    const auto fail = [&](String message) {
        if (error) *error = move(message);
        return false;
    };
    if (!document->parse(text)) return fail(String::format("line %u: %s", document->error().line, document->error().message));
    if (!document->root()["state"].isObject()) return fail("this is no saved state");
    if (document->root()["format"].asInt() > 1) return fail("it is from a newer version");
    m_levels->restore(move(document), transition);
    return true;
}

void Engine::addTexts(StringView path) { m_textFiles.push({m_assets->load<gameplay::StringTable>(path), nullptr, 0}); }

void Engine::setLanguage(StringView language) {
    m_languageChosen = !language.empty();
    if (m_languageChosen) return m_texts.setLanguage(language);
    Array<String> wanted;
    platform::preferredLanguages(wanted);
    m_texts.setLanguage(m_texts.bestFor(wanted.span()).view());
}

void Engine::updateTexts() {
    bool changed = false;
    for (TextFile& file : m_textFiles) {
        if (!file.file.ready() || file.version == file.file.version()) continue;
        if (file.table) m_texts.remove(*file.table);
        file.table = file.file.get();
        file.version = file.file.version();
        m_texts.add(*file.table);
        changed = true;
    }
    if (changed && !m_languageChosen) setLanguage({});
}

String Engine::translated(StringView text) const { return text.size() > 1 && text[0] == '#' && m_texts.has(text.substr(1)) ? String(m_texts.get(text.substr(1))) : String(text); }

ui::Context* Engine::uiOf(Entity entity) { return m_uiOpen ? m_panelSync->contextOf(entity) : nullptr; }
Entity Engine::pointedPanel() const { return m_panelSync ? m_panelSync->pointedAt() : Entity{}; }
bool Engine::rayThrough(Vec2 pixel, Ray& ray) const {
    ecs::Query cameras = m_world->query(ecs::QueryDesc().read<CameraView>().read<WorldTransform>());
    return cameraRay(*m_world, cameras, m_screen, pixel, ray);
}
bool Engine::pixelOf(Vec3 at, Vec2& pixel) const {
    ecs::Query cameras = m_world->query(ecs::QueryDesc().read<CameraView>().read<WorldTransform>());
    return cameraPixel(*m_world, cameras, m_screen, at, pixel);
}
Vec3 Engine::screenRight() const {
    Ray left, right;
    if (!rayThrough(m_screen * Vec2{0.25f, 0.5f}, left) || !rayThrough(m_screen * Vec2{0.75f, 0.5f}, right)) return {1, 0, 0};
    const Vec3 across = (right.origin + right.direction) - (left.origin + left.direction);
    return across / max(length(across), 1e-6f);
}
audio::VoiceId Engine::playAt(Vec3 at, const audio::Sound& sound, f32 volume, f32 pitch, f32 minDistance) {
    return m_audio->play(sound, {.volume = volume, .pitch = pitch, .spatial = true, .position = at, .minDistance = minDistance});
}
gameplay::CameraHit Engine::cameraTouches(Vec3 from, Vec3 to, f32 radius, Entity ignore) const {
    physics::QueryFilter filter;
    if (!ignore.isNull()) filter.ignore = bodyOf(ignore);
    physics::ShapeHit hit;
    if (!m_physics->shapeCast(physics::Shape::makeSphere(radius), physics::Pose{from, {}}, to - from, hit, filter)) return {};
    return {hit.fraction, hit.normal};
}
void Engine::seeThrough(Vec3 to, f32 around) {
    m_seesThrough = around > 0.0f;
    if (m_graphics) m_graphics->renderer.settings.yieldTo = to, m_graphics->renderer.settings.yieldAround = around;
}
f32 Engine::cameraBlocked(Vec3 from, Vec3 to, f32 radius, Entity ignore, Span<const Entity> ignoreAlso) const {
    physics::QueryFilter filter;
    // Things that move do not hold it up, except for the walls of a ship around somebody inside of it.
    filter.dynamics = m_physicsSync->fields().dryAt(from), filter.layers = ~(unseenLayers | (m_seesThrough ? yieldingLayers : 0u));
    if (!ignore.isNull()) filter.ignore = bodyOf(ignore);
    Array<physics::BodyId> others;
    for (const Entity& entity : ignoreAlso) others.push(bodyOf(entity));
    filter.ignoreAlso = others.span();
    physics::ShapeHit hit;
    return m_physics->shapeCast(physics::Shape::makeSphere(radius), physics::Pose{from, {}}, to - from, hit, filter) ? hit.fraction : 1.0f;
}
Vec3 Engine::cameraOutside(Vec3 at, f32 radius, Entity ignore) const {
    physics::QueryFilter filter;
    if (!ignore.isNull()) filter.ignore = bodyOf(ignore);
    for (u32 i = 0; i < 8; ++i) {
        f32 deepest = 0.0f;
        Vec3 way{};
        m_physics->overlap(physics::Shape::makeSphere(radius), physics::Pose{at, {}}, [&](const physics::OverlapHit& hit) {
            if (hit.depth > deepest) deepest = hit.depth, way = hit.normal;
        }, filter);
        if (deepest <= 0.0f) break;
        at += way * (deepest + 0.002f);
    }
    return at;
}
void Engine::updateWindow(platform::Window* window) {
    if (!m_ui) return;
    finishUi();
    m_ui->updateWindow(window);
    m_panelSync->updateWindow(window);
}

void Engine::renderUi(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state) {
    const rhi::TextureDesc& size = rhi::textureDesc(target);
    if (m_ui->drawList().quads().empty()) return;
    ui::UiRenderer& renderer = m_graphics->ui;
    renderer.paperWhite = m_graphics->renderer.settings.hdrPaperWhite;
    renderer.prepare(commands, m_ui->atlas());
    using rhi::ResourceState;
    if (state != ResourceState::ColorAttachment) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, state, ResourceState::ColorAttachment});
    const rhi::ColorAttachment color{rhi::textureView(target), rhi::LoadOp::Load, rhi::StoreOp::Store, {}};
    rhi::RenderingDesc pass;
    pass.colors = {&color, 1};
    pass.debugName = "UI";
    rhi::cmdBeginRendering(commands, pass);
    renderer.render(commands, m_ui->drawList(), {size.width, size.height});
    rhi::cmdEndPass(commands);
    if (state != ResourceState::ColorAttachment) rhi::cmdBarrier(commands, rhi::TextureBarrier{target, ResourceState::ColorAttachment, state});
}

void Engine::drawPhysicsLines() {
    struct Lines final : physics::DebugDrawer {
        render::DebugDraw& out;
        explicit Lines(render::DebugDraw& debug) : out(debug) {}
        void line(Vec3 a, Vec3 b, Vec4 color) override { out.line(a, b, LinearColor{color.x, color.y, color.z, color.w}); }
    } lines(m_graphics->debug);
    m_physics->debugDraw(lines, physicsDrawing);
    if (m_physics2D->bodyCount() > 0) m_physics2D->debugDraw(lines, physicsDrawing);
}

void Engine::drawNavigationLines() {
    struct Lines final : navigation::NavDrawer {
        render::DebugDraw& out;
        explicit Lines(render::DebugDraw& debug) : out(debug) {}
        void line(Vec3 a, Vec3 b, Vec4 color) override { out.line(a, b, LinearColor{color.x, color.y, color.z, color.w}); }
    } lines(m_graphics->debug);
    navigation::NavDrawOptions options = navigationDrawing;
    screenCamera(options.viewer);
    navigation::draw(lines, *m_ground, options);
    navigation::draw(lines, *m_crowd);
}

physics::BodyId Engine::bodyOf(Entity entity) const { return m_physicsSync->bodyOf(entity); }
physics::BodyId Engine::body2DOf(Entity entity) const { return m_physicsSync->body2DOf(entity); }
physics::JointId Engine::jointOf(Entity entity) const { return m_physicsSync->jointOf(entity); }
physics::CharacterController* Engine::characterOf(Entity entity) const { return m_physicsSync->characterOf(entity); }
physics::Destructible* Engine::destructibleOf(Entity entity) const { return m_breakableSync->find(entity); }
physics::Vehicle* Engine::vehicleOf(Entity entity) const { return m_vehicleSync->find(entity); }
u32 Engine::mend(Entity breakable, Span<const u32> pieces, Span<const render::MaterialId> materials) { return m_breakableSync->mend(breakable, pieces, materials); }
Entity Engine::pieceOf(Entity breakable, u32 piece) const { return m_breakableSync->pieceOf(breakable, piece); }
physics::Vessel* Engine::vesselOf(Entity entity) const { return m_vesselSync->find(entity); }
void Engine::foam(const FoamRing& ring) { m_waterSync->foam(ring); }
void Engine::ripple(const WaterRipple& ripple) { m_waterSync->ring(ripple); }
physics::ForceFields& Engine::forceFields() { return m_physicsSync->fields(); }
Entity Engine::entityOf(physics::BodyId body) const {
    const Entity entity = m_physicsSync->entityOf(body);
    if (!entity.isNull()) return entity;
    const Entity terrain = m_terrainSync->entityOf(body);
    if (!terrain.isNull()) return terrain;
    const Entity plants = m_detailSync->entityOf(body);
    return plants.isNull() ? m_breakableSync->entityOf(body) : plants;
}
Entity Engine::entityOf2D(physics::BodyId body) const { return m_physicsSync->entityOf2D(body); }
navigation::AgentId Engine::agentOf(Entity entity) const { return m_navigationSync->agentOf(entity); }
Entity Engine::entityOf(navigation::AgentId agent) const { return m_navigationSync->entityOf(agent); }
Handle Engine::navLinkOf(Entity entity) const { return m_navigationSync->linkOf(entity); }
ui::View* Engine::layoutOf(Entity entity) const { return m_assetSync->layoutOf(entity); }
audio::VoiceId Engine::voiceOf(Entity entity) const { return m_audioSync->voiceOf(entity); }
animation::StateMachine* Engine::machineOf(Entity entity) { return m_animationSync->machineOf(entity); }
animation::ActionPlayer* Engine::actionsOf(Entity entity) { return m_animationSync->actionsOf(entity); }
animation::Face* Engine::faceOf(Entity entity) { return m_animationSync->faceOf(entity); }
const animation::Pose* Engine::poseOf(Entity entity) const {
    const AnimationSync::Record* record = m_animationSync->find(entity);
    return record ? &record->pose : nullptr;
}
Transform Engine::shownTransform(Entity entity) const {
    Transform at = currentWorldTransform(*m_world, entity);
    const f32 alpha = static_cast<f32>(m_timestep.alpha());
    Entity root = entity;
    for (Entity above = ecs::parentOf(*m_world, root); !above.isNull(); above = ecs::parentOf(*m_world, root)) root = above;
    if (root == entity) {
        if (!m_physicsSync->shownAt(entity, alpha, at)) m_breakableSync->shownAt(entity, alpha, at);
        return at;
    }
    // Goes along with what it is a part of
    const Transform now = currentWorldTransform(*m_world, root);
    Transform shown = now;
    if (!m_physicsSync->shownAt(root, alpha, shown) && !m_breakableSync->shownAt(root, alpha, shown)) return at;
    return shown * (inverse(now) * at);
}
Transform Engine::jointTransform(Entity entity, u32 joint) const {
    const AnimationSync::Record* record = m_animationSync->find(entity);
    return record && joint < record->model.size() ? record->model[joint] : Transform{};
}
render::InstanceId Engine::instanceOf(Entity entity) const { return m_renderSync ? m_renderSync->instanceOf(entity) : render::kInvalidId; }
Entity Engine::sceneRootOf(Entity entity) const { return m_sceneSync->rootOf(entity); }
Entity Engine::modelRootOf(Entity entity) const { return m_modelSync->rootOf(entity); }
render::ViewId Engine::viewOf(Entity camera) const { return m_renderSync ? m_renderSync->viewOf(camera) : render::kInvalidId; }

} // namespace nt::runtime
