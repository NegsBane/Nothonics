#include <Game/AudioDemo.h>
#include <Game/Demo.h>
#include <Game/GravityDemo.h>
#include <Game/InterfaceDemo.h>
#include <Game/IslandDemo.h>
#include <Game/NetworkDemo.h>
#include <Game/PlatformDemo.h>
#include <Game/RenderingDemo.h>

#include <Nothonics/Core/StringView.h>

namespace sandbox {

// Add new demos here; they appear in the selector in this order.
nt::Span<const DemoInfo> demos() {
    static const DemoInfo kDemos[] = {
        makeDemoInfo<GravityDemo>("Gravity", "Free fall on the Moon, Mars, Earth and Jupiter, timed against theory"),
        makeDemoInfo<RenderingDemo>("Rendering", "Materials, lights, shadows, reflections and quality settings in 3D"),
        makeDemoInfo<IslandDemo>("Island", "A level made of files: scenes, prefabs, models, materials, shaders and terrain"),
        makeDemoInfo<AudioDemo>("Audio", "Sounds around you, echo, headphones, and music in layers"),
        makeDemoInfo<InterfaceDemo>("Interface", "Windows, widgets, text, tables and themes of the user interface"),
        makeDemoInfo<NetworkDemo>("Networking", "A game for several players: prediction, lag compensation, and a network as bad as you like"),
        makeDemoInfo<PlatformDemo>("Platform", "Live input, window, audio and system state, for checking devices by hand"),
    };
    return kDemos;
}

nt::u32 findDemo(nt::StringView name) {
    const nt::Span<const DemoInfo> all = demos();
    for (nt::u32 i = 0; i < all.size(); ++i) {
        if (nt::StringView(all[i].name).equalsIgnoreCase(name)) {
            return i;
        }
    }
    return nt::kMaxU32;
}

} // namespace sandbox
