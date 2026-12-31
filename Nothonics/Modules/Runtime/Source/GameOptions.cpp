#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/GameOptions.h>

namespace nt::runtime {

namespace {

// "motionBlur": "Motion blur"
String readable(StringView id) {
    String text;
    for (u32 i = 0; i < id.size(); ++i) {
        const char c = id[i];
        const bool capital = c >= 'A' && c <= 'Z', small = c >= 'a' && c <= 'z';
        if (i == 0) {
            text += small ? static_cast<char>(c - 'a' + 'A') : c;
        } else if (capital && !(id[i - 1] >= 'A' && id[i - 1] <= 'Z')) {
            if (id[i - 1] != ' ') text += ' ';
            const bool word = i + 1 >= id.size() || !(id[i + 1] >= 'A' && id[i + 1] <= 'Z');
            text += word ? static_cast<char>(c - 'A' + 'a') : c;
        } else {
            text += c;
        }
    }
    return text;
}

String textFor(const gameplay::Localization& texts, const String& key, StringView name) { return texts.has(key.view()) ? String(texts.get(key.view())) : readable(name); }

String idFor(StringView bus) { // "Sound Effects": "soundEffectsVolume"
    String id;
    bool start = false;
    for (const char c : bus) {
        const bool capital = c >= 'A' && c <= 'Z', small = c >= 'a' && c <= 'z';
        if (!capital && !small && !(c >= '0' && c <= '9')) {
            start = !id.empty();
            continue;
        }
        if (id.empty() && capital) id += static_cast<char>(c - 'A' + 'a');
        else id += start && small ? static_cast<char>(c - 'a' + 'A') : c;
        start = false;
    }
    return id + "Volume";
}

} // namespace

void addEngineOptions(gameplay::Options& options, Engine& engine, Game* game) {
    using namespace render;
    if (!engine.headless()) {
        RenderSettings& settings = engine.renderer().settings;
        RenderSettings* const s = &settings;
        options.toggle("vsync", "picture", rhi::vsync(engine.device()), [device = engine.device()](bool on) { rhi::setVsync(device, on); });
        options.slider("resolution", "picture", clamp(settings.renderScale, 0.5f, 1.0f), 0.5f, 1.0f, 0.05f, [s](f32 v) { s->renderScale = v; });
        const char* const styles[kArtStyles] = {"realistic", "anime", "pixelArt"};
        options.choice("artStyle", "picture", static_cast<u32>(settings.style), styles, [s](u32 i) { s->style = static_cast<ArtStyle>(i); });
        const char* const shadows[] = {"off", "low", "medium", "high"};
        const ShadowMode mode = settings.shadows == ShadowMode::Off ? ShadowMode::Maps : settings.shadows;
        const u32 level = settings.shadows == ShadowMode::Off ? 0u : settings.shadowMapSize <= 1024 ? 1u : settings.shadowMapSize <= 2048 ? 2u : 3u;
        options.choice("shadows", "picture", level, shadows, [s, mode](u32 i) {
            s->shadows = i == 0 ? ShadowMode::Off : mode;
            if (i > 0) s->shadowMapSize = 512u << i;
        });
        const AmbientOcclusionMode occlusion = settings.ambientOcclusion == AmbientOcclusionMode::Off ? AmbientOcclusionMode::ScreenSpace : settings.ambientOcclusion;
        options.toggle("ambientOcclusion", "picture", settings.ambientOcclusion != AmbientOcclusionMode::Off, [s, occlusion](bool on) { s->ambientOcclusion = on ? occlusion : AmbientOcclusionMode::Off; });
        const ReflectionMode reflections = settings.reflections == ReflectionMode::Off ? ReflectionMode::ScreenSpace : settings.reflections;
        options.toggle("reflections", "picture", settings.reflections != ReflectionMode::Off, [s, reflections](bool on) { s->reflections = on ? reflections : ReflectionMode::Off; });
        options.toggle("bloom", "picture", settings.bloom, [s](bool on) { s->bloom = on; });
        options.toggle("motionBlur", "picture", settings.motionBlur, [s](bool on) { s->motionBlur = on; });
        const f32 exposure = settings.exposureCompensation;
        options.slider("brightness", "picture", 0.0f, -2.0f, 2.0f, 0.1f, [s, exposure](f32 v) { s->exposureCompensation = exposure + v; });
    }

    audio::AudioSystem* const audio = &engine.audio();
    options.slider("volume", "sound", min(audio->busVolume(audio::kMasterBus), 1.0f), 0.0f, 1.0f, 0.05f, [audio](f32 v) { audio->setBusVolume(audio::kMasterBus, v); });
    for (audio::BusId bus = 1; bus < audio->busCount(); ++bus) {
        const String id = idFor(audio->busName(bus));
        if (!options.find(id.view())) options.slider(id.view(), "sound", min(audio->busVolume(bus), 1.0f), 0.0f, 1.0f, 0.05f, [audio, bus](f32 v) { audio->setBusVolume(bus, v); });
    }

    Array<String> languages;
    engine.textLanguages(languages);
    if (languages.size() > 1) {
        Array<const char*> names;
        names.push("system");
        for (const String& language : languages) names.push(language.cStr());
        options.choice("language", "interface", 0, names.span(), [e = &engine, o = &options](u32 i) { e->setLanguage(i == 0 ? StringView() : o->find("language")->choices[i].view()); });
    }
    if (game) options.slider("interfaceSize", "interface", clamp(game->uiScale, 0.75f, 2.0f), 0.75f, 2.0f, 0.05f, [game](f32 v) { game->uiScale = v; });
    ui::Subtitles* const subtitles = &engine.subtitles();
    options.toggle("subtitles", "interface", subtitles->enabled, [subtitles](bool on) { subtitles->enabled = on; });
    options.slider("subtitleSize", "interface", clamp(subtitles->size, 14.0f, 60.0f), 14.0f, 60.0f, 1.0f, [subtitles](f32 v) { subtitles->size = v; });
    options.toggle("captions", "interface", subtitles->captions, [subtitles](bool on) { subtitles->captions = on; });
    if (!engine.headless()) {
        const char* const visions[] = {"normal", "protanopia", "deuteranopia", "tritanopia"};
        options.choice("colorVision", "interface", static_cast<u32>(engine.colorFilter().vision), visions, [filter = &engine.colorFilter()](u32 i) { filter->vision = static_cast<ColorVision>(i); });
    }
}

bool drawOptions(ui::Context& ui, gameplay::Options& options, const gameplay::Localization& texts) {
    Array<const String*> groups;
    for (u32 i = 0; i < options.count(); ++i) {
        const gameplay::Option& o = options.at(i);
        bool known = !o.visible;
        for (const String* group : groups) known = known || *group == o.group;
        if (!known) groups.push(&o.group);
    }
    bool changed = false, restart = false;
    if (!ui.beginTabs("options")) return false;
    for (const String* group : groups) {
        ui.pushId(group->view());
        const bool open = ui.tab(textFor(texts, String("options.") + group->view(), group->view()).view());
        for (u32 i = 0; open && i < options.count(); ++i) {
            const gameplay::Option& o = options.at(i);
            if (!o.visible || o.group != *group) continue;
            const String key = String("options.") + o.id.view(), label = textFor(texts, key, o.id.view());
            f32 value = o.value;
            switch (o.kind) {
            case gameplay::OptionKind::Toggle: {
                bool on = value != 0.0f;
                if (ui.toggle(label.view(), on)) value = on ? 1.0f : 0.0f;
                break;
            }
            case gameplay::OptionKind::Slider: {
                const f32 step = o.step;
                ui.slider(label.view(), value, o.low, o.high, step >= 1.0f ? "%.0f" : step >= 0.1f ? "%.1f" : "%.2f");
                break;
            }
            case gameplay::OptionKind::Choice: {
                Array<String> names;
                Array<StringView> views;
                for (const String& choice : o.choices) names.push(textFor(texts, key + "." + choice.view(), choice.view()));
                for (const String& name : names) views.push(name.view());
                u32 index = static_cast<u32>(value);
                if (ui.combo(label.view(), index, views.span())) value = static_cast<f32>(index);
                break;
            }
            }
            if (value != o.value) {
                const f32 before = o.value;
                options.set(o.id.view(), value);
                changed = changed || o.value != before;
            }
            restart = restart || (o.restart && o.value != o.standard);
        }
        if (open) {
            ui.space(6.0f);
            if (ui.button(textFor(texts, "options.reset", "Reset").view())) {
                options.reset(group->view());
                changed = true;
            }
        }
        ui.popId();
    }
    ui.endTabs();
    if (restart) ui.paragraph(textFor(texts, "options.restart", "Some changes show after the next start").view());
    return changed;
}

} // namespace nt::runtime
