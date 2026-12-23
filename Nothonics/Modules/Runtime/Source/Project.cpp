#include <Nothonics/Asset/Package.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/ComponentText.h>
#include <Nothonics/Runtime/Project.h>

namespace nt::runtime {

void ProjectSettings::describe(Fields& f) {
    f("title", title);
    f("firstScene", firstScene);
    f("width", width);
    f("height", height);
    f("vsync", vsync);
    f("hdr", hdr);
    f("stepsPerSecond", stepsPerSecond);
    f("gravity", gravity);
    f("gravity2D", gravity2D);
    f("maxOriginDistance", maxOriginDistance);
}

bool readProject(StringView text, ProjectSettings& settings, String* error) {
    JsonDocument json;
    if (!json.parse(text) || !json.root().isObject()) {
        if (error) *error = json.parse(text) ? String("it has to be an object: {...}") : String::format("line %u: %s", json.error().line, json.error().message);
        return false;
    }
    const auto entities = [](Entity&, String&) {};
    const auto problem = [](const String& message) { NT_LOG_WARNING("Runtime", "%s: %s", kProjectFile, message.cStr()); };
    ComponentText::read(json.root(), [&](Fields& f) { settings.describe(f); }, nullptr, entities, problem);
    if (settings.firstScene.view().startsWith("@")) settings.firstScene = String(settings.firstScene.view().substr(1));
    if (!(settings.stepsPerSecond >= 1.0f && settings.stepsPerSecond <= 1000.0f)) settings.stepsPerSecond = 60.0f;
    if (settings.width < 16 || settings.height < 16) settings.width = 1600, settings.height = 900;
    return true;
}

String writeProject(const ProjectSettings& settings) {
    ProjectSettings copy = settings;
    if (!copy.firstScene.empty()) copy.firstScene = String("@") + copy.firstScene.view();
    String text;
    JsonWriter json(text, true);
    const ProjectSettings usual;
    ComponentText::write(json, [&](Fields& f) {
        f.defaults(usual, copy);
        copy.describe(f);
    }, [](Entity&, String&) {}, [](const String&) {});
    text.append('\n');
    return text;
}

bool loadProject(const char* package, const char* folder, ProjectSettings& settings) {
    String text, error;
    if (folder && platform::directoryExists(folder)) {
        if (platform::readTextFile(platform::pathJoin(folder, kProjectFile).cStr(), text) != platform::FileError::None) return false;
    } else {
#if NT_PLATFORM_WEB
        NT_UNUSED(package);
        return false; // not here yet
#else
        if (!package) return false;
        String program;
        platform::knownFolderPath(platform::KnownFolder::Executable, program);
        asset::Package files;
        if (!files.open(platform::pathJoin(program, package).cStr())) return false;
        const u32 index = files.find(asset::assetId(kProjectFile));
        Array<u8> data;
        if (index == asset::Package::kNotFound || !files.read(index, data)) return false;
        text = String(StringView(reinterpret_cast<const char*>(data.data()), data.size()));
#endif
    }
    if (readProject(text, settings, &error)) return true;
    NT_LOG_ERROR("Runtime", "%s: %s", kProjectFile, error.cStr());
    return false;
}

void configure(Engine& engine, const ProjectSettings& settings) {
    engine.setFixedStep(1.0 / static_cast<f64>(settings.stepsPerSecond));
    engine.setMaxOriginDistance(settings.maxOriginDistance);
    engine.physics().setGravity(settings.gravity);
    engine.physics2D().setGravity(settings.gravity2D);
}

void configure(EngineDesc& engine, const ProjectSettings& settings) {
    engine.fixedStep = 1.0 / static_cast<f64>(settings.stepsPerSecond);
    engine.maxOriginDistance = settings.maxOriginDistance;
    engine.physics.gravity = settings.gravity;
    engine.physics2D.gravity = settings.gravity2D;
}

bool SceneGame::onStart(Engine& engine) {
    m_begun = !startScene.empty();
    if (m_begun) engine.levels().change(startScene, {.fadeOut = 0.0f, .fadeIn = 0.0f});
    else m_settings = engine.assets().load<ProjectSettings>(kProjectFile);
    return true;
}

void SceneGame::onUpdate(Engine& engine, f64) {
    if (m_begun || m_settings.state() == asset::AssetState::Loading) return;
    m_begun = true;
    const ProjectSettings* settings = m_settings.get();
    if (!settings || settings->firstScene.empty()) {
        NT_LOG_ERROR("Runtime", "%s names no first scene", kProjectFile);
        return requestQuit(1);
    }
    configure(engine, *settings);
    engine.levels().change(settings->firstScene, {.fadeOut = 0.0f});
}

void SceneGame::onStop(Engine&) { m_settings.reset(); }

} // namespace nt::runtime
