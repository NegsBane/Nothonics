#include <Game/AudioDemo.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Sounds.h>

namespace sandbox {

using namespace nt;
using namespace nt::packs::basics;
using namespace nt::audio;
using platform::Key;

namespace {
constexpr f32 kView = 24.0f; // meters from top to bottom
// The screen shows the ground: x to the right, y away from the viewer.
Vec3 onGround(Vec2 p) { return {p.x, 0.0f, -p.y}; }
// A wall from left to right
constexpr Vec2 kWallFrom{-7.0f, 4.0f}, kWallTo{1.0f, 4.0f};

bool wallBetween(Vec2 a, Vec2 b) {
    if ((a.y - kWallFrom.y) * (b.y - kWallFrom.y) >= 0.0f) return false;
    const f32 x = lerp(a.x, b.x, (kWallFrom.y - a.y) / (b.y - a.y));
    return x > kWallFrom.x && x < kWallTo.x;
}
} // namespace

bool AudioDemo::onStart(DemoContext&) {
    m_audio = makeUnique<AudioSystem>();
    if (!m_audio->initialize()) return false;
    AudioSystem& audio = *m_audio;
    m_effects = audio.createBus("Effects");
    m_speech = audio.createBus("Speech");
    m_musicBus = audio.createBus("Music");
    m_room = audio.createBus("Room");
    m_reverb = audio.addEffect(m_room, ReverbDesc{.decay = m_decay, .size = 1.2f, .wet = 1.0f, .dry = 0.0f});
    audio.duck(m_musicBus, m_speech, -9.0f, -32.0f);
    audio.setHeadData(measuredHead());

    m_sounds[kEngine] = makeEngine();
    m_sounds[kSpeech] = makeSpeech();
    m_sounds[kBell] = makePing(880.0f);
    for (u32 i = 0; i < 4; ++i) m_knocks.sounds.push(makeKnock(1.0f + 0.12f * static_cast<f32>(i), i + 1));
    m_knocks.volumeLow = 0.7f;
    m_knocks.pitchLow = 0.9f;
    m_knocks.pitchHigh = 1.1f;
    m_knocks.voice.bus = m_effects;
    m_knocks.voice.sendBus = m_room;
    m_knocks.voice.minDistance = 2.0f;
    for (u32 i = 0; i < kMusicLayers; ++i) m_track.layers.push(makeMusic(i));
    m_track.beatsPerMinute = 120.0f;
    m_track.volume = 0.5f;

    m_sources[kEngine].name = "Engine";
    m_sources[kSpeech].name = "Voice";
    m_sources[kSpeech].position = {-3.0f, 7.0f};
    m_sources[kBell].name = "Bell";
    m_sources[kBell].position = {6.0f, -4.0f};
    moveSources(0.0f);
    startSource(kEngine);
    startSource(kSpeech);
    m_music = makeUnique<MusicPlayer>(audio, m_musicBus);
    m_music->play(m_track);
    for (u32 i = 1; i < kMusicLayers; ++i) m_music->setLayer(i, m_layers[i] ? 1.0f : 0.0f, 0.0f);
    m_panel.open = true;
    m_panel.position = {16, 480}; // below the other window
    return true;
}

void AudioDemo::onStop(DemoContext&) {
    m_capture.close();
    m_radio = {};
    m_music.reset();
    m_audio.reset();
}

void AudioDemo::updateMicrophone() {
    if (m_time >= m_nextOutputs) { // devices come and go
        platform::audioOutputs(m_outputs);
        m_nextOutputs = m_time + 2.0;
    }
    if (m_microphone && !m_capture.isOpen()) {
        m_noMicrophone = !m_capture.open();
        m_microphone = !m_noMicrophone;
        if (m_microphone) {
            m_radio = LiveSound::create(1, m_capture.sampleRate(), 0.3f);
            m_radioVoice = m_audio->play(m_radio.sound(), {.bus = m_speech});
        }
    } else if (!m_microphone && m_capture.isOpen()) {
        m_capture.close();
        m_audio->stop(m_radioVoice);
    }
    m_capture.update();
    if (m_capture.refused()) m_microphone = false, m_noMicrophone = true;
    Array<u8> packet;
    while (m_capture.nextPacket(packet)) playVoicePacket(packet, m_radio);
}

void AudioDemo::startSource(u32 index) {
    Source& s = m_sources[index];
    VoiceDesc desc;
    desc.bus = index == kSpeech ? m_speech : m_effects;
    desc.loop = index != kBell;
    desc.volume = index == kEngine ? 0.5f : 0.9f;
    desc.spatial = true;
    desc.position = onGround(s.position);
    desc.velocity = onGround(s.velocity);
    desc.minDistance = 1.5f;
    desc.sendBus = m_room;
    desc.send = m_echo;
    s.voice = m_audio->play(m_sounds[index], desc);
}

void AudioDemo::moveSources(f32 dt) {
    // The engine drives in a circle, fast enough to hear the Doppler effect
    Source& engine = m_sources[kEngine];
    const f32 angle = static_cast<f32>(m_time) * 1.6f;
    engine.position = Vec2{cos(angle), sin(angle)} * 9.0f;
    engine.velocity = Vec2{-sin(angle), cos(angle)} * 9.0f * 1.6f;
    for (Source& s : m_sources) {
        const f32 target = wallBetween(s.position, m_listener) ? 1.0f : 0.0f;
        s.wall += (target - s.wall) * min(dt * 12.0f, 1.0f);
    }
}

void AudioDemo::onUpdate(DemoContext&, f64 deltaSeconds) {
    AudioSystem& audio = *m_audio;
    const f32 dt = static_cast<f32>(deltaSeconds);
    m_time += deltaSeconds;
    if (m_autorun > 0.0) { // a walk around the wall, everything on
        const f32 way = static_cast<f32>(min(m_time / m_autorun, 1.0));
        m_listener = {lerp(4.0f, -6.0f, way), 6.0f * sin(way * kTwoPi)};
        m_turn = way * 2.0f;
        m_headphones = way > 0.5f;
    }
    const Vec2 ahead{sin(m_turn), cos(m_turn)}, right{ahead.y, -ahead.x};
    const auto axis = [&](u32 plus, u32 minus) { return static_cast<f32>(m_keys[plus]) - static_cast<f32>(m_keys[minus]); };
    m_turn += axis(5, 4) * dt * 2.0f;
    m_listenerVelocity = (ahead * axis(0, 2) + right * axis(3, 1)) * 5.0f;
    m_listener += m_listenerVelocity * dt;
    moveSources(dt);
    audio.setHeadphones(m_headphones);
    audio.setListener({onGround(m_listener), onGround(m_listenerVelocity), Quat::fromAxisAngle({0, 1, 0}, -m_turn)});
    if (m_sources[kBell].on && m_time >= m_nextBell) {
        startSource(kBell);
        m_nextBell = m_time + 1.4;
    }
    for (Source& s : m_sources) {
        audio.setPosition(s.voice, onGround(s.position), onGround(s.velocity));
        audio.setOcclusion(s.voice, s.wall);
        audio.setSend(s.voice, m_echo);
    }
    m_knocks.voice.send = m_echo;
    updateMicrophone();
    m_music->update();
    audio.update(deltaSeconds);
    for (u32 i = 0; i + 1 < 120; ++i) m_history[i] = m_history[i + 1];
    m_history[119] = audio.busPeak(kMasterBus);
}

f32 AudioDemo::pixelsPerMeter(DemoContext& context) const { return static_cast<f32>(context.extent.height) / kView; }
Vec2 AudioDemo::toScreen(DemoContext& context, Vec2 world) const {
    const f32 s = pixelsPerMeter(context);
    return {static_cast<f32>(context.extent.width) * 0.5f + world.x * s, static_cast<f32>(context.extent.height) * 0.5f - world.y * s};
}

void AudioDemo::onEvent(DemoContext& context, const platform::Event& event) {
    using platform::EventType;
    const auto place = [&](i32 x, i32 y) {
        const f32 s = max(pixelsPerMeter(context), 1.0f);
        return Vec2{(static_cast<f32>(x) - static_cast<f32>(context.extent.width) * 0.5f) / s, (static_cast<f32>(context.extent.height) * 0.5f - static_cast<f32>(y)) / s};
    };
    switch (event.type) {
    case EventType::KeyDown:
    case EventType::KeyUp: {
        const Key keys[] = {Key::W, Key::A, Key::S, Key::D, Key::Q, Key::E};
        for (u32 i = 0; i < 6; ++i) {
            if (event.key.key == keys[i]) m_keys[i] = event.type == EventType::KeyDown;
        }
        if (event.type == EventType::KeyDown && event.key.key == Key::Space && !event.key.repeat) m_audio->playAt(m_knocks, onGround(m_listener + Vec2{sin(m_turn), cos(m_turn)} * 2.0f));
        break;
    }
    case EventType::MouseButtonDown:
        if (event.mouseButton.button == platform::MouseButton::Right) m_audio->playAt(m_knocks, onGround(place(event.mouseButton.x, event.mouseButton.y)));
        if (event.mouseButton.button != platform::MouseButton::Left) break;
        m_dragging = true;
        m_listener = place(event.mouseButton.x, event.mouseButton.y);
        break;
    case EventType::MouseButtonUp:
        if (event.mouseButton.button == platform::MouseButton::Left) m_dragging = false;
        break;
    case EventType::MouseMove:
        if (m_dragging) m_listener = place(event.mouseMove.x, event.mouseMove.y);
        break;
    case EventType::FocusLost:
        for (bool& key : m_keys) key = false;
        m_dragging = false;
        break;
    default: break;
    }
}

void AudioDemo::onRender(DemoContext&, rhi::CommandList*) {}

void AudioDemo::onUi(DemoContext& context, ui::Context& ui) {
    AudioSystem& audio = *m_audio;
    // The ground
    ui::DrawList& ground = ui.background();
    const f32 s = pixelsPerMeter(context);
    for (u32 ring = 1; ring < 5; ++ring) ground.box({toScreen(context, m_listener) - Vec2{s * 3.0f * static_cast<f32>(ring)}, toScreen(context, m_listener) + Vec2{s * 3.0f * static_cast<f32>(ring)}},
                                                    {.border = ui::Color::hex(0xFFFFFF, 26), .borderWidth = 1.5f, .radius = s * 3.0f * static_cast<f32>(ring)});
    ground.line(toScreen(context, kWallFrom), toScreen(context, kWallTo), ui::Color::hex(0xB0765A), s * 0.35f);
    const ui::TextStyle label{ui.fontFamily(), 15.0f * ui.scale()};
    for (const Source& source : m_sources) {
        const Vec2 at = toScreen(context, source.position);
        const bool heard = audio.isPlaying(source.voice);
        const ui::Color color = source.on ? (source.wall > 0.5f ? ui::Color::hex(0x9A8F6A) : ui::Color::hex(0xFFC857)) : ui::Color::hex(0x606878);
        if (heard && source.on) {
            const f32 wave = fract(static_cast<f32>(m_time) * 1.2f), radius = s * (0.4f + 1.4f * wave);
            ground.box({at - Vec2{radius}, at + Vec2{radius}}, {.border = ui::Color::hex(0xFFC857, static_cast<u8>(120.0f * (1.0f - wave))), .borderWidth = 2.0f, .radius = radius});
        }
        ground.circle(at, s * 0.4f, color);
        ground.text(at + Vec2{s * 0.6f, -8.0f * ui.scale()}, label, source.name, ui::Color::hex(0xD8DCE6));
    }
    const Vec2 me = toScreen(context, m_listener), nose = me + Vec2{sin(m_turn), -cos(m_turn)} * s * 0.9f;
    ground.line(me, nose, ui::Color::hex(0x6EA1FF), s * 0.18f);
    ground.circle(me, s * 0.45f, ui::Color::hex(0x4F8CFF));

    if (ui.beginWindow("Sound", {.position = {16, 16}, .size = {330, 0}})) {
        if (!audio.hasDevice()) ui.label("There is no audio output.", ui.style().warning);
        for (u32 i = 0; i < kSources; ++i) {
            if (!ui.checkbox(m_sources[i].name, m_sources[i].on)) continue;
            if (!m_sources[i].on) audio.stop(m_sources[i].voice, 0.1f);
            else if (i != kBell) startSource(i);
        }
        if (ui.primaryButton("Knock")) audio.playAt(m_knocks, onGround(m_listener + Vec2{sin(m_turn), cos(m_turn)} * 2.0f));
        ui.tooltip("Space, or a right click where it should knock");
        ui.toggle("Headphones", m_headphones);
        if (m_headphones && ui.toggle("Measured head", m_measured)) audio.setHeadData(m_measured ? measuredHead() : HeadData());
        Array<StringView> outputs;
        outputs.push("Default output");
        for (const platform::AudioDeviceInfo& d : m_outputs) outputs.push(d.name.empty() ? StringView("Unnamed") : d.name.view());
        m_output = min(m_output, outputs.size() - 1);
        if (ui.combo("Output", m_output, outputs)) audio.setOutput(m_output == 0 ? nullptr : m_outputs[m_output - 1].id.cStr());
        ui.toggle("Hear yourself", m_microphone);
        ui.tooltip("Your microphone, packed as for a network. Wear headphones, or it howls");
        if (m_microphone) ui.progress(m_capture.level(), m_capture.speaking() ? "Speaking" : "Silent");
        if (m_noMicrophone) ui.label("There is no microphone, or it is not allowed.", ui.style().warning);
        ui.slider("Echo", m_echo, 0.0f, 1.0f);
        if (ui.slider("Echo length", m_decay, 0.2f, 6.0f, "%.1f s")) audio.setEffect(m_reverb, ReverbDesc{.decay = m_decay, .size = 1.2f, .wet = 1.0f, .dry = 0.0f});
        if (ui.toggle("Under water", m_filtered)) {
            if (m_filtered) m_filter = audio.addEffect(kMasterBus, FilterDesc{.frequency = m_cutoff, .q = 1.2f});
            else audio.removeEffect(m_filter);
        }
        if (m_filtered && ui.slider("Depth", m_cutoff, 200.0f, 4000.0f, "%.0f Hz")) audio.setEffect(m_filter, FilterDesc{.frequency = m_cutoff, .q = 1.2f});
        ui.paragraph("Drag or WASD: walk. Q and E: turn. The wall muffles what is behind it, and music gives way to the voice.");
    }
    ui.endWindow();
    if (ui.beginWindow("Music", {.position = {16, 16}, .size = {330, 0}, .anchored = true, .anchor = {1, 0}})) {
        if (ui.toggle("Play", m_playMusic)) {
            if (m_playMusic) {
                m_music->play(m_track, 0.5f);
                for (u32 i = 1; i < kMusicLayers; ++i) m_music->setLayer(i, m_layers[i] ? 1.0f : 0.0f, 0.0f);
            } else {
                m_music->stop(0.8f);
            }
        }
        const StringView names[] = {"Pad", "Bass", "Melody", "Drums"};
        for (u32 i = 0; i < kMusicLayers; ++i) {
            if (i % 2) ui.sameLine(20);
            if (ui.checkbox(names[i], m_layers[i])) m_music->setLayer(i, m_layers[i] ? 1.0f : 0.0f, 0.6f);
        }
        ui.plotLines("Level", m_history, 0.0f, 1.0f);
        ui.checkbox("Mixer", m_panel.open);
        ui.sameLine(20);
        ui.labelFormat("Beat %u", static_cast<u32>(m_music->beat()) % 4 + 1);
    }
    ui.endWindow();
    m_panel.draw(ui, audio);
}

} // namespace sandbox
