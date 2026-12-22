#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

namespace nt::platform {

// How the user's system writes things.
struct Locale {
    String language; // ISO 639: "en"
    String region;   // ISO 3166: "US"; may be empty
    char decimalSeparator = '.';
    bool metric = true;
    bool clock24 = true;
    u32 firstWeekday = 1; // 0: Sunday
};

const Locale& systemLocale();
// The languages the user reads, best first, as tags: "de-AT", "en".
void preferredLanguages(Array<String>& tags);

} // namespace nt::platform
