#pragma once

// The options that most games have, and a menu for all of a game's options.
//
//   gameplay::Options options;
//   addEngineOptions(options, engine, &game);       // after the sound buses and the text files
//   options.toggle("invertY", "controls", false, [&](bool on) { invert = on; });
//   options.load();
//   in onUi: if (ui.beginWindow("Settings")) { drawOptions(ui, options, engine.texts()); ui.endWindow(); }
//   when it closes: options.save();
//
// The menu shows the texts "options.<id>", "options.<group>" and, for a choice, "options.<id>.<choice>". Without them it makes
// do with the names: "motionBlur" is "Motion blur".

#include <Nothonics/Gameplay/Options.h>
#include <Nothonics/Runtime/Game.h>

namespace nt::runtime {

// picture:   vsync, resolution, artStyle, shadows, ambientOcclusion, reflections, bloom, motionBlur, brightness
// sound:     volume, and <bus>Volume for each bus there is: "musicVolume" for "Music"
// interface: language (if there is more than one), interfaceSize (with `game`), subtitles, subtitleSize, captions, colorVision
// What the game has set until now is the standard. The options must not be used after the engine has gone.
void addEngineOptions(gameplay::Options& options, Engine& engine, Game* game = nullptr);

// Tabs with the groups, and a button that sets the open one to its standard. True when something has been changed.
bool drawOptions(ui::Context& ui, gameplay::Options& options, const gameplay::Localization& texts);

} // namespace nt::runtime
