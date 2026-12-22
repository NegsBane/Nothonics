// Notices when the engine becomes slower: runs the benchmarks, compares each with the baseline file and measures again
// what seems slower, because a busy computer makes everything look slow for a moment. Every run is added to a history
// file next to the baseline. A baseline measures everything twice: what differs by itself, such as the work of many
// threads, is allowed to differ more.
#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

using namespace nt;

namespace {

struct Result {
    String name;
    f64 nanoseconds = 0.0; // of the best run
    f64 spread = 0.0;      // percent between two measurements; baselines only
    u32 program = 0;
};

// Lines of name, best time and maybe more columns, with tabs between them; in baselines the third one is the spread
bool parseResults(StringView text, u32 program, Array<Result>& results, bool isBaseline = false) {
    while (!text.empty()) {
        const usize end = text.find("\n");
        StringView line = end == StringView::kNotFound ? text : text.substr(0, end);
        text = end == StringView::kNotFound ? StringView() : text.substr(end + 1);
        while (line.endsWith("\r")) line = line.substr(0, line.size() - 1);
        if (line.empty() || line.startsWith("#")) continue;
        const usize tab = line.find("\t");
        if (tab == StringView::kNotFound || tab == 0) return false;
        StringView rest = line.substr(tab + 1);
        const usize next = rest.find("\t");
        const StringView more = next != StringView::kNotFound ? rest.substr(next + 1) : StringView();
        if (next != StringView::kNotFound) rest = rest.substr(0, next);
        f64 time = 0.0, spread = 0.0;
        if (!parseF64(rest, time) || time < 0.0) return false;
        if (isBaseline && !parseF64(more, spread)) return false;
        results.push({String(line.substr(0, tab)), time, spread, program});
    }
    return true;
}

const Result* find(const Array<Result>& results, StringView name) {
    for (const Result& r : results) {
        if (r.name == name) return &r;
    }
    return nullptr;
}

bool measure(StringView program, u32 index, StringView filter, bool quick, Array<Result>& results) {
    Array<StringView> arguments;
    String filterArgument("--filter=");
    filterArgument.append(filter);
    arguments.push("--plain");
    if (quick) arguments.push("--quick");
    if (!filter.empty()) arguments.push(filterArgument.view());
    String output;
    return platform::runProcess(program, arguments.span(), &output) == 0 && parseResults(output.view(), index, results);
}

// How much slower, in percent; below 0: faster
f64 change(const Result& now, const Result& before) { return before.nanoseconds > 0.0 ? 100.0 * (now.nanoseconds / before.nanoseconds - 1.0) : 0.0; }

NT_PRINTF_FORMAT(1, 2)
void print(const char* format, ...) {
    VaList arguments;
    __builtin_va_start(arguments, format);
    String text;
    text.appendFormatV(format, arguments);
    __builtin_va_end(arguments);
    consolePrint(ConsoleStream::Output, "%s", text.cStr());
}

int selfTest() {
    Array<Result> before, now;
    bool ok = parseResults("# a comment\r\nA.One\t10.5\t11\r\nA.Two\t20\n\n", 0, before) && parseResults("A.One\t21\t30\nB.New\t5\t5\n", 1, now);
    ok = ok && before.size() == 2 && now.size() == 2 && now[1].program == 1 && find(before, "A.Two") && !find(before, "B.New");
    ok = ok && change(now[0], *find(before, "A.One")) == 100.0;
    Array<Result> broken, spread;
    ok = ok && parseResults("A\t1\t2.5\n", 0, spread, true) && spread[0].spread == 2.5 && !parseResults("A\t1\n", 0, broken, true);
    ok = ok && !parseResults("no time\n", 0, broken) && !parseResults("A\tslow\n", 0, broken);
    print(ok ? "ok\n" : "FAILED\n");
    return ok ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    const CommandLine arguments(argc, argv);
    if (arguments.has("self-test")) return selfTest();
    const String baseline(arguments.valueOr("baseline", ""));
    f64 tolerance = 12.0;
    arguments.getF64("tolerance", tolerance);
    const bool update = arguments.has("update"), quick = arguments.has("quick");
    const Span<const StringView> programs = arguments.positional();
    if (programs.empty() || baseline.empty()) {
        print("NtPerf <benchmark programs> --baseline=<file> [--update] [--tolerance=<percent>] [--quick]\n"
              "Measures and compares with the baseline; exit code 1 if something is slower by more than the tolerance (12).\n"
              "--update makes this measurement the baseline.\n");
        return 2;
    }

    Array<Result> before, now;
    Array<u8> file;
    const bool hasBaseline = platform::readFile(baseline.cStr(), file) == platform::FileError::None;
    if (!update && !hasBaseline) {
        print("There is no baseline yet. Make one from a state that is fast enough, with --update (target nt_perf_baseline).\n");
        return 2;
    }
    if (hasBaseline && !parseResults(StringView(reinterpret_cast<const char*>(file.data()), file.size()), 0, before, true)) {
        print("%s is damaged.\n", baseline.cStr());
        if (!update) return 2;
    }

    for (u32 i = 0; i < programs.size(); ++i) {
        const String name = String(platform::pathFileName(programs[i]));
        print("%s...\n", name.cStr());
        if (!measure(programs[i], i, "", quick, now)) {
            print("%s failed.\n", name.cStr());
            return 2;
        }
    }
    for (u32 i = 0; update && i < programs.size(); ++i) {
        print("Once more: %s...\n", String(platform::pathFileName(programs[i])).cStr());
        Array<Result> second;
        if (!measure(programs[i], i, "", quick, second)) return 2;
        for (Result& r : now) {
            const Result* other = find(second, r.name.view());
            if (!other || r.program != i) continue;
            const f64 low = other->nanoseconds < r.nanoseconds ? other->nanoseconds : r.nanoseconds, high = other->nanoseconds + r.nanoseconds - low;
            r.nanoseconds = low;
            r.spread = low > 0.0 ? 100.0 * (high / low - 1.0) : 0.0;
        }
    }
    u32 slower = 0, faster = 0, added = 0;
    for (Result& r : now) {
        const Result* old = find(before, r.name.view());
        if (!old) {
            ++added;
            continue;
        }
        const f64 allowed = tolerance + 2.0 * old->spread;
        for (u32 again = 0; again < 3 && !update && change(r, *old) > allowed; ++again) {
            Array<Result> repeated;
            if (!measure(programs[r.program], r.program, r.name.view(), quick, repeated) || repeated.size() != 1) break;
            if (repeated[0].nanoseconds < r.nanoseconds) r.nanoseconds = repeated[0].nanoseconds;
        }
        const f64 percent = change(r, *old);
        if (percent > allowed) ++slower;
        else if (percent < -allowed) ++faster;
        else continue;
        print("  %s %-44s %12.2f ns, was %12.2f ns (%+.0f%%)\n", percent > 0.0 ? "SLOWER" : "faster", r.name.cStr(), r.nanoseconds, old->nanoseconds, percent);
    }
    u32 gone = 0;
    for (const Result& r : before) gone += find(now, r.name.view()) == nullptr;
    print("%u benchmarks: %u slower, %u faster, %u new, %u gone.\n", now.size(), slower, faster, added, gone);

    // Tab-separated, to be opened as a table
    String history, table;
    char date[DateTime::kTextSize];
    DateTime::local(Timestamp::now()).print(date);
    for (const Result& r : now) {
        table.appendFormat("%s\t%.4f\t%.2f\n", r.name.cStr(), r.nanoseconds, r.spread);
        history.appendFormat("%s\t%s\t%.4f\n", date, r.name.cStr(), r.nanoseconds);
    }
    platform::createDirectory(String(platform::pathParent(baseline)).cStr());
    platform::File log;
    platform::FileInfo info;
    const String historyPath = baseline + ".history.tsv";
    if (platform::fileInfo(historyPath.cStr(), info) != platform::FileError::None) info.size = 0;
    if (!quick && log.open(historyPath.cStr(), platform::FileAccess::Write, platform::FileOpen::CreateOrOpen) == platform::FileError::None) log.writeAt(history.cStr(), history.size(), info.size);
    if (update) {
        if (platform::writeFile(baseline.cStr(), table.cStr(), table.size()) != platform::FileError::None) {
            print("%s cannot be written.\n", baseline.cStr());
            return 2;
        }
        return 0;
    }
    return slower > 0 ? 1 : 0;
}
