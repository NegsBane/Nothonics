#pragma once

// Cutscenes as text: .cutscene files, and the component that plays one.
//
//   {"actors": [
//       {"name": "Door", "position": [[1, [0, 0, 0]], [2, [1, 0, 0], "SineInOut"]], "rotation": [[1, [0, 0, 0]], [2, [0, 90, 0]]]},
//       {"name": "Hero", "clips": [{"start": 0.5, "clip": "@Animations/Walk.clip", "length": 4}]},
//       {"name": "Hall/Lamp", "properties": [{"component": "Light", "member": "intensity", "keys": [[0, 100], [1, 400]]}]},
//       {"name": "Wide"}, {"name": "Close"}],
//    "shots": [{"start": 0, "camera": "Wide"}, {"start": 3, "camera": "Close", "glide": 1, "aim": "Hero", "aimOffset": [0, 1.6, 0]}],
//    "sounds": [{"start": 1, "sound": "@Sounds/Creak.ogg", "actor": "Door"}],
//    "events": [{"time": 2, "name": "doorOpen"}],
//    "subtitles": [{"start": 0.5, "end": 3, "speaker": "Guard", "text": "Who goes there?"}],
//    "editScene": "Levels/Hall.scene"}
//
// An actor is the entity with that name near the one with the component; "Hall/Lamp" is Lamp below Hall. Keys are
// [seconds, value, how it gets there], relative to the entity with the component, rotations in degrees as in scenes.
// The editor shows the cutscene in the "editScene"; games do not need it.

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Math/Ease.h>
#include <Nothonics/Runtime/Cutscene.h>
#include <Nothonics/Runtime/Fields.h>

namespace nt::runtime {

struct CutsceneFile {
    static constexpr u32 kNobody = Cutscene::kNobody;
    struct Key {
        f32 time = 0.0f;
        Vec4 value{};
        Ease ease = Ease::Linear; // from the key before to this one
    };
    struct Keys { // by time
        Array<Key> keys;
        bool empty() const { return keys.empty(); }
        Vec4 at(f32 time) const; // the ends hold
        // Puts one there, or changes the one that is there. Returns its number.
        u32 set(f32 time, Vec4 value, Ease ease = Ease::Linear);
    };
    struct Clip {
        f32 start = 0.0f;
        String clip; // "@Animations/Walk.clip"
        Cutscene::ClipDesc desc;
    };
    struct Property {
        String component, member; // "Light", "intensity"; "group.member" for one in a group
        u32 parts = 1;            // of the values: 3 for a direction or color
        Keys keys;
    };
    struct Actor {
        String name;
        Keys position, rotation, scale; // three numbers each; degrees
        Array<Clip> clips;
        Array<Property> properties;
        bool acts() const { return !position.empty() || !rotation.empty() || !scale.empty() || !clips.empty() || !properties.empty(); }
    };
    struct Shot {
        f32 start = 0.0f;
        u32 camera = 0; // an actor
        f32 glide = 0.0f;
        u32 aim = kNobody;
        Vec3 aimOffset{};
        Ease ease = Ease::CubicInOut;
    };
    struct Sound {
        f32 start = 0.0f;
        String sound;
        u32 actor = kNobody;
        f32 volume = 1.0f;
        bool loop = false;
    };
    struct Event {
        f32 time = 0.0f;
        String name;
        f32 value = 0.0f;
        bool always = false;
    };

    Array<Actor> actors;
    Array<Shot> shots;
    Array<Sound> sounds;
    Array<Event> events;
    Array<Cutscene::Subtitle> subtitles;
    f32 returnGlide = 0.0f, minDuration = 0.0f;
    String editScene;

    u32 find(StringView name) const; // the number of an actor; kNobody: there is none
};

bool readCutsceneFile(Span<const u8> file, CutsceneFile& cutscene, String* error = nullptr);
void writeCutsceneFile(const CutsceneFile& cutscene, String& text);

// Degrees about x, y and z, as in the files, and back
Quat rotationFromDegrees(Vec3 degrees);
Vec3 degreesFromRotation(Quat rotation);

// A cutscene with what it needs from other files
struct CutsceneData {
    CutsceneFile file;
    Array<asset::AssetHandle<animation::CompressedClip>> clips; // of all actors, one after the other
    Array<asset::AssetHandle<audio::Sound>> sounds;
    UniquePtr<Cutscene> scene;
};
// Makes `scene` of the file and what has arrived. The component types have to outlive it.
void completeCutscene(CutsceneData& cutscene, const ComponentTypes& types);

// The entity that an actor's name means, seen from the entity with the cutscene: the nearest one, also outside its parents
Entity findActor(const ecs::World& world, Entity stage, StringView name);

void registerLoaders(asset::AssetManager& assets, const ComponentTypes& types); // the Engine does it

// Plays a .cutscene file: makes a CutscenePlayer. It plays when it appears, and each time `playing` becomes true.
struct CutsceneAsset {
    asset::AssetHandle<CutsceneData> cutscene;
    Entity camera; // that shows the shots; null: the one that is active
    bool playing = true;
    bool loops = false;
    f32 speed = 1.0f;
};

} // namespace nt::runtime
