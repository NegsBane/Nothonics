#include <Game/AnimationDemo.h>

#include <Game/AudioDemo.h>
#include <Game/BestiaryDemo.h>
#include <Game/BroadsideDemo.h>
#include <Game/CapesDemo.h>
#include <Game/CharacterDemo.h>
#include <Game/CreatorDemo.h>
#include <Game/Demo.h>
#include <Game/DuelDemo.h>
#include <Game/DungeonDemo.h>
#include <Game/GalleryDemo.h>
#include <Game/GravityDemo.h>
#include <Game/InputDemo.h>
#include <Game/InterfaceDemo.h>
#include <Game/IslandDemo.h>
#include <Game/LanternGame.h>
#include <Game/NavigationDemo.h>
#include <Game/NetworkDemo.h>
#include <Game/ParticleDemo.h>
#include <Game/PartyDemo.h>
#include <Game/PeopleDemo.h>
#include <Game/PhysicsDemo.h>
#include <Game/PlatformDemo.h>
#include <Game/RagdollDemo.h>
#include <Game/RangerDemo.h>
#include <Game/RenderingDemo.h>
#include <Game/SkywardGame.h>
#include <Game/SpriteDemo.h>
#include <Game/SwarmDemo.h>
#include <Game/TerrainDemo.h>
#include <Game/VehicleDemo.h>

#include <Nothonics/Core/StringView.h>

