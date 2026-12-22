#include <Nothonics/Animation/LipSync.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>

// Speech is a buzz or a hiss, shaped by the mouth. For frames of 25 ms, linear prediction gives the shape's resonances
// ("formants"): the first is low for closed vowels and high for open ones, the second is high when the tongue is in front.
// Hisses are told apart by where their energy lies, and closed lips by the lack of it.
namespace nt::animation {

namespace {

constexpr f32 kRate = 16000.0f; // of the analysis, Hz
constexpr u32 kFrame = 400;     // 25 ms
constexpr u32 kHop = 160;       // 10 ms
constexpr u32 kOrder = 14;      // of the prediction

struct Features {
    f32 energy = 0.0f;   // root mean square
    f32 voiced = 0.0f;   // 0 to 1: how much it repeats
    f32 formants[3] = {}; // Hz; 0: none found
    f32 center = 0.0f;   // of the spectrum's energy, Hz
    f32 high = 0.0f;     // part of the energy above 3 kHz
};

Features analyzeFrame(const f32* samples) {
    Features out;
    f32 windowed[kFrame];
    f32 energy = 0.0f, highEnergy = 0.0f, allEnergy = 0.0f;
    for (u32 i = 0; i < kFrame; ++i) energy += samples[i] * samples[i];
    out.energy = sqrt(energy / kFrame);
    if (out.energy < 1e-5f) return out;
    // Louder highs level the voice's natural slope.
    for (u32 i = 0; i < kFrame; ++i) {
        const f32 window = 0.54f - 0.46f * cos(kTwoPi * static_cast<f32>(i) / static_cast<f32>(kFrame - 1));
        windowed[i] = (samples[i] - (i > 0 ? 0.95f * samples[i - 1] : 0.0f)) * window;
    }
    // Pitch: the strongest repetition between 70 and 400 Hz
    f32 best = 0.0f;
    for (u32 lag = 40; lag <= 228; ++lag) {
        f32 product = 0.0f, a = 1e-9f, b = 1e-9f;
        for (u32 i = 0; i + lag < kFrame; i += 2) {
            product += samples[i] * samples[i + lag];
            a += samples[i] * samples[i];
            b += samples[i + lag] * samples[i + lag];
        }
        best = max(best, product / sqrt(a * b));
    }
    out.voiced = saturate((best - 0.3f) / 0.4f);
    // Prediction (Levinson and Durbin)
    f32 r[kOrder + 1];
    for (u32 lag = 0; lag <= kOrder; ++lag) {
        r[lag] = 0.0f;
        for (u32 i = lag; i < kFrame; ++i) r[lag] += windowed[i] * windowed[i - lag];
    }
    r[0] = r[0] * 1.0001f + 1e-9f;
    f32 a[kOrder + 1] = {1.0f}, error = r[0];
    for (u32 i = 1; i <= kOrder; ++i) {
        f32 sum = r[i];
        for (u32 j = 1; j < i; ++j) sum += a[j] * r[i - j];
        const f32 k = -sum / error;
        f32 next[kOrder + 1];
        for (u32 j = 1; j < i; ++j) next[j] = a[j] + k * a[i - j];
        for (u32 j = 1; j < i; ++j) a[j] = next[j];
        a[i] = k;
        error *= 1.0f - k * k;
        if (error <= 0.0f) break;
    }
    // The envelope of the spectrum: its peaks are the formants.
    constexpr u32 kBins = 160; // of 50 Hz
    f32 envelope[kBins];
    f32 moment = 0.0f;
    for (u32 bin = 0; bin < kBins; ++bin) {
        const f32 frequency = static_cast<f32>(bin) * 50.0f, w = kTwoPi * frequency / kRate;
        // (Running rotation instead of a sine per term.)
        const f32 c = cos(w), s = sin(w);
        f32 re = 1.0f, im = 0.0f, x = 1.0f, y = 0.0f;
        for (u32 i = 1; i <= kOrder; ++i) {
            const f32 nx = x * c - y * s;
            y = x * s + y * c;
            x = nx;
            re += a[i] * x;
            im -= a[i] * y;
        }
        envelope[bin] = 1.0f / max(re * re + im * im, 1e-9f);
        moment += envelope[bin] * frequency;
        allEnergy += envelope[bin];
        if (frequency > 3000.0f) highEnergy += envelope[bin];
    }
    out.center = moment / allEnergy;
    out.high = highEnergy / allEnergy;
    u32 found = 0;
    for (u32 bin = 4; bin + 1 < kBins && found < 3; ++bin) { // from 200 Hz
        if (!(envelope[bin] > envelope[bin - 1] && envelope[bin] >= envelope[bin + 1])) continue;
        const f32 l = log2(envelope[bin - 1]), m = log2(envelope[bin]), h = log2(envelope[bin + 1]);
        const f32 curve = l - 2.0f * m + h;
        out.formants[found++] = (static_cast<f32>(bin) + (curve < 0.0f ? clamp(0.5f * (l - h) / curve, -0.5f, 0.5f) : 0.0f)) * 50.0f;
    }
    return out;
}

f32 bell(f32 x, f32 middle, f32 width) { return exp(-square((x - middle) / width)); }

// How well each shape explains the frame; they add up to 1. `reference` is the energy of loud speech here.
void score(const Features& f, f32 reference, f32 (&out)[kVisemeCount]) {
    const f32 level = f.energy / max(reference, 1e-5f);
    const f32 loud = saturate((level - 0.04f) / 0.12f);
    const f32 vowel = f.voiced * loud * (1.0f - saturate((f.high - 0.45f) * 4.0f));
    const f32 hiss = (1.0f - f.voiced * 0.7f) * saturate((level - 0.015f) / 0.05f);
    auto at = [&](Viseme v) -> f32& { return out[static_cast<u32>(v)]; };
    for (f32& o : out) o = 1e-4f;
    at(Viseme::Silence) += saturate(1.0f - (level - 0.01f) / 0.04f);
    // Vowels: average formants of men and women, wide enough for both
    const f32 f1 = f.formants[0], f2 = f.formants[1] > 0.0f ? f.formants[1] : f.formants[0];
    auto formants = [&](f32 first, f32 second) { return bell(log2(max(f1, 100.0f) / first), 0.0f, 0.45f) * bell(log2(max(f2, 100.0f) / second), 0.0f, 0.4f); };
    at(Viseme::AA) += vowel * formants(780.0f, 1300.0f);
    at(Viseme::E) += vowel * formants(560.0f, 1950.0f);
    at(Viseme::I) += vowel * formants(320.0f, 2450.0f);
    at(Viseme::O) += vowel * formants(520.0f, 920.0f);
    at(Viseme::U) += vowel * formants(340.0f, 900.0f);
    // Voiced sounds through the nose, and those near vowels
    const f32 dull = f.voiced * saturate((level - 0.03f) / 0.05f) * saturate(1.0f - level * 1.6f);
    at(Viseme::NN) += 0.6f * dull * bell(log2(max(f1, 100.0f) / 280.0f), 0.0f, 0.4f) * (1.0f - f.high);
    at(Viseme::RR) += 0.5f * vowel * formants(450.0f, 1250.0f) * saturate(1.4f - level);
    at(Viseme::DD) += 0.25f * dull;
    at(Viseme::PP) += 0.35f * f.voiced * saturate((level - 0.01f) / 0.03f) * saturate(1.0f - (level - 0.04f) / 0.12f) * bell(f.center, 200.0f, 600.0f);
    // Hisses
    const f32 bright = hiss * saturate((f.high - 0.25f) * 3.0f);
    at(Viseme::SS) += bright * saturate((f.center - 4300.0f) / 800.0f) * saturate((level - 0.05f) / 0.1f);
    at(Viseme::CH) += bright * bell(f.center, 3500.0f, 900.0f) * saturate((level - 0.05f) / 0.1f);
    at(Viseme::FF) += 0.6f * bright * saturate(1.0f - level * 2.5f) * bell(f.center, 4200.0f, 1500.0f);
    at(Viseme::TH) += 0.4f * bright * saturate(1.0f - level * 2.5f) * bell(f.center, 3800.0f, 1800.0f);
    at(Viseme::KK) += 0.3f * hiss * bell(f.center, 2200.0f, 900.0f);
    f32 sum = 0.0f;
    for (const f32 o : out) sum += o;
    for (f32& o : out) o /= sum;
}

bool isVowel(Viseme v) { return v >= Viseme::AA; }

// To the analysis rate, without what it cannot hold.
void resample(Span<const f32> in, u32 rate, Array<f32>& out) {
    const f32 step = static_cast<f32>(rate) / kRate;
    const u32 count = static_cast<u32>(static_cast<f64>(in.size()) / static_cast<f64>(step));
    const i32 half = static_cast<i32>(ceil(max(step, 1.0f) * 6.0f));
    const f32 cutoff = 1.0f / max(step, 1.0f);
    out.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const f64 at = static_cast<f64>(i) * static_cast<f64>(step);
        const i64 middle = static_cast<i64>(at);
        f32 sum = 0.0f, weights = 0.0f;
        for (i64 k = middle - half + 1; k <= middle + half; ++k) {
            const f32 x = static_cast<f32>(static_cast<f64>(k) - at);
            const f32 window = 0.5f + 0.5f * cos(kPi * clamp(x / static_cast<f32>(half), -1.0f, 1.0f));
            const f32 px = kPi * x * cutoff;
            const f32 w = (abs(px) < 1e-4f ? 1.0f : sin(px) / px) * window;
            weights += w;
            if (k >= 0 && k < static_cast<i64>(in.size())) sum += in[static_cast<usize>(k)] * w;
        }
        out[i] = sum / weights;
    }
}

} // namespace

