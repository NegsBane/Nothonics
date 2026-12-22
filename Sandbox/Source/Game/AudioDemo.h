#pragma once

#include <Game/Demo.h>

#include <Nothonics/Audio/Music.h>
#include <Nothonics/Audio/VoiceCapture.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Platform/Audio.h>
#include <Nothonics/Runtime/AudioPanel.h>

namespace sandbox {

// Sound, seen from above: sources around a listener, with walls, echo and headphones; music in layers; the mixer's buses.
// Click or drag to move the listener, WASD to walk, Q and E to turn. The buttons do the rest.
class AudioDemo final : public Demo {
public:
    bool onStart(DemoContext& context) override;
    void onStop(DemoContext& context) override;
    void onEvent(DemoContext& context, const nt::platform::Event& event) override;
    void onUpdate(DemoContext& context, nt::f64 deltaSeconds) override;
    void onRender(DemoContext& context, nt::rhi::CommandList* commands) override;
    void onUi(DemoContext& context, nt::ui::Context& ui) override;
    void setAutorun(nt::u32 seconds) override { m_autorun = static_cast<nt::f64>(seconds); }

private:
    struct Source {
        const char* name = "";
        nt::Vec2 position{}, velocity{};
        nt::audio::VoiceId voice;
        bool on = true;
        nt::f32 wall = 0.0f; // 1: behind it
    };
    enum : nt::u32 { kEngine, kSpeech, kBell, kSources };

    void startSource(nt::u32 index);
    void moveSources(nt::f32 dt);
    nt::Vec2 toScreen(DemoContext& context, nt::Vec2 world) const;
    nt::f32 pixelsPerMeter(DemoContext& context) const;

    nt::UniquePtr<nt::audio::AudioSystem> m_audio;
    nt::UniquePtr<nt::audio::MusicPlayer> m_music;
    nt::audio::BusId m_effects = 0, m_speech = 0, m_musicBus = 0, m_room = 0;
    nt::audio::EffectId m_reverb, m_filter;
    nt::audio::Sound m_sounds[kSources];
    nt::audio::SoundEvent m_knocks;
    nt::audio::Track m_track;
    Source m_sources[kSources];

    nt::Vec2 m_listener{0, 0}, m_listenerVelocity{};
    nt::f32 m_turn = 0.0f; // clockwise from the top of the screen
    nt::runtime::AudioPanel m_panel;
    bool m_keys[6] = {}; // W A S D Q E
    bool m_dragging = false;
    // The microphone, sent through packets as if over a network
    void updateMicrophone();
    nt::audio::VoiceCapture m_capture;
    nt::audio::LiveSound m_radio;
    nt::audio::VoiceId m_radioVoice;
    nt::Array<nt::platform::AudioDeviceInfo> m_outputs;
    nt::f64 m_nextOutputs = 0.0;
    nt::u32 m_output = 0; // 0: the default one
    bool m_microphone = false, m_noMicrophone = false, m_measured = true;

    bool m_headphones = false, m_filtered = false, m_playMusic = true;
    bool m_layers[4] = {true, true, false, false};
    nt::f32 m_echo = 0.35f, m_cutoff = 800.0f, m_decay = 1.8f;
    nt::f32 m_history[120] = {};
    nt::f64 m_time = 0.0, m_autorun = 0.0, m_nextBell = 0.5;
};

} // namespace sandbox