namespace sandbox {

// Add new demos here, next to the others of their group; they appear in the selector in this order.
nt::Span<const DemoInfo> demos() {
    static constexpr const char* kGames = "Games";
    static constexpr const char* kMotion = "Physics and movement";
    static constexpr const char* kWorlds = "Worlds and graphics";
    static constexpr const char* kSystem = "Interface, sound and system";
    static const DemoInfo kDemos[] = {
        makeDemoInfo<DuelDemo>(kGames, "Duel", "A fight with sword and shield, with hit boxes for every part of the body",
                              "Two fighters with swords and shields. Blades really have to touch something: a shield, the other blade, or one of the 14 parts of a body, each with a hit box around its bones. Nothing passes through anything."),
        makeDemoInfo<DungeonDemo>(kGames, "Dungeon", "A knight smashes a dungeon to pieces: crates, vases, walls and machines",
                              "Nearly everything in this dungeon can be smashed. Things lose parts with every blow and go to pieces after a few. Some hold others: a winch holds the chandelier, and gears hold the gate."),
        makeDemoInfo<PartyDemo>(kGames, "Party", "Four friends against goblins, wolves and a dragon",
                              "The player leads one of four friends in a camp in a clearing; the other three fight by themselves, and a horse waits to be ridden. Whatever comes, comes at all of them. People and animals are dressed and shaped from the Models pack, and people move as they were recorded."),
        makeDemoInfo<HallsDemo>(kGames, "Halls", "The four friends in a dungeon of cells",
                              "The same four friends in rooms and corridors built from a plan of cells: corridors wide enough for three side by side, and doors for two."),
        makeDemoInfo<TownDemo>(kGames, "Town", "A town of cells, with houses to walk into and a horse",
                              "A town built from the same kind of plan, with houses to walk into, one of them built as a whole with its rooms and furniture, and a horse to ride."),
        makeDemoInfo<LandDemo>(kGames, "Land", "Open country without an end, in rolling chunks",
                              "Open country under the sky that goes on as far as the party goes: the land is made around them in chunks, and falls away behind them. Birds, deer and hares live in it, and keep away from the fight."),
        makeDemoInfo<BroadsideDemo>(kGames, "Broadside", "Pirates: sail by the wind, aim the cannons, and sink the other ship",
                              "Two ships and an island. Walk around on your ship, take the wheel, set the sails and man the cannons; the other ship defends itself. Ships float, sail, break, flood and sink. They are put together from the planks, masts and fittings of the Models pack."),
        makeDemoInfo<RangerDemo>(kGames, "Ranger", "An archer in an old forest: hit what stands, what swings and what slides",
                              "A ranger with a bow in a clearing of an old forest: targets that stand, swing and slide along, and things to shoot to pieces. Arrows fly in an arc, are moved by the wind, and stay in what they hit."),
        makeDemoInfo<SkywardGame>(kGames, "Skyward", "A small 3D game: collect the crystals of three groups of floating islands",
                              "A whole small game, from the title to the end. The portal at the end of each group of islands opens when all of its crystals are found. Spiked balls roll around, and towers shoot at those who come near."),
        makeDemoInfo<LanternGame>(kGames, "Lantern", "A small 2D game: through hills, dusk and a dark cave, with slimes in the way",
                              "A whole small game in 2D, from the title to the end: run and jump through three places to the door, collect coins, jump onto slimes, and keep the best time."),
        makeDemoInfo<PhysicsDemo>(kMotion, "Physics", "Shapes, joints, stacks and rays: take things with the mouse, and knock them over",
                              "A playground for the physics: every kind of shape and joint, stacks to knock over, and rays that ask what is there. The mouse takes things and drags them along."),
        makeDemoInfo<CharacterDemo>(kMotion, "Character", "Walk, run, jump and crouch over stairs, slopes and moving platforms",
                              "A course of stairs, slopes, moving platforms and things to push, seen over the shoulder or through the eyes."),
        makeDemoInfo<CapesDemo>(kMotion, "Capes", "Capes that fly and stir in the wind: many cuts and designs, or your own",
                              "Somebody with a cape to walk, run and jump around in, or to stand in the wind with. There are many cuts and many things painted on them; drop any picture onto the window to wear it."),
        makeDemoInfo<BestiaryDemo>(kMotion, "Bestiary", "People, beasts and monsters, each from a few words",
                              "People of many kinds and clothes, and animals and monsters. A few words say what each of them is: the Models pack dresses and shapes them by these words, and the engine can grow them from the same words by itself."),
        makeDemoInfo<PeopleDemo>(kMotion, "People", "Women and men of eight races, each with a body and a face of their own",
                              "People who were put together in a character creator: a file says what makes each of them different from the usual one of their race."),
        makeDemoInfo<CreatorDemo>(kMotion, "Creator", "A character creator: race, body, face, hair, skin and hundreds of other things to change",
                              "Somebody of one of eight races, with all that can be changed about them. The panel is made from the catalog that games take, change and add to. Drag turns the camera, the right button moves it, and the wheel comes closer; it goes by itself to what is being changed. Random makes somebody else and leaves alone what is locked. Save and Load keep one person."),
        makeDemoInfo<VehicleDemo>(kMotion, "Vehicle", "Two cars with springs, gears and tires that slide, over ramps and through boxes",
                              "A car on springs with an engine, gears and tires that slide, on a ground with ramps, bumps, cones and boxes."),
        makeDemoInfo<RagdollDemo>(kMotion, "Ragdoll", "People who fall, cloth that catches them, a flag in the wind, and jelly",
                              "People who fall, limp or trying to stand, cloth that they fall onto, a flag in the wind, and things that are soft."),
        makeDemoInfo<GravityDemo>(kMotion, "Gravity", "Free fall on the Moon, Mars, Earth and Jupiter, timed against theory",
                              "The same ball is dropped on the Moon, Mars, Earth and Jupiter at the same moment. Each lane has gravity from the mass and radius of its world, and shows the time it measured beside the time that theory gives. Space drops, R starts over, Up and Down change the height, B lets the balls bounce."),
        makeDemoInfo<AnimationDemo>(kMotion, "Animation", "Clips, blending, a state machine, gestures and inverse kinematics",
                              "How poses come about: mixed from clips, chosen by a state machine, with gestures on top, and bent so that feet, hands and eyes are where they should be."),
        makeDemoInfo<NavigationDemo>(kMotion, "Navigation", "A crowd that finds its way, and guards who see, hear, chase and search",
                              "People who find their way through a yard and around each other, and guards who see, hear, chase and search."),
        makeDemoInfo<RenderingDemo>(kWorlds, "Rendering", "Materials, lights, shadows, reflections and quality settings in 3D",
                              "A courtyard that shows what the renderer does: materials from smooth to rough, textures with relief, glass, glowing things, sun and lamps with shadows, reflections, sparks and falling crates. 1 to 4 choose the quality, T the time of day, L the lamps, F forward or deferred drawing, G drops the crates again, Space pauses, H hides the panel."),
        makeDemoInfo<IslandDemo>(kWorlds, "Island", "A level made of files: scenes, prefabs, models, materials, shaders and terrain",
                              "A level that is made of files alone. While the Sandbox is developed it reads them as they are and shows changes at once. Space throws a crate, R starts over."),
        makeDemoInfo<TerrainDemo>(kWorlds, "Terrain", "An island worn by rain, with grass, trees and the sea: shape it with the mouse",
                              "An island made of noise and worn by rain, with grass, trees and the sea around it. The mouse shapes the ground."),
        makeDemoInfo<GalleryDemo>(kWorlds, "Gallery", "The models of the asset packs, one by one, to look at from all sides",
                              "Choose a pack and one of its groups, go through its models and their versions, and look at each from all sides: drag turns the camera, the wheel comes closer, the right button moves, a double click puts the view back. Models has hundreds of kinds from files, from rings to castles, and buildings also with their rooms; Medieval, Seafaring and Nature show what their code builds. A grid and a figure of 1.8 m give the scale. Up and Down choose a model, Left and Right a version, Tab a group; typing finds a name."),
        makeDemoInfo<ParticleDemo>(kWorlds, "Particles", "Fire, smoke, magic, explosions and fireworks, and a fountain on the GPU",
                              "Fire, smoke, magic and explosions made of several emitters each, and fountains and snow of very many particles on the GPU."),
        makeDemoInfo<SpriteDemo>(kWorlds, "Sprites", "Physics in 2D with sprites, tiles, joints, and lamps that throw shadows",
                              "Physics in 2D: things to throw around, a cart, a bridge and a wheel that turns, drawn with sprites and tiles, by day or by the light of lamps."),
        makeDemoInfo<SwarmDemo>(kWorlds, "Entities", "Hundreds of thousands of entities that move, are born and die",
                              "How many things the engine can keep moving: entities by the hundred thousand, on all threads of the processor."),
        makeDemoInfo<InterfaceDemo>(kSystem, "Interface", "Windows, widgets, text, tables and themes of the user interface",
                              "Every widget, text, long lists, themes and sizes, and a game's display over a playing field. Mouse, touch, keyboard (Tab, arrows, Enter) and gamepad all work."),
        makeDemoInfo<AudioDemo>(kSystem, "Audio", "Sounds around you, echo, headphones, and music in layers",
                              "Sound, seen from above: sources around a listener, with walls, echo and headphones; music in layers; the buses of the mixer. Click or drag to move the listener, WASD to walk, Q and E to turn."),
        makeDemoInfo<InputDemo>(kSystem, "Controls", "Choose the keys and buttons for everything, and keep them",
                              "Which key does what: change it, see what is used twice, and keep it for the next time. A small ship shows that it works."),
        makeDemoInfo<NetworkDemo>(kSystem, "Networking", "A game for several players, over a network as bad as you like",
                              "A small game for several players, with a server inside this program behind a network that can be made as bad as you like, for others in the same network, or with another computer."),
        makeDemoInfo<PlatformDemo>(kSystem, "Platform", "Live input, window, audio and system state, for checking devices by hand",
                              "What the engine sees of the computer, live: the window, keyboard, mouse, touch, gamepads, text input, the clipboard, audio output, and processor, memory and power. F1 to F9 try things out: text input, copy and paste, the cursor, fullscreen, a test tone and gamepad rumble."),
    };
    return kDemos;
}

nt::u32 findDemo(nt::StringView name) {
    const nt::Span<const DemoInfo> all = demos();
    for (nt::u32 i = 0; i < all.size(); ++i) {
        if (nt::StringView(all[i].name).equalsIgnoreCase(name)) {
            return i;
        }
    }
    return nt::kMaxU32;
}

} // namespace sandbox