StringView visemeName(Viseme viseme) {
    static constexpr const char* names[] = {"sil", "PP", "FF", "TH", "DD", "kk", "CH", "SS", "nn", "RR", "aa", "E", "I", "O", "U"};
    return names[static_cast<u32>(viseme)];
}

void LipSyncTrack::sample(f32 time, Span<f32> weights) const {
    for (f32& w : weights) w = 0.0f;
    if (weights.size() < kVisemeCount) return;
    constexpr f32 kSoft = 0.045f; // seconds on either side of a change
    f32 sum = 0.0f;
    // Lips are on their way before the sound comes.
    time += 0.02f;
    u32 first = 0, end = keys.size();
    while (first < end) {
        const u32 middle = (first + end) / 2;
        if (keys[middle].time <= time - kSoft) first = middle + 1;
        else end = middle;
    }
    for (u32 i = first > 0 ? first - 1 : 0; i < keys.size(); ++i) {
        const f32 from = keys[i].time, to = i + 1 < keys.size() ? keys[i + 1].time : duration;
        if (from > time + kSoft) break;
        const f32 inside = smoothstep(from - kSoft, from + kSoft, time) * (1.0f - smoothstep(to - kSoft, to + kSoft, time));
        weights[static_cast<u32>(keys[i].viseme)] += inside * keys[i].strength;
        sum += inside * keys[i].strength;
    }
    if (sum < 1.0f) weights[0] += 1.0f - sum; // the rest of the mouth is at rest
    else for (f32& w : weights) w /= sum;
}

