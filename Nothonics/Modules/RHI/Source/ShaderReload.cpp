#include <Nothonics/RHI/ShaderReload.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Platform/SystemInfo.h>
#include <Nothonics/Platform/Time.h>

#include "ShaderDependencies.h"

namespace nt::rhi {

#if NT_ENABLE_SHADER_RELOAD

namespace {

constexpr const char* kLog = "Shaders";
constexpr f64 kSettleSeconds = 0.15; // editors save in several steps

} // namespace

struct ShaderReloader::State {
    struct Unit { // a recipe
        String compiler, source;
        Array<String> arguments;
        Array<String> files;
        Array<u8> code; // compiled, but not in use yet
        bool dirty = false;
        bool compiling = false;
        bool failed = false;
    };
    struct Watch {
        String folder; // a key
        platform::FileWatcher watcher;
    };
    struct Job {
        u32 unit = 0;
        platform::Process process;
        String output;
    };

    Device* device = nullptr;
    Array<Unit> units;
    Array<UniquePtr<Watch>> watches;
    Array<UniquePtr<Job>> jobs;
    Array<platform::FileChange> changes;
    String temporary; // our folder for the compiler's output
    u32 maxJobs = 1;
    f64 lastChange = 0.0;
    bool pending = false; // something was compiled since the last replacement

    void addUnits() {
        while (units.size() < shaderRecipeCount(device)) {
            Unit unit;
            StringView rest = shaderRecipe(device, units.size()).view();
            String dependencies;
            for (u32 line = 0; !rest.empty(); ++line) {
                usize end = rest.find('\n');
                if (end == StringView::kNotFound) end = rest.size();
                const StringView text = rest.substr(0, end);
                rest = rest.removePrefix(min(end + 1, rest.size()));
                if (line == 0) {
                    unit.compiler = text;
                } else if (line == 1) {
                    dependencies = text;
                } else if (line == 2) {
                    unit.source = text;
                } else if (!text.empty()) {
                    unit.arguments.push(String(text));
                }
            }
            String list;
            if (platform::readTextFile(dependencies.cStr(), list) == platform::FileError::None) parseDependencies(list, unit.files);
            if (unit.files.empty()) unit.files.push(shaderFileKey(unit.source));
            watch(unit);
            units.push(static_cast<Unit&&>(unit));
        }
    }

    void watch(const Unit& unit) {
        for (const String& file : unit.files) {
            const StringView folder = platform::pathParent(file);
            bool known = false;
            for (const UniquePtr<Watch>& w : watches) known = known || w->folder == folder;
            if (known) continue;
            UniquePtr<Watch> added = makeUnique<Watch>();
            added->folder = folder;
            // A folder that cannot be watched is not tried again.
            (void)added->watcher.start(added->folder.cStr(), false);
            watches.push(static_cast<UniquePtr<Watch>&&>(added));
        }
    }

    void collectChanges() {
        for (const UniquePtr<Watch>& w : watches) {
            changes.clear();
            if (!w->watcher.isWatching() || w->watcher.poll(changes) == 0) continue;
            for (const platform::FileChange& change : changes) {
                if (change.type == platform::FileChangeType::Removed) continue;
                const String key = shaderFileKey(platform::pathJoin(w->folder, change.path));
                for (Unit& unit : units) {
                    for (const String& file : unit.files) {
                        if (!(file == key)) continue;
                        unit.dirty = true;
                        lastChange = platform::secondsNow();
                        break;
                    }
                }
            }
        }
    }

    String outputPath(u32 unit) const { return String::format("%s/%u.spv", temporary.cStr(), unit); }
    String dependencyPath(u32 unit) const { return String::format("%s/%u.d", temporary.cStr(), unit); }

    bool makeFolder() {
        if (!temporary.empty()) return true;
        String base;
        if (platform::knownFolderPath(platform::KnownFolder::Temp, base) != platform::FileError::None) return false;
        for (u32 i = 0; i < 1000; ++i) {
            const String path = String::format("%s/NothonicsShaders%u", base.cStr(), i);
            if (platform::directoryExists(path.cStr()) || platform::createDirectory(path.cStr(), false) != platform::FileError::None) continue;
            temporary = path;
            return true;
        }
        return false;
    }

    void startJobs() {
        for (u32 i = 0; i < units.size() && jobs.size() < maxJobs; ++i) {
            Unit& unit = units[i];
            if (!unit.dirty || unit.compiling) continue;
            unit.dirty = false;
            unit.failed = false;
            unit.code.clear();
            pending = true;
            if (!makeFolder()) {
                unit.failed = true;
                failures = "No folder for compiled shaders in the folder for temporary files\n";
                continue;
            }
            const String output = outputPath(i), dependencies = dependencyPath(i);
            Array<StringView> arguments;
            arguments.push(unit.source.view());
            for (const String& argument : unit.arguments) arguments.push(argument.view());
            arguments.push(StringView("-o"));
            arguments.push(output.view());
            arguments.push(StringView("-depfile"));
            arguments.push(dependencies.view());
            UniquePtr<Job> job = makeUnique<Job>();
            job->unit = i;
            platform::ProcessDesc desc;
            desc.program = unit.compiler;
            desc.arguments = arguments;
            desc.capture = true;
            if (!job->process.start(desc)) {
                unit.failed = true;
                failures += String::format("Could not start %s\n", unit.compiler.cStr());
                continue;
            }
            unit.compiling = true;
            jobs.push(static_cast<UniquePtr<Job>&&>(job));
        }
    }

