#pragma once

#include <Nothonics/Platform/Event.h>

// Shared between the platform backends.
namespace nt::platform::internal {

// Queues a device event (gamepad connections) for pollDeviceEvent.
void pushDeviceEvent(const Event& event);

// A TextInput event for `codepoint`, with its UTF-8 encoding filled in.
Event makeTextEvent(Window* window, u32 codepoint);

// Polls gamepads and queues connection changes (called by pumpEvents).
void updateGamepads();

#if NT_PLATFORM_WINDOWS
// Gamepads that XInput does not know: a raw input message, and a device that came or went.
void handleHidInput(const void* rawInput);
void handleHidDevice(void* device, bool connected);
#endif

#if NT_PLATFORM_WEB
// Renders the audio the browser needs next (called by pumpEvents).
void updateAudio();
#endif

} // namespace nt::platform::internal