// --- Spelling to shapes --------------------------------------------------------------------------------------

namespace {

struct Rule {
    const char* letters;
    const char* before; // what has to follow: letters, '$' the word's end, or null
    const char* shapes;
};
// Longest first within a letter. Shapes: p PP, f FF, t TH, d DD, k KK, c CH, s SS, n NN, r RR, a AA, e E, i I, o O, u U
constexpr Rule kRules[] = {
    {"ough", nullptr, "o"}, {"augh", nullptr, "o"}, {"eigh", nullptr, "ei"}, {"tion", nullptr, "cen"}, {"sion", nullptr, "cen"}, {"ture", nullptr, "cr"},
    {"igh", nullptr, "ai"}, {"tch", nullptr, "c"}, {"sch", nullptr, "sk"}, {"eau", nullptr, "ou"}, {"dge", nullptr, "c"}, {"air", nullptr, "er"},
    {"ear", nullptr, "ir"}, {"eer", nullptr, "ir"}, {"our", nullptr, "or"}, {"oor", nullptr, "or"}, {"the", "$", "te"}, {"you", nullptr, "iu"},
    {"ch", nullptr, "c"}, {"sh", nullptr, "c"}, {"th", nullptr, "t"}, {"ph", nullptr, "f"}, {"wh", nullptr, "u"}, {"ck", nullptr, "k"}, {"ng", nullptr, "nk"},
    {"qu", nullptr, "ku"}, {"kn", nullptr, "n"}, {"wr", nullptr, "r"}, {"gh", nullptr, ""}, {"mb", "$", "p"},
    {"ee", nullptr, "i"}, {"ea", nullptr, "i"}, {"oo", nullptr, "u"}, {"ou", nullptr, "au"}, {"ow", "$", "ou"}, {"ow", nullptr, "au"}, {"oi", nullptr, "oi"},
    {"oy", nullptr, "oi"}, {"ai", nullptr, "ei"}, {"ay", nullptr, "ei"}, {"ey", nullptr, "i"}, {"ie", nullptr, "i"}, {"au", nullptr, "o"}, {"aw", nullptr, "o"},
    {"ew", nullptr, "iu"}, {"ue", nullptr, "u"}, {"ui", nullptr, "u"}, {"oa", nullptr, "ou"}, {"oe", nullptr, "ou"}, {"er", nullptr, "er"}, {"ir", nullptr, "er"}, {"ur", nullptr, "er"},
    {"ar", nullptr, "ar"}, {"or", nullptr, "or"}, {"all", nullptr, "od"}, {"ed", "$", "d"}, {"es", "$", "es"}, {"ce", nullptr, "se"}, {"ci", nullptr, "si"}, {"cy", nullptr, "si"},
    {"ge", "$", "c"}, {"x", nullptr, "ks"}, {"c", nullptr, "k"}, {"b", nullptr, "p"}, {"p", nullptr, "p"}, {"m", nullptr, "p"}, {"f", nullptr, "f"}, {"v", nullptr, "f"},
    {"d", nullptr, "d"}, {"t", nullptr, "d"}, {"l", nullptr, "d"}, {"n", nullptr, "n"}, {"k", nullptr, "k"}, {"g", nullptr, "k"}, {"q", nullptr, "k"}, {"h", nullptr, ""},
    {"j", nullptr, "c"}, {"s", nullptr, "s"}, {"z", nullptr, "s"}, {"r", nullptr, "r"}, {"w", nullptr, "u"}, {"y", "$", "i"}, {"y", nullptr, "i"},
    {"a", nullptr, "a"}, {"e", nullptr, "e"}, {"i", nullptr, "i"}, {"o", nullptr, "o"}, {"u", nullptr, "a"},
};

Viseme shapeOf(char c) {
    constexpr char letters[] = {'_', 'p', 'f', 't', 'd', 'k', 'c', 's', 'n', 'r', 'a', 'e', 'i', 'o', 'u'};
    for (u32 i = 0; i < kVisemeCount; ++i) {
        if (letters[i] == c) return static_cast<Viseme>(i);
    }
    return Viseme::Silence;
}
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || c == '\''; }
bool isVowelLetter(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y'; }
char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

void spell(const Array<char>& word, Array<Viseme>& out) {
    const u32 size = word.size(), before = out.size();
    // "name", "time", "home": the e is silent, and the vowel is said as in the alphabet.
    const bool magic = size >= 4 && word[size - 1] == 'e' && !isVowelLetter(word[size - 2]) && isVowelLetter(word[size - 3]) && word[size - 2] != 'c';
    for (u32 i = 0; i < size;) {
        if (magic && i == size - 3) {
            const char v = word[i];
            const char* shapes = v == 'a' ? "ei" : v == 'i' || v == 'y' ? "ai" : v == 'o' ? "ou" : v == 'u' ? "u" : "i";
            for (const char* s = shapes; *s; ++s) out.push(shapeOf(*s));
            ++i;
            continue;
        }
        if (word[i] == 'e' && i + 1 == size && size > 2 && out.size() > before) break; // silent
        bool found = false;
        for (const Rule& rule : kRules) {
            u32 n = 0;
            while (rule.letters[n] && i + n < size && word[i + n] == rule.letters[n]) ++n;
            if (rule.letters[n] || (rule.before && rule.before[0] == '$' && i + n != size)) continue;
            if (magic && i + n > size - 3 && i < size - 3) continue;
            for (const char* s = rule.shapes; *s; ++s) {
                const Viseme v = shapeOf(*s);
                if (out.size() == before || out.back() != v) out.push(v);
            }
            i += n;
            found = true;
            break;
        }
        if (!found) ++i;
    }
}

struct Phone {
    const char* name;
    const char* shapes;
};
constexpr Phone kPhones[] = {
    {"SIL", "_"}, {"PP", "p"}, {"P", "p"}, {"B", "p"}, {"M", "p"}, {"FF", "f"}, {"F", "f"}, {"V", "f"}, {"TH", "t"}, {"DH", "t"}, {"DD", "d"}, {"D", "d"}, {"T", "d"},
    {"L", "d"}, {"KK", "k"}, {"K", "k"}, {"G", "k"}, {"HH", ""}, {"CH", "c"}, {"SH", "c"}, {"ZH", "c"}, {"JH", "c"}, {"SS", "s"}, {"S", "s"}, {"Z", "s"}, {"NN", "n"},
    {"N", "n"}, {"NG", "n"}, {"RR", "r"}, {"R", "r"}, {"ER", "er"}, {"AA", "a"}, {"AE", "a"}, {"AH", "a"}, {"AO", "o"}, {"AW", "au"}, {"AY", "ai"}, {"E", "e"}, {"EH", "e"},
    {"EY", "ei"}, {"I", "i"}, {"IH", "i"}, {"IY", "i"}, {"Y", "i"}, {"O", "o"}, {"OW", "ou"}, {"OY", "oi"}, {"U", "u"}, {"UH", "u"}, {"UW", "u"}, {"W", "u"},
};

} // namespace

