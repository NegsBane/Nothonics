#pragma once

#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/UI/Context.h>

namespace nt::runtime {

// A window for developers: the buses with their levels and volumes, and what plays.
class AudioPanel {
public:
    bool open = false;
    Vec2 position{60, 160}; // where it opens
    void draw(ui::Context& ui, audio::AudioSystem& audio);

private:
    Array<audio::VoiceInfo> m_voices;
    bool m_muted[32] = {};
};

} // namespace nt::runtime
