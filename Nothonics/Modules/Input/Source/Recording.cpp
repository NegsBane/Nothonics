#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Input/Recording.h>

namespace nt::input {

namespace {
constexpr u32 kMagic = 0x31524E49; // "INR1"
}

void InputRecording::clear() {
    frames.clear();
    events.clear();
}

// Events and gamepad states are stored as their in-memory bytes (with sizes in the header to
// reject recordings from a build with different layouts).
void InputRecording::save(Array<u8>& out) const {
    BinaryWriter writer;
    writer.write<u32>(kMagic);
    writer.write<u32>(sizeof(platform::Event));
    writer.write<u32>(sizeof(platform::GamepadState));
    writer.writeVarU64(frames.size());
    for (const RecordedFrame& frame : frames) {
        writer.write<f64>(frame.deltaSeconds);
        writer.writeVarU64(frame.eventCount);
        for (u32 i = 0; i < frame.eventCount; ++i) {
            writer.writeBytes(&events[frame.firstEvent + i], sizeof(platform::Event));
        }
        writer.writeBytes(frame.gamepads, sizeof(frame.gamepads));
    }
    const Span<const u8> bytes = writer.bytes();
    const u32 start = out.size();
    out.resize(start + bytes.size());
    __builtin_memcpy(out.data() + start, bytes.data(), bytes.size());
}

bool InputRecording::load(Span<const u8> data) {
    clear();
    BinaryReader reader(data);
    if (reader.read<u32>() != kMagic || reader.read<u32>() != sizeof(platform::Event) ||
        reader.read<u32>() != sizeof(platform::GamepadState)) {
        return false;
    }
    const u64 frameCount = reader.readVarU64();
    for (u64 f = 0; f < frameCount && !reader.failed(); ++f) {
        RecordedFrame frame;
        frame.deltaSeconds = reader.read<f64>();
        frame.eventCount = static_cast<u32>(reader.readVarU64());
        frame.firstEvent = events.size();
        for (u32 i = 0; i < frame.eventCount && !reader.failed(); ++i) {
            platform::Event event{};
            reader.readBytes(&event, sizeof(event));
            event.window = nullptr;
            events.push(event);
        }
        reader.readBytes(frame.gamepads, sizeof(frame.gamepads));
        frames.push(frame);
    }
    return !reader.failed();
}

} // namespace nt::input
