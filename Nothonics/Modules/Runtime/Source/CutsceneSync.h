#pragma once

#include "AnimationSync.h"

#include <Nothonics/Runtime/CutsceneFile.h>

namespace nt::runtime {

class CutsceneSync {
public:
    CutsceneSync(ecs::World& world, audio::AudioSystem& audio, AnimationSync& animations);

    // Before the animations.
    void update(f32 dt, bool files = true); // false: not those of CutsceneAssets
    void shiftOrigin(Vec3 offset);

private:
    struct Voice {
        audio::VoiceId id;
        u32 sound;
    };
    struct Record {
        Entity entity;
        const Cutscene* scene = nullptr;
        f32 time = -1.0f; // as it was shown last; negative: not begun
        Transform gameCamera; // where it was at the start, in the world
        f32 gameFov = 1.0f;
        bool hasCamera = false;
        bool over = false;
        Array<Voice> voices;
    };
    // Of a CutsceneAsset
    struct FileRecord {
        Entity entity;
        const CutsceneData* data = nullptr;
        u32 version = 0;
        bool wanted = false; // `playing` as it was last
        bool complete = false; // all actors have been found
    };
    void updateFiles();
    void show(Record& record, const CutscenePlayer& player, f32 time);
    void showCamera(Record& record, const CutscenePlayer& player, f32 time);
    void playSounds(Record& record, const CutscenePlayer& player, f32 from, f32 to, bool jumped);
    void stopSounds(Record& record);

    ecs::World& m_world;
    audio::AudioSystem& m_audio;
    AnimationSync& m_animations;
    EntityTable<Record> m_records;
    EntityTable<FileRecord> m_files;
    ecs::Query m_all, m_assets, m_cameras;
};

} // namespace nt::runtime
