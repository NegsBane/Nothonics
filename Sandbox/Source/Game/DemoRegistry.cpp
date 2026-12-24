#include <Game/AnimationDemo.h>

#include <Game/AudioDemo.h>
#include <Game/BestiaryDemo.h>
#include <Game/BroadsideDemo.h>
#include <Game/CapesDemo.h>
#include <Game/CharacterDemo.h>
#include <Game/Demo.h>
#include <Game/DuelDemo.h>
#include <Game/DungeonDemo.h>
#include <Game/GravityDemo.h>
#include <Game/InputDemo.h>
#include <Game/InterfaceDemo.h>
#include <Game/IslandDemo.h>
#include <Game/LanternGame.h>
#include <Game/NavigationDemo.h>
#include <Game/NetworkDemo.h>
#include <Game/ParticleDemo.h>
#include <Game/PartyDemo.h>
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
        makeDemoInfo<DuelDemo>(kGames, "Duel", "A fight with sword and shield, with hit boxes for every part of the body"),
        makeDemoInfo<DungeonDemo>(kGames, "Dungeon", "A knight smashes a dungeon to pieces: crates, vases, walls and machines"),
        makeDemoInfo<PartyDemo>(kGames, "Party", "Four friends against goblins, wolves and a dragon: lead one, or another one, or ride"),
        makeDemoInfo<HallsDemo>(kGames, "Halls", "The four friends below the earth: corridors for three side by side, doors, water, things that break"),
        makeDemoInfo<TownDemo>(kGames, "Town", "The four friends in a town made of cells: houses with roofs that open, a horse, uninvited guests"),
        makeDemoInfo<LandDemo>(kGames, "Land", "Open country without an end: it is made ahead of the friends, and goes behind them"),
        makeDemoInfo<BroadsideDemo>(kGames, "Broadside", "Pirates: sail by the wind, aim the cannons, and sink the other ship"),
        makeDemoInfo<RangerDemo>(kGames, "Ranger", "An archer in an old forest: hit what stands, what swings and what slides"),
        makeDemoInfo<SkywardGame>(kGames, "Skyward", "A small 3D game: collect the crystals of three groups of floating islands"),
        makeDemoInfo<LanternGame>(kGames, "Lantern", "A small 2D game: through hills, dusk and a dark cave, with slimes in the way"),
        makeDemoInfo<PhysicsDemo>(kMotion, "Physics", "Shapes, joints, stacks and rays: take things with the mouse, and knock them over"),
        makeDemoInfo<CharacterDemo>(kMotion, "Character", "Walk, run, jump and crouch over stairs, slopes and moving platforms"),
        makeDemoInfo<CapesDemo>(kMotion, "Capes", "Capes that fly and stir in the wind: many cuts and designs, or your own"),
        makeDemoInfo<BestiaryDemo>(kMotion, "Bestiary", "People of many kinds and clothes, beasts and monsters, grown from a few words"),
        makeDemoInfo<VehicleDemo>(kMotion, "Vehicle", "Two cars with springs, gears and tires that slide, over ramps and through boxes"),
        makeDemoInfo<RagdollDemo>(kMotion, "Ragdoll", "People who fall, cloth that catches them, a flag in the wind, and jelly"),
        makeDemoInfo<GravityDemo>(kMotion, "Gravity", "Free fall on the Moon, Mars, Earth and Jupiter, timed against theory"),
        makeDemoInfo<AnimationDemo>(kMotion, "Animation", "Clips, blending, a state machine, gestures and inverse kinematics"),
        makeDemoInfo<NavigationDemo>(kMotion, "Navigation", "A crowd that finds its way, and guards who see, hear, chase and search"),
        makeDemoInfo<RenderingDemo>(kWorlds, "Rendering", "Materials, lights, shadows, reflections and quality settings in 3D"),
        makeDemoInfo<IslandDemo>(kWorlds, "Island", "A level made of files: scenes, prefabs, models, materials, shaders and terrain"),
        makeDemoInfo<TerrainDemo>(kWorlds, "Terrain", "An island worn by rain, with grass, trees and the sea: shape it with the mouse"),
        makeDemoInfo<ParticleDemo>(kWorlds, "Particles", "Fire, smoke, magic, explosions and fireworks, and a fountain on the GPU"),
        makeDemoInfo<SpriteDemo>(kWorlds, "Sprites", "Physics in 2D with sprites, tiles, joints, and lamps that throw shadows"),
        makeDemoInfo<SwarmDemo>(kWorlds, "Entities", "Hundreds of thousands of entities that move, are born and die"),
        makeDemoInfo<InterfaceDemo>(kSystem, "Interface", "Windows, widgets, text, tables and themes of the user interface"),
        makeDemoInfo<AudioDemo>(kSystem, "Audio", "Sounds around you, echo, headphones, and music in layers"),
        makeDemoInfo<InputDemo>(kSystem, "Controls", "Choose the keys and buttons for everything, and keep them"),
        makeDemoInfo<NetworkDemo>(kSystem, "Networking", "A game for several players, over a network as bad as you like"),
        makeDemoInfo<PlatformDemo>(kSystem, "Platform", "Live input, window, audio and system state, for checking devices by hand"),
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