void visemesOf(StringView text, Array<Viseme>& out) {
    Array<char> word;
    bool phones = false;
    const auto flush = [&] {
        if (word.empty()) return;
        if (!phones) {
            spell(word, out);
        } else {
            for (const Phone& phone : kPhones) {
                u32 n = 0;
                while (phone.name[n] && n < word.size() && word[n] == phone.name[n]) ++n;
                if (phone.name[n] || (n != word.size() && !(word[n] >= '0' && word[n] <= '2'))) continue; // "AA1": stressed
                for (const char* s = phone.shapes; *s; ++s) out.push(shapeOf(*s));
                break;
            }
        }
        word.clear();
    };
    for (usize i = 0; i <= text.size(); ++i) {
        const char raw = i < text.size() ? text[i] : ' ', c = lower(raw);
        if (raw == '/') {
            flush();
            phones = !phones;
        } else if (phones ? raw > ' ' : isLetter(c)) {
            if (c != '\'') word.push(phones ? raw : c);
        } else {
            flush();
            const bool pause = c == '.' || c == ',' || c == ';' || c == ':' || c == '!' || c == '?' || c == '\n';
            if (pause && !out.empty() && out.back() != Viseme::Silence) out.push(Viseme::Silence);
        }
    }
}

// --- Recordings -------------------------------------------------------------------------------------------------

