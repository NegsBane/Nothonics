#pragma once

// Shaders that change while the program runs. In debug and development builds on Windows, shaders remember how they
// were compiled. When one of their source files is saved, they are compiled again in the background, and every pipeline
// that uses them changes in place: pointers to pipelines stay as they are. If a shader has errors, the old ones stay.
//
//   rhi::ShaderReloader reloader;
//   reloader.start(device);
//   each frame, before rhi::beginFrame:  reloader.update();
//
// What the program itself knows of a shader (bindings, structures, push constants) can only change with a new build:
// new code whose bindings do not fit the pipeline's layout is refused.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/RHI/Types.h>

namespace nt::rhi {

class ShaderReloader {
public:
    ShaderReloader();
    ~ShaderReloader();
    ShaderReloader(const ShaderReloader&) = delete;
    ShaderReloader& operator=(const ShaderReloader&) = delete;

    // The device must outlive the reloader, or stop() come first. False if this build cannot reload shaders.
    bool start(Device* device);
    void stop();
    bool running() const { return static_cast<bool>(m_state); }
    // Once a frame, while no command list is being recorded and no pipeline created on another thread.
    void update();

    bool compiling() const;         // changes are being compiled
    u32 reloads() const;            // how often changed shaders have come into use
    const String& errors() const;   // what the compiler said about the last change; empty if all is well

private:
    struct State;
    UniquePtr<State> m_state;
    String m_errors;
    u32 m_reloads = 0;
};

// --- The device's side, for other tools ------------------------------------------------------------------------------

// How a shader was compiled (ShaderCode::recipe), as lines: compiler, file with the list of sources (make's format),
// source, then the compiler's arguments up to the output file.
// The recipes of all shaders that this device has seen, in the order of their first use: the list only grows.
u32 shaderRecipeCount(const Device* device);
const String& shaderRecipe(const Device* device, u32 index);

struct ShaderReplacement {
    u32 recipe = 0; // index
    Span<const u8> code;
};
// All or, with a message, nothing. Modules created from now on also get the new code. When: see update().
bool replaceShaders(Device* device, Span<const ShaderReplacement> shaders, String& error);

} // namespace nt::rhi
