#include "BuiltinFont.h"

namespace nt::ui::builtin {

namespace {

// Paths on a grid of 22 units to the em; the lines are the middle of the strokes. Capitals are 14 high, small letters 10.
// M x y: move, L x y: line, Q cx cy x y: curve, O x y rx ry: ellipse, D x y: dot.
struct Letter {
    char32_t codepoint;
    f32 width; // between the middles of the outer strokes
    const char* path;
};

constexpr Letter kLetters[] = {
    {0, 8, "M0 0L0 14L8 14L8 0L0 0"}, // shown for missing characters
    {U' ', 2.4f, ""},
    {U'!', 0, "M0 14L0 4.4D0 0"},
    {U'"', 3, "M0 14L0 10M3 14L3 10"},
    {U'#', 10, "M2.4 0L4.2 14M6.6 0L8.4 14M0.4 9.6L10 9.6M0 4.4L9.6 4.4"},
    {U'$', 9, "M8.6 11.4Q7.6 14 4.5 14Q0.4 14 0.4 10.6Q0.4 8 4.5 7.2Q9 6.3 9 3.6Q9 0 4.6 0Q1 0 0 2.9M4.5 16.2L4.5 -2.2"},
    {U'%', 13, "O2.8 11 2.8 3O10.2 3 2.8 3M10.6 14L2.4 0"},
    {U'&', 11, "M11 0L2.6 9.4Q1.6 10.6 1.6 11.4Q1.6 14 4.4 14Q7 14 7 11.5Q7 9.8 4.4 8.2Q0 5.8 0 3.4Q0 0 4.2 0Q8.6 0 9.8 6.2"},
    {U'\'', 0, "M0 14L0 10"},
    {U'(', 3.4f, "M3.4 16Q0 12 0 6Q0 0 3.4 -4"},
    {U')', 3.4f, "M0 16Q3.4 12 3.4 6Q3.4 0 0 -4"},
    {U'*', 6, "M3 14L3 7.6M0.2 12.4L5.8 9.2M5.8 12.4L0.2 9.2"},
    {U'+', 8.4f, "M4.2 2.8L4.2 11.2M0 7L8.4 7"},
    {U',', 1, "M1 0.4L0 -3"},
    {U'-', 5, "M0 6L5 6"},
    {U'.', 0, "D0 0"},
    {U'/', 6, "M0 -1.5L6 15.5"},
    {U'0', 8.4f, "O4.2 7 4.2 7"},
    {U'1', 8.4f, "M1.4 11.2L5 14L5 0"},
    {U'2', 8.4f, "M0.3 10.6Q0.6 14 4.1 14Q8 14 8 10.4Q8 8 5.5 5.2L0.4 0L8.4 0"},
    {U'3', 8.4f, "M0.4 11.6Q1.4 14 4.2 14Q7.8 14 7.8 10.8Q7.8 7.6 4.2 7.6L3 7.6M4.2 7.6Q8.4 7.6 8.4 3.9Q8.4 0 4.1 0Q0.8 0 0 2.8"},
    {U'4', 8.4f, "M6.4 0L6.4 14L0 4.2L8.4 4.2"},
    {U'5', 8.4f, "M7.6 14L1.2 14L0.6 7.6Q2 8.9 4.2 8.9Q8.4 8.9 8.4 4.5Q8.4 0 4 0Q0.9 0 0 2.6"},
    {U'6', 8.4f, "M7.6 12.2Q6.6 14 4.5 14Q0 14 0 6L0 4.4Q0 0 4.2 0Q8.4 0 8.4 4.4Q8.4 8.8 4.2 8.8Q0 8.8 0 4.4"},
    {U'7', 8.4f, "M0 14L8.4 14L2.8 0"},
    {U'8', 8.4f, "O4.2 10.8 3.7 3.2O4.2 3.8 4.2 3.8"},
    {U'9', 8.4f, "M0.8 1.8Q1.8 0 3.9 0Q8.4 0 8.4 8L8.4 9.6Q8.4 14 4.2 14Q0 14 0 9.6Q0 5.2 4.2 5.2Q8.4 5.2 8.4 9.6"},
    {U':', 0, "D0 0D0 8.6"},
    {U';', 1, "D1 8.6M1 0.4L0 -3"},
    {U'<', 8, "M8 12L0 7L8 2"},
    {U'=', 8.4f, "M0 9.2L8.4 9.2M0 4.8L8.4 4.8"},
    {U'>', 8, "M0 12L8 7L0 2"},
    {U'?', 7.4f, "M0 11Q0.6 14 3.8 14Q7.4 14 7.4 10.9Q7.4 9 5.4 7.6Q3.6 6.3 3.6 4.4D3.6 0"},
    {U'@', 14, "O7 6.4 3 3.4M10 9.8L10 5Q10 3 11.8 3Q14 3 14 7Q14 14 7.2 14Q0 14 0 6.4Q0 -1.6 7.4 -1.6Q10 -1.6 11.6 -0.6"},
    {U'A', 11, "M0 0L5.5 14L11 0M1.9 4.8L9.1 4.8"},
    {U'B', 9, "M0 0L0 14L5 14Q8.5 14 8.5 10.7Q8.5 7.4 5 7.4L0 7.4M5 7.4Q9 7.4 9 3.7Q9 0 5 0L0 0"},
    {U'C', 10.5f, "M10.5 11Q9 14 5.5 14Q0 14 0 7Q0 0 5.5 0Q9 0 10.5 3"},
    {U'D', 10, "M0 0L0 14L4 14Q10 14 10 7Q10 0 4 0L0 0"},
    {U'E', 8, "M8 14L0 14L0 0L8 0M0 7.3L7 7.3"},
    {U'F', 8, "M8 14L0 14L0 0M0 7.3L7 7.3"},
    {U'G', 11, "M10.5 11.2Q9 14 5.5 14Q0 14 0 7Q0 0 5.5 0Q9.2 0 11 2.6L11 6.8L6.4 6.8"},
    {U'H', 10, "M0 0L0 14M10 0L10 14M0 7.2L10 7.2"},
    {U'I', 0, "M0 0L0 14"},
    {U'J', 6.5f, "M6.5 14L6.5 4Q6.5 0 3 0Q0.5 0 0 2.4"},
    {U'K', 9.5f, "M0 0L0 14M9 14L0 5.2M3.6 8.7L9.5 0"},
    {U'L', 7.5f, "M0 14L0 0L7.5 0"},
    {U'M', 12, "M0 0L0 14L6 4L12 14L12 0"},
    {U'N', 10, "M0 0L0 14L10 0L10 14"},
    {U'O', 12, "O6 7 6 7"},
    {U'P', 9, "M0 0L0 14L5 14Q9 14 9 10.3Q9 6.6 5 6.6L0 6.6"},
    {U'Q', 12, "O6 7 6 7M7.5 3.5L11.6 -1"},
    {U'R', 9.5f, "M0 0L0 14L5 14Q9 14 9 10.3Q9 6.6 5 6.6L0 6.6M5 6.6L9.5 0"},
    {U'S', 9, "M8.6 11.4Q7.6 14 4.5 14Q0.4 14 0.4 10.6Q0.4 8 4.5 7.2Q9 6.3 9 3.6Q9 0 4.6 0Q1 0 0 2.9"},
    {U'T', 10, "M0 14L10 14M5 14L5 0"},
    {U'U', 10, "M0 14L0 5Q0 0 5 0Q10 0 10 5L10 14"},
    {U'V', 11, "M0 14L5.5 0L11 14"},
    {U'W', 16, "M0 14L4 0L8 12L12 0L16 14"},
    {U'X', 10, "M0 0L10 14M0 14L10 0"},
    {U'Y', 10, "M0 14L5 6.5L10 14M5 6.5L5 0"},
    {U'Z', 9, "M0 14L9 14L0 0L9 0"},
    {U'[', 3.2f, "M3.2 16L0 16L0 -4L3.2 -4"},
    {U'\\', 6, "M0 15.5L6 -1.5"},
    {U']', 3.2f, "M0 16L3.2 16L3.2 -4L0 -4"},
    {U'^', 7, "M0 8.4L3.5 14L7 8.4"},
    {U'_', 9, "M0 -3L9 -3"},
    {U'`', 2.4f, "M0 14.6L2.4 12.2"},
    {U'a', 7.5f, "M0.6 8.2Q1.6 10 4 10Q7.5 10 7.5 6.6L7.5 0M7.5 5.8L3.6 5.5Q0 5.2 0 2.7Q0 0 3 0Q6.4 0 7.5 3"},
    {U'b', 8, "M0 14.6L0 0M0 5Q0 10 4 10Q8 10 8 5Q8 0 4 0Q0 0 0 5"},
    {U'c', 7.5f, "M7.5 8Q6.5 10 4.2 10Q0 10 0 5Q0 0 4.2 0Q6.5 0 7.5 2"},
    {U'd', 8, "M8 14.6L8 0M8 5Q8 10 4 10Q0 10 0 5Q0 0 4 0Q8 0 8 5"},
    {U'e', 8, "M0 5.2L8 5.2Q8 10 4.1 10Q0 10 0 5Q0 0 4.2 0Q6.8 0 7.7 1.9"},
    {U'f', 4.8f, "M5 14.6L4.6 14.6Q1.8 14.6 1.8 12L1.8 0M0 10L4.8 10"},
    {U'g', 8, "M8 10L8 -0.5Q8 -4.6 4 -4.6Q1.2 -4.6 0.4 -2.9M8 5Q8 10 4 10Q0 10 0 5Q0 0 4 0Q8 0 8 5"},
    {U'h', 7.5f, "M0 14.6L0 0M0 6Q0.6 10 4 10Q7.5 10 7.5 6.2L7.5 0"},
    {U'i', 0, "M0 10L0 0D0 13.8"},
    {U'j', 2, "M2 10L2 -2Q2 -4.6 0 -4.6D2 13.8"},
    {U'k', 7, "M0 14.6L0 0M6.5 10L0 3.8M2.6 6.2L7 0"},
    {U'l', 1.8f, "M0 14.6L0 2Q0 0 1.8 0"},
    {U'm', 12.5f, "M0 10L0 0M0 6Q0.5 10 3.5 10Q6.2 10 6.2 6.4L6.2 0M6.2 6Q6.8 10 9.8 10Q12.5 10 12.5 6.4L12.5 0"},
    {U'n', 7.5f, "M0 10L0 0M0 6Q0.6 10 4 10Q7.5 10 7.5 6.2L7.5 0"},
    {U'o', 8.4f, "O4.2 5 4.2 5"},
    {U'p', 8, "M0 10L0 -4.6M0 5Q0 10 4 10Q8 10 8 5Q8 0 4 0Q0 0 0 5"},
    {U'q', 8, "M8 10L8 -4.6M8 5Q8 10 4 10Q0 10 0 5Q0 0 4 0Q8 0 8 5"},
    {U'r', 4.4f, "M0 10L0 0M0 5.5Q0.6 10 4.4 9.9"},
    {U's', 6.8f, "M6.4 8.2Q5.6 10 3.4 10Q0.4 10 0.4 7.7Q0.4 5.9 3.4 5.3Q6.8 4.6 6.8 2.6Q6.8 0 3.5 0Q0.8 0 0 2"},
    {U't', 4.8f, "M1.8 13L1.8 2.6Q1.8 0 4.2 0L4.8 0M0 10L4.8 10"},
    {U'u', 7.5f, "M0 10L0 3.8Q0 0 3.5 0Q6.9 0 7.5 4M7.5 10L7.5 0"},
    {U'v', 8, "M0 10L4 0L8 10"},
    {U'w', 12, "M0 10L3 0L6 9L9 0L12 10"},
    {U'x', 7.4f, "M0 0L7.4 10M0 10L7.4 0"},
    {U'y', 8, "M0 10L4 0M8 10L3 -2.6Q2.2 -4.6 0.4 -4.6"},
    {U'z', 7, "M0 10L7 10L0 0L7 0"},
    {U'{', 4, "M4 16Q1.8 16 1.8 13.8L1.8 8.6Q1.8 6 0 6Q1.8 6 1.8 3.4L1.8 -1.8Q1.8 -4 4 -4"},
    {U'|', 0, "M0 16L0 -4"},
    {U'}', 4, "M0 16Q2.2 16 2.2 13.8L2.2 8.6Q2.2 6 4 6Q2.2 6 2.2 3.4L2.2 -1.8Q2.2 -4 0 -4"},
    {U'~', 9, "M0 5.8Q0.8 8.2 2.6 8.2Q3.8 8.2 4.5 7Q5.2 5.8 6.4 5.8Q8.2 5.8 9 8.2"},
    // Latin-1 and typography
    {U'\u00A1', 0, "M0 -4L0 5.6D0 10"},
    {U'\u00A2', 7.5f, "M7.5 8Q6.5 10 4.2 10Q0 10 0 5Q0 0 4.2 0Q6.5 0 7.5 2M4.2 12.4L4.2 -2.4"},
    {U'\u00A3', 8.4f, "M8 11.6Q7.2 14 4.9 14Q2 14 2 10.6L2 4Q2 1.4 0 0L8.4 0M0 7L6 7"},
    {U'\u00A5', 8.4f, "M0 14L4.2 7.4L8.4 14M4.2 7.4L4.2 0M0.8 6.2L7.6 6.2M0.8 3L7.6 3"},
    {U'\u00A7', 7, "M6.6 12.4Q5.8 14.4 3.6 14.4Q1 14.4 1 12.3Q1 10.8 3.6 9.6Q7 8 7 5.9Q7 4.4 5.2 3.4M1.8 8.9Q0 7.8 0 6.3Q0 4.4 3.4 2.8Q6 1.6 6 0.1Q6 -2 3.4 -2Q1.2 -2 0.4 0"},
    {U'\u00A9', 14, "O7 7 7 7M10 9Q9.2 10.4 7.4 10.4Q4.2 10.4 4.2 7Q4.2 3.6 7.4 3.6Q9.2 3.6 10 5"},
    {U'\u00AB', 8, "M4 9L0 5L4 1M8 9L4 5L8 1"},
    {U'\u00AE', 14, "O7 7 7 7M4.8 3.4L4.8 10.6L7.4 10.6Q9.4 10.6 9.4 8.8Q9.4 7 7.4 7L4.8 7M7.4 7L9.4 3.4"},
    {U'\u00B0', 4.6f, "O2.3 11.7 2.3 2.3"},
    {U'\u00B1', 8.4f, "M4.2 3.6L4.2 11.8M0 7.7L8.4 7.7M0 0L8.4 0"},
    {U'\u00B2', 4.8f, "M0.2 12.4Q0.4 14 2.4 14Q4.6 14 4.6 12.1Q4.6 10.8 3.2 9.4L0.2 6.6L4.8 6.6"},
    {U'\u00B3', 4.8f, "M0.4 13Q0.8 14 2.4 14Q4.4 14 4.4 12.3Q4.4 10.6 2.2 10.6Q4.8 10.6 4.8 8.6Q4.8 6.6 2.3 6.6Q0.5 6.6 0 7.8"},
    {U'\u00B5', 7.5f, "M0 10L0 -4.6M0 3.8Q0 0 3.5 0Q6.9 0 7.5 4M7.5 10L7.5 0"},
    {U'\u00B7', 0, "D0 6"},
    {U'\u00BB', 8, "M0 9L4 5L0 1M4 9L8 5L4 1"},
    {U'\u00BF', 7.4f, "M7.4 -1Q6.8 -4 3.6 -4Q0 -4 0 -0.9Q0 1 2 2.4Q3.8 3.7 3.8 5.6D3.8 10"},
    {U'\u00C6', 14, "M0 0L6.6 14L14 14M7.6 14L7.6 0L14 0M2.2 4.8L7.6 4.8M7.6 7.3L13 7.3"},
    {U'\u00D0', 11, "M1 0L1 14L5 14Q11 14 11 7Q11 0 5 0L1 0M-0.6 7.2L5 7.2"},
    {U'\u00D7', 7, "M0 3.5L7 10.5M0 10.5L7 3.5"},
    {U'\u00D8', 12, "O6 7 6 7M1.4 -0.8L10.6 14.8"},
    {U'\u00DE', 9, "M0 0L0 14M0 11.2L5 11.2Q9 11.2 9 7.5Q9 3.8 5 3.8L0 3.8"},
    {U'\u00DF', 8, "M0 0L0 10.6Q0 14.6 3.8 14.6Q7 14.6 7 11.7Q7 8.8 3.8 8.4Q8 8.2 8 4.2Q8 0 4 0L3 0"},
    {U'\u00E6', 13, "M0.6 8.2Q1.4 10 3.6 10Q6.6 10 6.6 6.4L6.6 4.4Q6.6 0 10 0Q12 0 12.8 1.9M6.6 5.2L13 5.2Q13 10 9.8 10Q6.6 10 6.6 6.4M6.6 5.6L3.4 5.4Q0 5.2 0 2.7Q0 0 2.8 0Q5.8 0 6.6 3"},
    {U'\u00F0', 8.4f, "O4.2 4.6 4.2 4.6M1.8 14.6Q8.4 12.8 8.4 4.6M2 11.2L6.4 14"},
    {U'\u00F7', 8.4f, "M0 7L8.4 7D4.2 11.4D4.2 2.6"},
    {U'\u00F8', 8.4f, "O4.2 5 4.2 5M0.4 -1L8 11"},
    {U'\u00FE', 8, "M0 14.6L0 -4.6M0 5Q0 10 4 10Q8 10 8 5Q8 0 4 0Q0 0 0 5"},
    {U'\u0110', 11, "M1 0L1 14L5 14Q11 14 11 7Q11 0 5 0L1 0M-0.6 7.2L5 7.2"},
    {U'\u0111', 9.4f, "M8 14.6L8 0M8 5Q8 10 4 10Q0 10 0 5Q0 0 4 0Q8 0 8 5M4.4 12.4L9.4 12.4"},
    {U'\u0126', 11, "M1 0L1 14M10 0L10 14M1 7.4L10 7.4M-0.4 11L11.4 11"},
    {U'\u0127', 8, "M0.6 0L0.6 14.6M0.6 6Q0.8 10 4.4 10Q8 10 8 6L8 0M-0.8 12.2L4.4 12.2"},
    {U'\u0131', 0, "M0 10L0 0"}, // i without its dot, to put accents on
    {U'\u0141', 8.4f, "M1 14L1 0L8.4 0M-0.6 5.4L4.6 8.8"},
    {U'\u0142', 3.4f, "M1.7 14.6L1.7 0M0 5.8L3.4 8.8"},
    {U'\u0152', 15, "M15 14L6 14Q0 14 0 7Q0 0 6 0L15 0M8.4 14L8.4 0M8.4 7.3L14 7.3"},
    {U'\u0153', 14, "O3.6 5 3.6 5M7.2 5.2L14 5.2Q14 10 10.6 10Q7.2 10 7.2 5Q7.2 0 10.8 0Q13 0 13.8 1.9"},
    {U'\u2013', 8, "M0 6L8 6"},
    {U'\u2014', 15, "M0 6L15 6"},
    {U'\u2018', 1, "M0 14L1 10.8"},
    {U'\u2019', 1, "M1 14L0 10.8"},
    {U'\u201A', 1, "M1 0.4L0 -3"},
    {U'\u201C', 4.2f, "M0 14L1 10.8M3.2 14L4.2 10.8"},
    {U'\u201D', 4.2f, "M1 14L0 10.8M4.2 14L3.2 10.8"},
    {U'\u201E', 4.2f, "M1 0.4L0 -3M4.2 0.4L3.2 -3"},
    {U'\u2022', 3, "O1.5 6 0.8 0.8O1.5 6 1.5 1.5"},
    {U'\u2026', 9, "D0 0D4.5 0D9 0"},
    {U'\u2039', 4, "M4 9L0 5L4 1"},
    {U'\u203A', 4, "M0 9L4 5L0 1"},
    {U'\u20AC', 9.4f, "M9.4 11.8Q8.4 14 6 14Q1.6 14 1.6 7Q1.6 0 6 0Q8.4 0 9.4 2.2M0 8.6L6.6 8.6M0 5.4L6.6 5.4"},
    {U'\u2122', 12, "M0 14L5 14M2.5 14L2.5 7.6M7 7.6L7 14L9.5 10L12 14L12 7.6"},
    // Symbols
    {U'\u2190', 12, "M12 6L0 6M5 11L0 6L5 1"},
    {U'\u2191', 9, "M4.5 0L4.5 13M0 8.4L4.5 13L9 8.4"},
    {U'\u2192', 12, "M0 6L12 6M7 11L12 6L7 1"},
    {U'\u2193', 9, "M4.5 13L4.5 0M0 4.6L4.5 0L9 4.6"},
    {U'\u2212', 8.4f, "M0 7L8.4 7"},
    {U'\u221E', 14, "O3.4 6.5 3.4 3.4O10.6 6.5 3.4 3.4"},
    {U'\u2248', 9, "M0 8Q0.8 10.2 2.6 10.2Q3.8 10.2 4.5 9.2Q5.2 8.2 6.4 8.2Q8.2 8.2 9 10.4M0 3.4Q0.8 5.6 2.6 5.6Q3.8 5.6 4.5 4.6Q5.2 3.6 6.4 3.6Q8.2 3.6 9 5.8"},
    {U'\u2260', 8.4f, "M0 9.2L8.4 9.2M0 4.8L8.4 4.8M6.4 12.4L2 1.6"},
    {U'\u2264', 8, "M8 13L0 8.6L8 4.2M0 0.4L8 0.4"},
    {U'\u2265', 8, "M0 13L8 8.6L0 4.2M0 0.4L8 0.4"},
    {U'\u25B2', 10, "M0 1L5 11L10 1L0 1M2.4 2.5L5 7.7L7.6 2.5L2.4 2.5D5 4.1"},
    {U'\u25BC', 10, "M0 11L5 1L10 11L0 11M2.4 9.5L5 4.3L7.6 9.5L2.4 9.5D5 7.9"},
    {U'\u25CF', 7, "O3.5 6 0.8 0.8O3.5 6 2.2 2.2O3.5 6 3.5 3.5"},
    {U'\u2713', 10, "M0 5.6L3.8 1L10 11.6"},
    {U'\u2715', 9, "M0 1.5L9 10.5M0 10.5L9 1.5"},
};
constexpr u32 kLetterCount = sizeof(kLetters) / sizeof(kLetters[0]);

// Letters with accents: a letter and a mark over (or under) its middle.
enum Mark : u8 { Grave, Acute, Circumflex, Tilde, Diaeresis, Ring, Cedilla, Caron, Breve, DoubleAcute, Macron, Dot, Ogonek, Stroke };
struct Accent {
    f32 width;
    const char* path; // over small letters
};
constexpr Accent kAccents[] = {
    {2.6f, "M0 14.8L2.6 12.6"},
    {2.6f, "M0 12.6L2.6 14.8"},
    {4.8f, "M0 12.6L2.4 14.8L4.8 12.6"},
    {5.6f, "M0 12.8Q0.6 14.4 1.8 14.4Q2.4 14.4 2.8 13.8Q3.2 13.2 3.8 13.2Q5 13.2 5.6 14.8"},
    {4.2f, "D0 13.6D4.2 13.6"},
    {3.2f, "O1.6 13.8 1.6 1.6"},
    {2.4f, "M1.4 0L1.2 -1.8Q2.6 -2 2.6 -3.2Q2.6 -4.6 0 -4.4"},
    {4.8f, "M0 14.8L2.4 12.6L4.8 14.8"},
    {4.6f, "M0 14.8Q0.2 12.6 2.3 12.6Q4.4 12.6 4.6 14.8"},
    {5, "M0 12.6L2 14.8M3 12.6L5 14.8"},
    {4.6f, "M0 13.4L4.6 13.4"},
    {0, "D0 13.6"},
    {2, "M1.6 0Q0 -1.6 0 -3Q0 -4.6 2 -4.4"},
    {0.8f, "M0.8 14.2L0 11.4"}, // the caron of d, l and t: behind the letter
};
struct Accented {
    char32_t codepoint, letter;
    Mark mark;
};
constexpr Accented kAccented[] = {
    {U'\u00C0', U'A', Grave}, {U'\u00C1', U'A', Acute}, {U'\u00C2', U'A', Circumflex}, {U'\u00C3', U'A', Tilde}, {U'\u00C4', U'A', Diaeresis}, {U'\u00C5', U'A', Ring},
    {U'\u00C7', U'C', Cedilla}, {U'\u00C8', U'E', Grave}, {U'\u00C9', U'E', Acute}, {U'\u00CA', U'E', Circumflex}, {U'\u00CB', U'E', Diaeresis},
    {U'\u00CC', U'I', Grave}, {U'\u00CD', U'I', Acute}, {U'\u00CE', U'I', Circumflex}, {U'\u00CF', U'I', Diaeresis}, {U'\u00D1', U'N', Tilde},
    {U'\u00D2', U'O', Grave}, {U'\u00D3', U'O', Acute}, {U'\u00D4', U'O', Circumflex}, {U'\u00D5', U'O', Tilde}, {U'\u00D6', U'O', Diaeresis},
    {U'\u00D9', U'U', Grave}, {U'\u00DA', U'U', Acute}, {U'\u00DB', U'U', Circumflex}, {U'\u00DC', U'U', Diaeresis}, {U'\u00DD', U'Y', Acute},
    {U'\u00E0', U'a', Grave}, {U'\u00E1', U'a', Acute}, {U'\u00E2', U'a', Circumflex}, {U'\u00E3', U'a', Tilde}, {U'\u00E4', U'a', Diaeresis}, {U'\u00E5', U'a', Ring},
    {U'\u00E7', U'c', Cedilla}, {U'\u00E8', U'e', Grave}, {U'\u00E9', U'e', Acute}, {U'\u00EA', U'e', Circumflex}, {U'\u00EB', U'e', Diaeresis},
    {U'\u00EC', U'\u0131', Grave}, {U'\u00ED', U'\u0131', Acute}, {U'\u00EE', U'\u0131', Circumflex}, {U'\u00EF', U'\u0131', Diaeresis}, {U'\u00F1', U'n', Tilde},
    {U'\u00F2', U'o', Grave}, {U'\u00F3', U'o', Acute}, {U'\u00F4', U'o', Circumflex}, {U'\u00F5', U'o', Tilde}, {U'\u00F6', U'o', Diaeresis},
    {U'\u00F9', U'u', Grave}, {U'\u00FA', U'u', Acute}, {U'\u00FB', U'u', Circumflex}, {U'\u00FC', U'u', Diaeresis}, {U'\u00FD', U'y', Acute}, {U'\u00FF', U'y', Diaeresis},
    // Central, northern and eastern Europe and Turkey
    {U'\u0100', U'A', Macron}, {U'\u0101', U'a', Macron}, {U'\u0102', U'A', Breve}, {U'\u0103', U'a', Breve}, {U'\u0104', U'A', Ogonek}, {U'\u0105', U'a', Ogonek},
    {U'\u0106', U'C', Acute}, {U'\u0107', U'c', Acute}, {U'\u0108', U'C', Circumflex}, {U'\u0109', U'c', Circumflex}, {U'\u010A', U'C', Dot}, {U'\u010B', U'c', Dot},
    {U'\u010C', U'C', Caron}, {U'\u010D', U'c', Caron}, {U'\u010E', U'D', Caron}, {U'\u010F', U'd', Stroke}, {U'\u0112', U'E', Macron}, {U'\u0113', U'e', Macron},
    {U'\u0114', U'E', Breve}, {U'\u0115', U'e', Breve}, {U'\u0116', U'E', Dot}, {U'\u0117', U'e', Dot}, {U'\u0118', U'E', Ogonek}, {U'\u0119', U'e', Ogonek},
    {U'\u011A', U'E', Caron}, {U'\u011B', U'e', Caron}, {U'\u011C', U'G', Circumflex}, {U'\u011D', U'g', Circumflex}, {U'\u011E', U'G', Breve}, {U'\u011F', U'g', Breve},
    {U'\u0120', U'G', Dot}, {U'\u0121', U'g', Dot}, {U'\u0122', U'G', Cedilla}, {U'\u0123', U'g', Acute}, {U'\u0124', U'H', Circumflex}, {U'\u0125', U'h', Circumflex}, {U'\u0128', U'I', Tilde},
    {U'\u0129', U'\u0131', Tilde}, {U'\u012A', U'I', Macron}, {U'\u012B', U'\u0131', Macron}, {U'\u012C', U'I', Breve}, {U'\u012D', U'\u0131', Breve}, {U'\u012E', U'I', Ogonek},
    {U'\u012F', U'i', Ogonek}, {U'\u0130', U'I', Dot}, {U'\u0134', U'J', Circumflex}, {U'\u0136', U'K', Cedilla}, {U'\u0137', U'k', Cedilla}, {U'\u0139', U'L', Acute},
    {U'\u013A', U'l', Acute}, {U'\u013B', U'L', Cedilla}, {U'\u013C', U'l', Cedilla}, {U'\u013D', U'L', Stroke}, {U'\u013E', U'l', Stroke}, {U'\u0143', U'N', Acute},
    {U'\u0144', U'n', Acute}, {U'\u0145', U'N', Cedilla}, {U'\u0146', U'n', Cedilla}, {U'\u0147', U'N', Caron}, {U'\u0148', U'n', Caron}, {U'\u014C', U'O', Macron},
    {U'\u014D', U'o', Macron}, {U'\u014E', U'O', Breve}, {U'\u014F', U'o', Breve}, {U'\u0150', U'O', DoubleAcute}, {U'\u0151', U'o', DoubleAcute}, {U'\u0154', U'R', Acute},
    {U'\u0155', U'r', Acute}, {U'\u0156', U'R', Cedilla}, {U'\u0157', U'r', Cedilla}, {U'\u0158', U'R', Caron}, {U'\u0159', U'r', Caron}, {U'\u015A', U'S', Acute},
    {U'\u015B', U's', Acute}, {U'\u015C', U'S', Circumflex}, {U'\u015D', U's', Circumflex}, {U'\u015E', U'S', Cedilla}, {U'\u015F', U's', Cedilla}, {U'\u0160', U'S', Caron},
    {U'\u0161', U's', Caron}, {U'\u0162', U'T', Cedilla}, {U'\u0163', U't', Cedilla}, {U'\u0164', U'T', Caron}, {U'\u0165', U't', Stroke}, {U'\u0168', U'U', Tilde},
    {U'\u0169', U'u', Tilde}, {U'\u016A', U'U', Macron}, {U'\u016B', U'u', Macron}, {U'\u016C', U'U', Breve}, {U'\u016D', U'u', Breve}, {U'\u016E', U'U', Ring},
    {U'\u016F', U'u', Ring}, {U'\u0170', U'U', DoubleAcute}, {U'\u0171', U'u', DoubleAcute}, {U'\u0172', U'U', Ogonek}, {U'\u0173', U'u', Ogonek}, {U'\u0174', U'W', Circumflex},
    {U'\u0175', U'w', Circumflex}, {U'\u0176', U'Y', Circumflex}, {U'\u0177', U'y', Circumflex}, {U'\u0178', U'Y', Diaeresis}, {U'\u0179', U'Z', Acute}, {U'\u017A', U'z', Acute},
    {U'\u017B', U'Z', Dot}, {U'\u017C', U'z', Dot}, {U'\u017D', U'Z', Caron}, {U'\u017E', U'z', Caron}, {U'\u0218', U'S', Cedilla}, {U'\u0219', U's', Cedilla},
    {U'\u021A', U'T', Cedilla}, {U'\u021B', U't', Cedilla},
};
constexpr u32 kAccentedCount = sizeof(kAccented) / sizeof(kAccented[0]);

constexpr f32 kSide = 1.9f; // space beside the outer strokes

template <typename Entry>
constexpr bool sorted(const Entry* entries, u32 count) {
    for (u32 i = 1; i < count; ++i) {
        if (entries[i - 1].codepoint >= entries[i].codepoint) return false;
    }
    return true;
}
static_assert(sorted(kLetters, kLetterCount) && sorted(kAccented, kAccentedCount), "both tables are searched by halves");

template <typename Entry>
u32 search(const Entry* entries, u32 count, char32_t codepoint) {
    u32 low = 0, high = count;
    while (low < high) {
        const u32 middle = (low + high) / 2;
        if (entries[middle].codepoint == codepoint) return middle;
        if (entries[middle].codepoint < codepoint) low = middle + 1;
        else high = middle;
    }
    return kMaxU32;
}

f32 readNumber(const char*& path) {
    while (*path == ' ') ++path;
    const bool negative = *path == '-';
    if (negative) ++path;
    f32 value = 0.0f;
    for (; *path >= '0' && *path <= '9'; ++path) value = value * 10.0f + static_cast<f32>(*path - '0');
    if (*path == '.') {
        f32 place = 0.1f;
        for (++path; *path >= '0' && *path <= '9'; ++path, place *= 0.1f) value += static_cast<f32>(*path - '0') * place;
    }
    return negative ? -value : value;
}

void addPath(const char* path, Vec2 offset, GlyphOutline& out) {
    const auto point = [&] {
        const f32 x = readNumber(path), y = readNumber(path);
        return (Vec2{x, y} + offset) * kUnit;
    };
    Vec2 at;
    while (*path) {
        const char command = *path++;
        if (command == 'M') {
            at = point();
        } else if (command == 'L') {
            const Vec2 to = point();
            out.addLine(at, to);
            at = to;
        } else if (command == 'Q') {
            const Vec2 control = point(), to = point();
            out.addCurve(at, control, to);
            at = to;
        } else if (command == 'O') {
            const Vec2 c = point();
            const f32 rx = readNumber(path) * kUnit, ry = readNumber(path) * kUnit;
            const Vec2 right{c.x + rx, c.y}, top{c.x, c.y + ry}, left{c.x - rx, c.y}, bottom{c.x, c.y - ry};
            out.addCurve(right, {right.x, top.y}, top);
            out.addCurve(top, {left.x, top.y}, left);
            out.addCurve(left, {left.x, bottom.y}, bottom);
            out.addCurve(bottom, {right.x, bottom.y}, right);
        } else if (command == 'D') {
            at = point();
            out.addLine(at - Vec2{0.12f * kUnit, 0.0f}, at + Vec2{0.12f * kUnit, 0.0f});
        }
    }
}

} // namespace

u32 glyph(char32_t codepoint) {
    if (codepoint == 0xA0) codepoint = U' ';
    const u32 letter = search(kLetters, kLetterCount, codepoint);
    if (letter != kMaxU32) return letter;
    const u32 accented = search(kAccented, kAccentedCount, codepoint);
    return accented != kMaxU32 ? kLetterCount + accented : 0;
}

u32 glyphCount() { return kLetterCount + kAccentedCount; }

// How far a mark reaches over the letter's sides: i with diaeresis needs more room than i.
static f32 overhang(const Accented& accented, const Letter& letter) {
    return accented.mark == Stroke || accented.mark == Ogonek ? 0.0f : max((kAccents[accented.mark].width - letter.width) * 0.5f, 0.0f);
}

f32 advance(u32 glyph) {
    if (glyph >= glyphCount()) return 0.0f;
    f32 more = 0.0f;
    if (glyph >= kLetterCount) {
        const Accented& accented = kAccented[glyph - kLetterCount];
        if (accented.mark == Stroke && accented.letter != U'L') more = 2.0f;
        glyph = search(kLetters, kLetterCount, accented.letter);
        more += 2.0f * overhang(accented, kLetters[glyph]);
    }
    return (kLetters[glyph].width + more + 2.0f * kSide) * kUnit;
}

void outline(u32 glyph, GlyphOutline& out) {
    if (glyph >= glyphCount()) return;
    if (glyph < kLetterCount) return addPath(kLetters[glyph].path, {kSide, 0.0f}, out);
    const Accented& accented = kAccented[glyph - kLetterCount];
    const Letter& letter = kLetters[search(kLetters, kLetterCount, accented.letter)];
    const Accent& accent = kAccents[accented.mark];
    const char32_t c = letter.codepoint;
    const bool tall = (c >= U'A' && c <= U'Z') || c == U'b' || c == U'd' || c == U'h' || c == U'k' || c == U'l', below = accented.mark == Cedilla || accented.mark == Ogonek;
    const f32 middle = accented.mark == Stroke   ? (letter.codepoint == U'L' ? letter.width * 0.6f : letter.width + 1.4f)
                       : accented.mark == Ogonek ? letter.width - accent.width
                                                 : (letter.width - accent.width) * 0.5f;
    const f32 left = kSide + overhang(accented, letter), raised = accented.mark == Ring ? 3.2f : 4.0f;
    addPath(letter.path, {left, 0.0f}, out);
    addPath(accent.path, {left + middle, tall && !below && accented.mark != Stroke ? raised : 0.0f}, out);
}

} // namespace nt::ui::builtin
