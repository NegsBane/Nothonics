#include <Nothonics/Platform/HostMessages.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

NT_TEST(HostMessages, TextsArriveInOrderAndAnswersAreHeard) {
    String text;
    while (platform::nextHostMessage(text)) {}
    platform::postHostMessage("one"), platform::postHostMessage("two");
    NT_EXPECT(platform::nextHostMessage(text) && text == "one");
    NT_EXPECT(platform::nextHostMessage(text) && text == "two");
    NT_EXPECT(!platform::nextHostMessage(text));
    String heard;
    platform::setHostListener([](void* user, StringView said) { *static_cast<String*>(user) = String(said); }, &heard);
    platform::tellHost("three");
    platform::setHostListener(nullptr, nullptr);
    platform::tellHost("four");
    NT_EXPECT(heard == "three");
}
