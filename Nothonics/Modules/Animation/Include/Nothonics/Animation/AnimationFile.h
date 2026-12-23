#pragma once

#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Core/AssetText.h>

// Skeletons and clips as assets of their own, so that many characters can share them. A model file has the source; a short
// text says which part of it:
//
//   Walk.clip:     {"model": "@Models/Robot.glb", "animation": "Walk", "loops": true, "events": [{"time": 0.4, "name": "Step"}]}
//   Robot.skeleton {"model": "@Models/Robot.glb", "skin": 0}
//
// Optional in clips: "skin" (0), "tolerance" and "skinDistance" (CompressionSettings), "sampleRate", and "value" of events.
// The cooker makes binary files of them; the functions below read both.
namespace nt::animation {

bool loadSkeleton(Span<const u8> file, FileLoader load, Skeleton& out, String* error = nullptr);
bool loadClip(Span<const u8> file, FileLoader load, CompressedClip& out, String* error = nullptr);

// A .clip as it is written
struct ClipText {
    String model;     // "@Models/Robot.glb"
    String animation; // empty: the first
    i32 skin = kFirstSkin;
    bool loops = true;
    Array<ClipEvent> events; // by time
    CompressionSettings settings;
    static constexpr i32 kFirstSkin = -2; // or the nodes, in models without one
};
bool readClipText(Span<const u8> file, ClipText& clip, String* error = nullptr);
void writeClipText(const ClipText& clip, String& text); // what differs from the defaults

void encodeSkeleton(const Skeleton& skeleton, Array<u8>& out);
void encodeClip(const CompressedClip& clip, Array<u8>& out);

} // namespace nt::animation
