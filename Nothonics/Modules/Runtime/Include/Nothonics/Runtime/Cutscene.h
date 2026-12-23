#pragma once

// Scenes that play by themselves: actors move and act, cameras cut and glide, lamps flicker, sounds and events come on time.
//
//   Cutscene scene;                                              // data; must outlive what plays it
//   const u32 hero = scene.addActor("hero"), door = scene.addActor("door"), wide = scene.addActor("wide shot");
//   scene.move(door).position.key(2.0f, {0, 0, 0});              // keys; see animation::Track
//   scene.move(door).position.key(3.0f, {1, 0, 0});
//   scene.animate(hero, 0.0f, walkClip, {.length = 4.0f, ...});
//   scene.shot(0.0f, wide);  scene.shot(3.0f, close, 1.0f);      // glides there within a second
//   scene.property<LightSource>(lamp, [](LightSource& l, f32 v) { l.light.intensity = v; }).key(1.0f, 400.0f);
//   scene.sound(2.0f, creak, door);  scene.event(3.5f, "doorOpen");  scene.subtitle(0.5f, 2.5f, "Guard", "Who goes there?");
//
//   CutscenePlayer player;  player.scene = &scene;  player.camera = mainCamera;
//   player.actors.pushAll(heroEntity, doorEntity, wideCameraEntity);
//   world.create(LocalTransform{...}, move(player));             // the stage: keys are relative to it
//
// Everything follows from the time alone, so it can be scrubbed, played backwards or skipped.

#include <Nothonics/Animation/Tween.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

class ComponentTypes;

// Cutscenes can also be files, which the editor makes: see CutsceneFile.h.
class Cutscene {
    template <typename T>
    struct Same { // keeps T from being guessed from the function
        using Type = T;
    };

public:
    static constexpr u32 kNobody = 0xFFFFFFFFu;

    Cutscene() = default;
    ~Cutscene();
    Cutscene(const Cutscene&) = delete;
    Cutscene& operator=(const Cutscene&) = delete;

    struct Movement { // relative to the stage; empty tracks leave the actor's own
        animation::Track<Vec3> position;
        animation::Track<Quat> rotation;
        animation::Track<Vec3> scale;
    };
    struct ClipDesc {
        f32 from = 0.0f;    // seconds into the clip
        f32 length = 0.0f;  // on the timeline; 0: until the clip's end. Clips that loop go on as long as it takes
        f32 speed = 1.0f;
        f32 fadeIn = 0.2f, fadeOut = 0.2f; // from and to what the actor does otherwise, or to the next clip
    };
    struct Playing : ClipDesc {
        u32 actor = 0;
        f32 start = 0.0f;
        const animation::Clip* clip = nullptr;
    };
    struct Shot {
        f32 start = 0.0f;
        u32 camera = 0;       // an actor with a CameraView
        f32 glide = 0.0f;     // seconds from the shot before (or the game's camera) to this one; 0: a cut
        u32 aim = kNobody;    // turns towards this actor
        Vec3 aimOffset{};     // from its origin: its face, say
        animation::Ease ease = animation::Ease::CubicInOut;
    };
    struct Noise {
        f32 start = 0.0f;
        audio::Sound sound;
        u32 actor = kNobody; // where it comes from; nobody: everywhere
        audio::VoiceDesc voice;
    };
    struct Moment {
        f32 time = 0.0f;
        Name name;
        f32 value = 0.0f;
        bool always = false; // also when the scene is skipped: "the bridge is destroyed"
    };
    struct Subtitle {
        f32 start = 0.0f, end = 0.0f;
        String speaker, text;
    };

    u32 addActor(StringView name);
    u32 actor(StringView name) const; // kNobody if there is none
    u32 actorCount() const { return m_actors.size(); }

    Movement& move(u32 actor);
    void animate(u32 actor, f32 start, const animation::Clip& clip, const ClipDesc& desc);
    void animate(u32 actor, f32 start, const animation::Clip& clip) { animate(actor, start, clip, ClipDesc{}); }
    Shot& shot(f32 start, u32 camera, f32 glide = 0.0f); // the reference is valid until the next call
    void sound(f32 start, const audio::Sound& sound, u32 actor = kNobody, f32 volume = 1.0f, bool loop = false);
    void event(f32 time, StringView name, f32 value = 0.0f, bool always = false);
    void subtitle(f32 start, f32 end, StringView speaker, StringView text);
    // Any number of a component over time. The function must not capture anything.
    template <typename Component, typename T = f32>
    animation::Track<T>& property(u32 actor, void (*set)(Component&, typename Same<T>::Type)) {
        Property<Component, T>* p = newObject<Property<Component, T>>(heapAllocator());
        p->actor = actor;
        p->set = set;
        m_properties.push(p);
        return p->track;
    }

    // The same by names, as in scenes: "Light", "intensity". Up to 4 numbers. The types have to outlive the cutscene.
    void member(u32 actor, StringView component, StringView name, const ComponentTypes& types, Array<f32> times, Array<Vec4> values);

    f32 returnGlide = 0.0f; // the camera glides back to where the game had it, in the last seconds
    f32 minDuration = 0.0f;
    f32 duration() const; // until everything has ended

private:
    friend class CutsceneSync;
    struct PropertyBase {
        virtual ~PropertyBase() = default;
        virtual void apply(ecs::World& world, Entity entity, f32 time) const = 0;
        virtual f32 end() const = 0;
        virtual void destroy() = 0;
        u32 actor = 0;
    };
    template <typename Component, typename T>
    struct Property final : PropertyBase {
        animation::Track<T> track;
        void (*set)(Component&, T) = nullptr;
        void apply(ecs::World& world, Entity entity, f32 time) const override {
            if (track.empty() || !world.has<Component>(entity)) return;
            set(*world.getMut<Component>(entity), track.sample(time));
        }
        f32 end() const override { return track.empty() ? 0.0f : track.times.back(); }
        void destroy() override { deleteObject(heapAllocator(), this); }
    };
    struct MemberProperty final : PropertyBase {
        const ComponentTypes* types = nullptr;
        String component, member;
        Array<f32> times;
        Array<Vec4> values;
        void apply(ecs::World& world, Entity entity, f32 time) const override;
        f32 end() const override { return times.empty() ? 0.0f : times.back(); }
        void destroy() override { deleteObject(heapAllocator(), this); }
    };

    Array<Name> m_actors;
    Array<UniquePtr<Movement>> m_movements; // per actor; null: none
    Array<Playing> m_clips;                 // by time
    Array<Shot> m_shots;                    // by time
    Array<Noise> m_sounds;                  // by time
    Array<Moment> m_events;                 // by time
    Array<Subtitle> m_subtitles;            // by time
    Array<PropertyBase*> m_properties; // owned
};

struct CutscenePlayer {
    const Cutscene* scene = nullptr;
    Array<Entity> actors; // in the order of addActor; null: nobody plays that part
    Entity camera;        // shows the shots; null: only the actors play
    f32 time = 0.0f;
    f32 speed = 1.0f;
    bool playing = true;
    bool loops = false;
    bool skip = false;    // set it to jump to the end: only events that matter (`always`) are sent
};

struct CutsceneEvent {
    Entity player;
    Name name; // "end" when it is over
    f32 value = 0.0f;
};
// A line begins. Engine::subtitles() shows them by itself.
struct SubtitleEvent {
    Entity player;
    String speaker, text;
    f32 seconds = 0.0f;
};

} // namespace nt::runtime
