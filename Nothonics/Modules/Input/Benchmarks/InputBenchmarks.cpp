#include <Nothonics/Input/Input.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::input;
using bench::doNotOptimize;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {

// A typical game: gameplay, vehicle, menu and debug layers, 64 actions with 2-3 bindings each.
void buildActions(InputSystem& input) {
    const char* contexts[] = {"gameplay", "vehicle", "menu", "debug"};
    for (u32 c = 0; c < 4; ++c) {
        InputContext& context = input.addContext(contexts[c], static_cast<i32>(c));
        for (u32 a = 0; a < 16; ++a) {
            char name[16] = {'a', static_cast<char>('a' + a), 0};
            const Key key = static_cast<Key>(static_cast<u32>(Key::A) + (a + c * 5) % 26);
            if (a % 4 == 0) {
                Action& move = context.addAction(name, ActionType::Vector2);
                move.bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
                move.bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY))
                    .process(Processor::radialDeadZone(0.2f))
                    .process(Processor::curve(2.0f));
            } else {
                Action& button = context.addAction(name, ActionType::Button);
                button.bind(Control::key(key));
                button.bind(Control::gamepadButton(static_cast<GamepadButton>(a % 14)));
                button.bind(Control::mouse(MouseControl::Left)).requireModifiers(platform::kModifierShift);
            }
        }
        context.consumesInput = c != 0;
    }
}

} // namespace

// One frame: device state, gestures, every action in four layered contexts.
NT_BENCHMARK(Input, UpdateFrame) {
    InputSystem input;
    platform::GamepadState pad;
    pad.connected = true;
    pad.axes[0] = 0.5f;
    for (u32 g = 0; g < platform::kMaxGamepads; ++g) input.simulateGamepad(g, &pad);
    buildActions(input);
    platform::Event key{};
    key.type = platform::EventType::KeyDown;
    key.key.key = Key::W;
    u32 frame = 0;
    while (state.keepRunning()) {
        key.type = (++frame & 8) ? platform::EventType::KeyDown : platform::EventType::KeyUp;
        input.handleEvent(key);
        input.update(1.0 / 60.0);
        doNotOptimize(input.findContext("gameplay")->action(0).vector());
    }
    state.setItemsProcessed(64);
}

NT_BENCHMARK(Input, HandleEvent) {
    InputSystem input;
    platform::Event move{};
    move.type = platform::EventType::MouseRawMotion;
    move.mouseMotion.dx = 1;
    while (state.keepRunning()) {
        for (u32 i = 0; i < 1000; ++i) input.handleEvent(move);
        doNotOptimize(input.state().mouseDelta);
    }
    state.setItemsProcessed(1000);
}