LipSyncTrack makeLipSync(Span<const f32> samples, u32 sampleRate, StringView text) {
    LipSyncTrack track;
    if (samples.empty() || sampleRate == 0) return track;
    track.duration = static_cast<f32>(static_cast<f64>(samples.size()) / static_cast<f64>(sampleRate));
    Array<f32> sound;
    resample(samples, sampleRate, sound);
    // Half a frame of nothing on either side: frame i is around i * 10 ms.
    Array<f32> padded;
    padded.resize(sound.size() + kFrame);
    for (u32 i = 0; i < sound.size(); ++i) padded[i + kFrame / 2] = sound[i];
    const u32 frames = sound.size() / kHop + 1;
    Array<Features> features;
    for (u32 i = 0; i < frames && i * kHop + kFrame <= padded.size(); ++i) features.push(analyzeFrame(&padded[i * kHop]));
    if (features.empty()) return track;
    Array<f32> energies;
    for (const Features& f : features) energies.push(f.energy);
    sort(energies.span());
    const f32 reference = max(energies[static_cast<u32>(static_cast<f32>(energies.size() - 1) * 0.95f)], 1e-4f);
    struct Scores {
        f32 cost[kVisemeCount];
    };
    Array<Scores> costs;
    for (const Features& f : features) {
        f32 scores[kVisemeCount];
        score(f, reference, scores);
        Scores s;
        for (u32 v = 0; v < kVisemeCount; ++v) s.cost[v] = -0.6931f * log2(scores[v] + 0.01f);
        costs.push(s);
    }
    const u32 count = costs.size();
    Array<u8> path; // the viseme of each frame
    path.resize(count);

    Array<Viseme> spoken;
    if (!text.empty()) {
        spoken.push(Viseme::Silence);
        visemesOf(text, spoken);
        if (spoken.back() != Viseme::Silence) spoken.push(Viseme::Silence);
    }
    if (spoken.size() > 2 && spoken.size() * 2 < count) {
        // The cheapest way through the known sequence: every frame belongs to one of its shapes, in order. Silences may
        // be left out, and there may be one after any shape.
        struct Step {
            Viseme viseme;
            bool optional;
        };
        Array<Step> steps;
        for (const Viseme v : spoken) {
            if (v != Viseme::Silence && !steps.empty() && !steps.back().optional) steps.push(Step{Viseme::Silence, true});
            steps.push(Step{v, v == Viseme::Silence});
        }
        const u32 n = steps.size();
        // How long shapes last: about 40 ms for consonants, 60 ms and more for vowels. `age` is how long one has lasted.
        constexpr u32 kShort = 3, kLong = 6;
        const auto least = [&](u32 s) { return steps[s].optional ? 1u : isVowel(steps[s].viseme) ? kLong : kShort; };
        Array<f32> cost, next;
        Array<u32> begins, nextBegins; // the frame in which the step was entered
        Array<u32> from;               // per frame and step: the step before and its first frame, packed
        cost.resize(n);
        next.resize(n);
        begins.resize(n);
        nextBegins.resize(n);
        from.resize(count * n);
        // entered[t][s]: the best cost of having finished step s - 1 (or s - 2 over a silence) before frame t. Durations are kept by
        // charging for steps that are left too early.
        for (u32 s = 0; s < n; ++s) cost[s] = s <= 1 && (s == 0 || steps[0].optional) ? costs[0].cost[static_cast<u32>(steps[s].viseme)] : 1e9f, begins[s] = 0;
        for (u32 t = 1; t < count; ++t) {
            for (u32 s = 0; s < n; ++s) {
                f32 best = cost[s];
                u32 previous = s, begin = begins[s];
                for (u32 back = 1; back <= 2 && back <= s; ++back) {
                    if (back == 2 && !steps[s - 1].optional) break;
                    const u32 p = s - back, age = t - begins[p], need = least(p);
                    const f32 hurry = age < need ? 0.8f * square(static_cast<f32>(need - age)) : 0.0f;
                    if (cost[p] + hurry < best) {
                        best = cost[p] + hurry;
                        previous = p;
                        begin = t;
                    }
                }
                next[s] = best + costs[t].cost[static_cast<u32>(steps[s].viseme)];
                // Consonants do not last long.
                if (previous == s && !steps[s].optional && !isVowel(steps[s].viseme) && t - begin > 12) next[s] += 0.3f;
                nextBegins[s] = begin;
                from[t * n + s] = previous;
            }
            swap(cost, next);
            swap(begins, nextBegins);
        }
        u32 at = n - 1;
        if (steps[n - 1].optional && cost[n - 2] < cost[n - 1]) at = n - 2;
        for (u32 t = count; t-- > 0;) {
            path[t] = static_cast<u8>(steps[at].viseme);
            // (Equal shapes in a row stay apart by the change of step.)
            if (t > 0) at = from[t * n + at];
        }
    } else {
        // Without a text: the best shape of each frame, but changing costs something.
        f32 cost[kVisemeCount];
        Array<u8> from;
        from.resize(count * kVisemeCount);
        for (u32 v = 0; v < kVisemeCount; ++v) cost[v] = costs[0].cost[v];
        for (u32 t = 1; t < count; ++t) {
            u32 cheapest = 0;
            for (u32 v = 1; v < kVisemeCount; ++v) cheapest = cost[v] < cost[cheapest] ? v : cheapest;
            f32 next[kVisemeCount];
            for (u32 v = 0; v < kVisemeCount; ++v) {
                const bool stays = cost[v] <= cost[cheapest] + 3.0f;
                next[v] = (stays ? cost[v] : cost[cheapest] + 3.0f) + costs[t].cost[v];
                from[t * kVisemeCount + v] = static_cast<u8>(stays ? v : cheapest);
            }
            for (u32 v = 0; v < kVisemeCount; ++v) cost[v] = next[v];
        }
        u32 at = 0;
        for (u32 v = 1; v < kVisemeCount; ++v) at = cost[v] < cost[at] ? v : at;
        for (u32 t = count; t-- > 0;) {
            path[t] = static_cast<u8>(at);
            if (t > 0) at = from[t * kVisemeCount + at];
        }
    }
    // Shapes of a single frame are mistakes: nobody is that quick.
    for (u32 t = 1; t + 1 < count; ++t) {
        if (path[t] != path[t - 1] && path[t] != path[t + 1]) path[t] = path[t - 1];
    }
    for (u32 t = 0; t < count;) {
        u32 end = t;
        f32 loudest = 0.0f;
        while (end < count && path[end] == path[t]) loudest = max(loudest, features[end++].energy);
        LipSyncTrack::Key key;
        key.time = t == 0 ? 0.0f : (static_cast<f32>(t) - 0.5f) * static_cast<f32>(kHop) / kRate;
        key.viseme = static_cast<Viseme>(path[t]);
        // Lips must close for a P however quiet it is; vowels open with their loudness.
        key.strength = isVowel(key.viseme) ? clamp(0.35f + 0.65f * sqrt(loudest / reference), 0.35f, 1.0f) : 1.0f;
        track.keys.push(key);
        t = end;
    }
    return track;
}

