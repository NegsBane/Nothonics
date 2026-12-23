#include <Nothonics/Packs/Basics/Sounds.h>

namespace nt::packs::basics {

namespace {
// Measured by Bill Gardner and Keith Martin of the MIT Media Lab in 1994 with a KEMAR head (sound.media.mit.edu), free to
// use; they ask to be cited (see THIRD_PARTY_NOTICES.txt). Made from the "compact" set with NtCook --head.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wpragmas"
#pragma clang diagnostic ignored "-Wunknown-warning-option"
#pragma clang diagnostic ignored "-Wc23-extensions"
constexpr u8 kKemar[] = {
#embed "../Assets/Kemar.nthead"
};
#pragma clang diagnostic pop
} // namespace

audio::HeadData measuredHead() {
    audio::HeadData head;
    audio::HeadData::load(Span<const u8>(kKemar, sizeof(kKemar)), head);
    return head;
}

} // namespace nt::packs::basics
