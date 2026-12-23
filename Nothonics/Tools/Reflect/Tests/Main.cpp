#include "Example.reflect.h"

#include <Nothonics/Core/Console.h>

using namespace nt;

namespace {

u32 failures = 0;
void check(bool good, const char* what) {
    if (good) return;
    ++failures;
    consolePrint(ConsoleStream::Error, "failed: %s\n", what);
}
#define CHECK(condition) check(condition, #condition)

} // namespace

static_assert(Reflected<example::Guard> && Reflected<example::Guard::Sight> && Reflected<example::Mood>);
static_assert(!Reflected<example::Ghost>);

int main() {
    const TypeInfo& guard = typeOf<example::Guard>();
    constexpr StringView kFields[] = {"name", "post", "target", "trust", "health", "armor", "mood", "weapon", "sight", "seen"};
    CHECK(guard.fields.size() == 10);
    for (u32 i = 0; i < 10 && i < guard.fields.size(); ++i) check(guard.fields[i].name == kFields[i], "the members in their order");

    const FieldInfo* trust = guard.findField("trust");
    const Attribute* range = trust ? trust->findAttribute("range") : nullptr;
    const Attribute* tip = trust ? trust->findAttribute("tooltip") : nullptr;
    CHECK(range && range->number0 == -1.0 && range->number1 == 1.0);
    CHECK(tip && tip->text == "How much it likes the player: \"a lot\" is 1");
    CHECK(guard.findField("seen") && guard.findField("seen")->findAttribute("hidden"));
    CHECK(guard.findField("sight") && guard.findField("sight")->type == &typeOf<example::Guard::Sight>());

    const TypeInfo& sight = typeOf<example::Guard::Sight>();
    const FieldInfo *reach = sight.findField("reach"), *angle = sight.findField("angle");
    CHECK(reach && reach->findAttribute("range") && reach->findAttribute("range")->number1 == 50.0);
    CHECK(reach && reach->findAttribute("units") && reach->findAttribute("units")->text == "m" && !reach->findAttribute("tooltip"));
    CHECK(angle && angle->findAttribute("units") && angle->findAttribute("units")->text == "rad" && angle->findAttribute("tooltip"));

    const TypeInfo& mood = typeOf<example::Mood>();
    CHECK(mood.enumValues.size() == 3 && mood.enumName(0) == "Calm" && mood.enumName(4) == "Alert" && mood.enumName(5) == "Angry");
    CHECK(typeOf<example::Guard::Weapon>().enumValues.size() == 2);

    example::Guard one;
    CHECK(guard.findField("health") && *static_cast<const i32*>(guard.findField("health")->pointer(&one)) == 100);
    if (failures == 0) consolePrint(ConsoleStream::Output, "The generated descriptions are right.\n");
    return failures == 0 ? 0 : 1;
}
