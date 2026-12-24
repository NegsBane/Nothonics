#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Platform/Application.h>

// Embedding: a C interface for running a Nothonics application inside another program, such as
// an editor written in another language (load the game as a DLL) or a web page (call the
// WebAssembly exports, wrapped by the loader's module.embed).
//
//   // In the game:
//   class Game : public nt::platform::Application { ... };
//   NT_EMBEDDABLE_APPLICATION(Game)
//
//   // In the host (C, C#, JavaScript, ...):
//   ntEmbedStart(parentHwnd, 1280, 720);   // or, on the Web, a canvas element id
//   every frame: if (!ntEmbedFrame()) stop;
//   on host resize: ntEmbedResize(width, height);
//   ntEmbedStop();
//
// Native: build the game as a shared library with NT_EMBED_EXPORTS defined so the functions are
// exported. The Web: they are exported as nt_embed_start, nt_embed_frame, ...

#if NT_PLATFORM_WEB
    #define NT_EMBED_API(exportName) __attribute__((export_name(exportName)))
#elif NT_PLATFORM_WINDOWS && defined(NT_EMBED_EXPORTS)
    #define NT_EMBED_API(exportName) __declspec(dllexport)
#elif defined(NT_EMBED_EXPORTS)
    #define NT_EMBED_API(exportName) __attribute__((visibility("default")))
#else
    #define NT_EMBED_API(exportName)
#endif

extern "C" {

// Creates the registered application in `parent` (Win32: an HWND; the Web: a null-terminated
// canvas element id, or null for the loader's canvas), `width` x `height` pixels. Returns 1 on
// success, 0 if no application is registered, one is already running, or it failed to start.
NT_EMBED_API("nt_embed_start") int ntEmbedStart(const void* parent, nt::u32 width, nt::u32 height);
// Runs one frame. Returns 1 while running, 0 once the application has quit (call ntEmbedStop).
NT_EMBED_API("nt_embed_frame") int ntEmbedFrame();
// The host resized the area it gives the application (pixels).
NT_EMBED_API("nt_embed_resize") void ntEmbedResize(nt::u32 width, nt::u32 height);
NT_EMBED_API("nt_embed_stop") void ntEmbedStop();
// Sets a console variable from the host: returns 1 on success.
NT_EMBED_API("nt_embed_set_cvar") int ntEmbedSetCVar(const char* name, const char* value);
// Texts to the application and from it: see HostMessages.h. On the Web, use the loader's module.post and onMessage.
NT_EMBED_API("nt_embed_post") void ntEmbedPost(const char* text, nt::usize length);
#if !NT_PLATFORM_WEB
NT_EMBED_API("") void ntEmbedListen(void (*listener)(void* user, const char* text, nt::usize length), void* user);
#endif

} // extern "C"

namespace nt::platform {

using ApplicationCreate = Application* (*)();
using ApplicationDestroy = void (*)(Application*);
// Registers the application the C interface creates (NT_EMBEDDABLE_APPLICATION does this).
void setEmbeddedApplicationFactory(ApplicationCreate create, ApplicationDestroy destroy);

} // namespace nt::platform

#define NT_EMBEDDABLE_APPLICATION(Type)                                                                   \
    namespace {                                                                                           \
    ::nt::platform::Application* ntCreateEmbeddedApplication() {                                          \
        return ::nt::newObject<Type>(::nt::heapAllocator());                                              \
    }                                                                                                     \
    void ntDestroyEmbeddedApplication(::nt::platform::Application* application) {                         \
        ::nt::deleteObject(::nt::heapAllocator(), static_cast<Type*>(application));                       \
    }                                                                                                     \
    struct NtEmbeddedApplicationRegistrar {                                                               \
        NtEmbeddedApplicationRegistrar() {                                                                \
            ::nt::platform::setEmbeddedApplicationFactory(&ntCreateEmbeddedApplication,                   \
                                                          &ntDestroyEmbeddedApplication);                 \
        }                                                                                                 \
    } g_ntEmbeddedApplicationRegistrar;                                                                   \
    }
