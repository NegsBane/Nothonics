#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Platform/Embedding.h>
#include <Nothonics/Platform/HostMessages.h>

#if NT_PLATFORM_WEB
#include "Web/WebImports.h"
extern "C" NT_WEB_IMPORT(hostMessage) void nt_js_hostMessage(const char* text, nt::usize length);
#endif

namespace nt::platform {
namespace {
struct Post {
    Array<String> waiting;
    u32 next = 0;
    void (*listener)(void*, StringView) = nullptr;
    void* user = nullptr;
};
Post& post() {
    static Post one;
    return one;
}
} // namespace

bool nextHostMessage(String& out) {
    Post& all = post();
    if (all.next == all.waiting.size()) {
        all.waiting.clear();
        all.next = 0;
        return false;
    }
    out = move(all.waiting[all.next++]);
    return true;
}

void tellHost(StringView text) {
    const Post& all = post();
    if (all.listener) return all.listener(all.user, text);
#if NT_PLATFORM_WEB
    nt_js_hostMessage(text.data(), text.size());
#endif
}

void postHostMessage(StringView text) { post().waiting.push(String(text)); }

void setHostListener(void (*listener)(void* user, StringView text), void* user) {
    post().listener = listener;
    post().user = user;
}

} // namespace nt::platform

extern "C" {
void ntEmbedPost(const char* text, nt::usize length) { nt::platform::postHostMessage(nt::StringView(text, length)); }
#if !NT_PLATFORM_WEB
void ntEmbedListen(void (*listener)(void* user, const char* text, nt::usize length), void* user) {
    static struct {
        void (*listener)(void*, const char*, nt::usize);
        void* user;
    } host;
    host = {listener, user};
    if (!listener) return nt::platform::setHostListener(nullptr, nullptr);
    nt::platform::setHostListener([](void*, nt::StringView said) { host.listener(host.user, said.data(), said.size()); }, nullptr);
}
#endif
}
