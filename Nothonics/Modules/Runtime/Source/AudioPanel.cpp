#include <Nothonics/Core/Format.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/AudioPanel.h>

namespace nt::runtime {

void AudioPanel::draw(ui::Context& ui, audio::AudioSystem& audio) {
    if (!open) return;
    if (ui.beginWindow("Audio", {.position = position, .size = {480, 460}, .open = &open})) {
        const audio::AudioStats stats = audio.stats();
        ui.labelFormat("%u Hz, %u channels%s", audio.sampleRate(), audio.channels(), audio.hasDevice() ? "" : " (no output)");
        ui.labelFormat("%u of %u voices heard, mixer load %.1f%%, %u gaps in streams", stats.audible, stats.voices, static_cast<f64>(stats.load * 100.0f), stats.streamGaps);
        ui.heading("Buses");
        for (audio::BusId bus = 0; bus < audio.busCount(); ++bus) {
            ui.pushId(bus);
            const f32 widths[] = {90.0f, 1.0f, 150.0f, 70.0f};
            ui.row(widths);
            ui.label(audio.busName(bus));
            const f32 level = audio::toDecibels(audio.busPeak(bus));
            char text[24];
            if (level > -60.0f) formatString(text, sizeof(text), "%.0f dB", static_cast<f64>(level));
            else text[0] = '\0';
            ui.progress(clamp(level / 60.0f + 1.0f, 0.0f, 1.0f), text);
            f32 volume = audio.busVolume(bus);
            if (ui.slider("##volume", volume, 0.0f, 1.5f)) audio.setBusVolume(bus, volume);
            if (ui.checkbox("Mute", m_muted[bus])) audio.setBusMuted(bus, m_muted[bus]);
            ui.popId();
        }
        ui.heading("Voices");
        audio.listVoices(m_voices);
        const ui::TableColumn columns[] = {{"Bus"}, {"Time", 110.0f}, {"Loudness", 90.0f}, {"", 80.0f}};
        if (ui.beginTable("voices", columns, {.height = max(ui.remainingHeight() / ui.scale() - 36.0f, 60.0f)})) {
            const ui::RowRange rows = ui.beginRows(m_voices.size(), ui.tableRowHeight());
            for (u32 i = rows.begin; i < rows.end; ++i) {
                const audio::VoiceInfo& voice = m_voices[i];
                ui.tableRow();
                ui.tableCell();
                ui.label(audio.busName(voice.bus));
                ui.tableCell();
                ui.labelFormat("%.1f / %.1f s", voice.position, voice.length);
                ui.tableCell();
                if (voice.loudness > 0.0f) ui.labelFormat("%.0f dB", static_cast<f64>(audio::toDecibels(voice.loudness)));
                else ui.label("silent", ui.style().textDim);
                ui.tableCell();
                ui.label(voice.loop ? "loop" : voice.spatial ? "3D" : "", ui.style().textDim);
            }
            ui.endRows();
            ui.endTable();
        }
    }
    ui.endWindow();
}

} // namespace nt::runtime