// --- As it comes ------------------------------------------------------------------------------------------------

LipSyncAnalyzer::LipSyncAnalyzer(u32 sampleRate) : m_rate(max(sampleRate, 1000u)) {}

void LipSyncAnalyzer::reset() {
    m_buffer.clear();
    for (f32& w : m_weights) w = 0.0f;
    m_weights[0] = 1.0f;
    m_loudness = 0.0f;
    m_peak = 0.02f;
    m_position = m_last = m_smooth[0] = m_smooth[1] = 0.0f;
}

void LipSyncAnalyzer::push(Span<const f32> samples) {
    const f32 step = static_cast<f32>(m_rate) / kRate;
    // Two gentle low passes do for what is only looked at.
    const f32 pass = step > 1.0f ? 1.0f - exp(-kTwoPi * 6500.0f / static_cast<f32>(m_rate)) : 1.0f;
    for (const f32 sample : samples) {
        m_smooth[0] += (sample - m_smooth[0]) * pass;
        m_smooth[1] += (m_smooth[0] - m_smooth[1]) * pass;
        // m_position: where the next output lies between the last sample (0) and this one (1)
        while (m_position <= 1.0f) {
            m_buffer.push(lerp(m_last, m_smooth[1], m_position));
            m_position += step;
            if (m_buffer.size() >= kFrame) analyze();
        }
        m_position -= 1.0f;
        m_last = m_smooth[1];
    }
}

void LipSyncAnalyzer::analyze() {
    const Features f = analyzeFrame(m_buffer.data());
    m_peak = max(m_peak * 0.9985f, max(f.energy, 0.01f)); // forgets a shout in some seconds
    f32 scores[kVisemeCount];
    score(f, m_peak * 0.9f, scores);
    f32 sum = 0.0f;
    for (f32& s : scores) s = s * s, sum += s; // clearer
    for (u32 v = 0; v < kVisemeCount; ++v) m_weights[v] = lerp(m_weights[v], scores[v] / sum, 0.35f);
    m_loudness = lerp(m_loudness, saturate(f.energy / m_peak), 0.35f);
    const u32 rest = m_buffer.size() - kHop;
    for (u32 i = 0; i < rest; ++i) m_buffer[i] = m_buffer[i + kHop];
    m_buffer.resize(rest);
}

} // namespace nt::animation
