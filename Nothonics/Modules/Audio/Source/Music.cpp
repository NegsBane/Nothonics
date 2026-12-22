#include <Nothonics/Audio/Music.h>

namespace nt::audio {

namespace {
constexpr f64 kLead = 0.06; // seconds: starts are announced this early, so that all layers begin at the same sample
}

u64 MusicPlayer::nextChange(MusicChange change) const {
    const f64 rate = static_cast<f64>(m_audio.sampleRate());
    const u64 soonest = m_audio.time() + static_cast<u64>(kLead * rate);
    if (change == MusicChange::Now || m_layers.empty() || m_beatsPerMinute <= 0.0f || soonest <= m_start) return soonest;
    const f64 unit = rate * 60.0 / static_cast<f64>(m_beatsPerMinute) * (change == MusicChange::NextBar ? m_beatsPerBar : 1);
    return m_start + static_cast<u64>(ceil(static_cast<f64>(soonest - m_start) / unit) * unit + 0.5);
}

void MusicPlayer::play(const Track& track, f32 fadeSeconds, MusicChange change) {
    const u64 start = nextChange(change);
    // What was about to leave has to go now
    for (const VoiceId voice : m_leaving) m_audio.stop(voice, m_leaveFade);
    m_leaving.clear();
    for (const Layer& layer : m_layers) m_leaving.push(layer.voice);
    m_leaveAt = start;
    m_leaveFade = max(fadeSeconds, 0.01f);
    m_layers.clear();
    m_start = start;
    m_volume = track.volume;
    m_beatsPerMinute = track.beatsPerMinute;
    m_beatsPerBar = max(track.beatsPerBar, 1u);
    for (u32 i = 0; i < track.layers.size(); ++i) {
        VoiceDesc desc;
        desc.bus = m_bus;
        desc.volume = i == 0 ? track.volume : 0.0f;
        desc.loop = track.loop;
        desc.priority = 1000; // never dropped for effects
        desc.fadeIn = m_leaving.empty() ? 0.0f : fadeSeconds;
        desc.startTime = start;
        const VoiceId voice = m_audio.play(track.layers[i], desc);
        if (voice.valid()) m_layers.push({voice, i == 0 ? 1.0f : 0.0f});
    }
}

void MusicPlayer::stop(f32 fadeSeconds) {
    for (const Layer& layer : m_layers) m_audio.stop(layer.voice, fadeSeconds);
    for (const VoiceId voice : m_leaving) m_audio.stop(voice, fadeSeconds);
    m_layers.clear();
    m_leaving.clear();
}

void MusicPlayer::setLayer(u32 layer, f32 volume, f32 fadeSeconds) {
    if (layer >= m_layers.size()) return;
    m_layers[layer].volume = volume;
    m_audio.setVolume(m_layers[layer].voice, volume * m_volume, fadeSeconds);
}

void MusicPlayer::setPaused(bool paused) {
    for (const Layer& layer : m_layers) m_audio.setPaused(layer.voice, paused);
    for (const VoiceId voice : m_leaving) m_audio.setPaused(voice, paused);
}

void MusicPlayer::update() {
    if (!m_leaving.empty() && m_audio.time() >= m_leaveAt) {
        for (const VoiceId voice : m_leaving) m_audio.stop(voice, m_leaveFade);
        m_leaving.clear();
    }
    bool any = false;
    for (const Layer& layer : m_layers) any |= m_audio.isPlaying(layer.voice);
    if (!any) m_layers.clear(); // the track is over
}

f64 MusicPlayer::beat() const {
    const u64 now = m_audio.time();
    if (m_layers.empty() || now < m_start) return 0.0;
    return static_cast<f64>(now - m_start) / static_cast<f64>(m_audio.sampleRate()) * static_cast<f64>(m_beatsPerMinute) / 60.0;
}

} // namespace nt::audio