    void finishJobs() {
        for (u32 j = 0; j < jobs.size();) {
            Job& job = *jobs[j];
            job.process.readOutput(job.output);
            if (job.process.running()) {
                ++j;
                continue;
            }
            job.process.readOutput(job.output);
            Unit& unit = units[job.unit];
            unit.compiling = false;
            String list;
            if (job.process.exitCode() != 0 || platform::readFile(outputPath(job.unit).cStr(), unit.code) != platform::FileError::None) {
                unit.failed = true;
                unit.code.clear();
                // Variants of a file fail alike.
                if (!failures.view().contains(job.output)) failures += job.output.empty() ? StringView("The shader compiler failed\n") : job.output.view();
            } else if (platform::readTextFile(dependencyPath(job.unit).cStr(), list) == platform::FileError::None) {
                parseDependencies(list, unit.files);
                watch(unit);
            }
            jobs.removeAt(j);
        }
    }

    String failures; // since the last replacement

    ~State() {
        for (const UniquePtr<Job>& job : jobs) {
            job->process.kill();
            job->process.wait();
        }
        if (temporary.empty()) return;
        for (u32 i = 0; i < units.size(); ++i) {
            platform::deleteFile(outputPath(i).cStr());
            platform::deleteFile(dependencyPath(i).cStr());
        }
        platform::deleteDirectory(temporary.cStr());
    }
};

ShaderReloader::ShaderReloader() = default;
ShaderReloader::~ShaderReloader() = default;

bool ShaderReloader::start(Device* device) {
    stop();
    if (!device) return false;
    m_state = makeUnique<State>();
    m_state->device = device;
    // The program goes on while shaders compile.
    m_state->maxJobs = max(platform::cpuInfo().logicalProcessors / 2, 1u);
    m_state->addUnits();
    return true;
}

void ShaderReloader::stop() { m_state.reset(); }

void ShaderReloader::update() {
    if (!m_state) return;
    State& s = *m_state;
    s.addUnits();
    s.collectChanges();
    s.finishJobs();
    bool waiting = !s.jobs.empty();
    for (const State::Unit& unit : s.units) waiting = waiting || unit.dirty;
    if (waiting) {
        if (platform::secondsNow() - s.lastChange >= kSettleSeconds) s.startJobs();
        return;
    }
    if (!s.pending) return;
    s.pending = false;
    bool failed = false;
    for (const State::Unit& unit : s.units) failed = failed || unit.failed;
    if (failed) {
        // (Nothing new if a file was fixed and another one still has its errors.)
        if (!s.failures.empty()) m_errors = s.failures;
        s.failures.clear();
        NT_LOG_ERROR(kLog, "The changed shaders have errors, the old ones stay:\n%s", m_errors.cStr());
        return;
    }
    s.failures.clear();
    m_errors.clear();
    Array<ShaderReplacement> replacements;
    for (u32 i = 0; i < s.units.size(); ++i) {
        if (!s.units[i].code.empty()) replacements.push({i, s.units[i].code});
    }
    if (replacements.empty()) return;
    if (replaceShaders(s.device, replacements, m_errors)) {
        ++m_reloads;
        NT_LOG_INFO(kLog, "%u shaders changed", replacements.size());
    } else {
        NT_LOG_ERROR(kLog, "The changed shaders cannot be used, the old ones stay: %s", m_errors.cStr());
    }
    // (Refused code is not tried again: only another change can help.)
    for (State::Unit& unit : s.units) unit.code.clear();
}

bool ShaderReloader::compiling() const {
    if (!m_state) return false;
    if (m_state->pending || !m_state->jobs.empty()) return true;
    for (const State::Unit& unit : m_state->units) {
        if (unit.dirty) return true;
    }
    return false;
}

#else

struct ShaderReloader::State {};
ShaderReloader::ShaderReloader() = default;
ShaderReloader::~ShaderReloader() = default;
bool ShaderReloader::start(Device*) { return false; }
void ShaderReloader::stop() {}
void ShaderReloader::update() {}
bool ShaderReloader::compiling() const { return false; }

u32 shaderRecipeCount(const Device*) { return 0; }
const String& shaderRecipe(const Device*, u32) {
    static const String none;
    return none;
}
bool replaceShaders(Device*, Span<const ShaderReplacement>, String& error) {
    error = "This build cannot reload shaders";
    return false;
}

#endif

u32 ShaderReloader::reloads() const { return m_reloads; }
const String& ShaderReloader::errors() const { return m_errors; }

} // namespace nt::rhi
