#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/CVar.h>
#include <Nothonics/Platform/Embedding.h>

namespace nt::platform {
namespace {
ApplicationCreate g_create = nullptr;
ApplicationDestroy g_destroy = nullptr;
Application* g_application = nullptr;
} // namespace

void setEmbeddedApplicationFactory(ApplicationCreate create, ApplicationDestroy destroy) {
    g_create = create;
    g_destroy = destroy;
}

} // namespace nt::platform

using namespace nt;
using namespace nt::platform;

extern "C" {

int ntEmbedStart(const void* parent, u32 width, u32 height) {
    if (!g_create || g_application) {
        return 0;
    }
    g_application = g_create();
    AppDesc desc;
    desc.window.parent = parent;
    desc.window.width = width;
    desc.window.height = height;
    desc.window.title = "Nothonics";
    if (!beginApplication(*g_application, desc)) {
        g_destroy(g_application);
        g_application = nullptr;
        return 0;
    }
    return 1;
}

int ntEmbedFrame() { return g_application && tickApplication() ? 1 : 0; }

void ntEmbedResize(u32 width, u32 height) {
    if (AppContext* context = applicationContext()) {
        setWindowFramebufferSize(context->window, width, height);
    }
}

void ntEmbedStop() {
    if (!g_application) {
        return;
    }
    endApplication();
    g_destroy(g_application);
    g_application = nullptr;
}

int ntEmbedSetCVar(const char* name, const char* value) { return setCVar(name, value) ? 1 : 0; }

} // extern "C"
