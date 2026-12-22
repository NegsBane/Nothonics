#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Profiler.h>

namespace nt::profiler {

// --- Capture analysis and serialization (always available) --------------------------------------

u32 Capture::frameCount() const {
    u32 frames = 0;
    for (const CaptureThread& thread : threads) {
        for (const CaptureEvent& event : thread.events) {
            frames += event.type == EventType::Frame ? 1 : 0;
        }
    }
    return frames;
}

Array<ZoneStatistics> Capture::zoneStatistics() const {
    Array<ZoneStatistics> statistics;
    statistics.resize(names.size());
    for (u32 i = 0; i < names.size(); ++i) {
        statistics[i].name = names[i].view();
        statistics[i].minimum = Duration{kMaxI64};
    }
    for (const CaptureThread& thread : threads) {
        struct Open {
            u32 name;
            i64 start;
        };
        Array<Open> stack;
        for (const CaptureEvent& event : thread.events) {
            if (event.type == EventType::ZoneBegin) {
                stack.push(Open{event.nameIndex, event.time});
            } else if (event.type == EventType::ZoneEnd && !stack.empty()) {
                const Open open = stack.back();
                stack.pop();
                ZoneStatistics& entry = statistics[open.name];
                const Duration length{event.time - open.start};
                ++entry.count;
                entry.total += length;
                entry.minimum = length < entry.minimum ? length : entry.minimum;
                entry.maximum = length > entry.maximum ? length : entry.maximum;
            }
        }
    }
    Array<ZoneStatistics> zones;
    for (const ZoneStatistics& entry : statistics) {
        if (entry.count > 0) {
            zones.push(entry);
        }
    }
    sort(zones.span(), [](const ZoneStatistics& a, const ZoneStatistics& b) { return a.total > b.total; });
    return zones;
}

f64 Capture::counterTotal(StringView name) const {
    f64 total = 0.0;
    for (const CaptureThread& thread : threads) {
        for (const CaptureEvent& event : thread.events) {
            if (event.type == EventType::Counter && names[event.nameIndex].view() == name) {
                total += event.value;
            }
        }
    }
    return total;
}

namespace {
constexpr u32 kMagic = 0x4350544E; // "NTPC"
constexpr u32 kVersion = 1;
} // namespace

// Layout: magic u32, version u32, duration varint, dropped varint, name count varint, names
// (length-prefixed), thread count varint, then per thread: id varint, name, event count varint,
// and per event: type u8, name index varint (not for frames), time delta zigzag varint, value
// f64 (plots and counters only).
Array<u8> Capture::serialize() const {
    BinaryWriter writer;
    writer.write(kMagic);
    writer.write(kVersion);
    writer.writeVarI64(duration.nanoseconds);
    writer.writeVarU64(droppedEvents);
    writer.writeVarU64(names.size());
    for (const String& name : names) {
        writer.writeString(name);
    }
    writer.writeVarU64(threads.size());
    for (const CaptureThread& thread : threads) {
        writer.writeVarU64(thread.threadId);
        writer.writeString(thread.name);
        writer.writeVarU64(thread.events.size());
        i64 previous = 0;
        for (const CaptureEvent& event : thread.events) {
            writer.write(static_cast<u8>(event.type));
            if (event.type != EventType::Frame) {
                writer.writeVarU64(event.nameIndex);
            }
            writer.writeVarI64(event.time - previous);
            previous = event.time;
            if (event.type == EventType::Plot || event.type == EventType::Counter) {
                writer.write(event.value);
            }
        }
    }
    Array<u8> bytes;
    bytes.resize(static_cast<u32>(writer.size()));
    copyMemory(bytes.data(), writer.bytes().data(), writer.size());
    return bytes;
}

Result<Capture> Capture::deserialize(Span<const u8> data) {
    BinaryReader reader(data);
    if (reader.read<u32>() != kMagic) {
        return makeError("Not a Nothonics profiler capture");
    }
    if (reader.read<u32>() != kVersion) {
        return makeError("Unsupported capture version");
    }
    Capture capture;
    capture.duration = Duration{reader.readVarI64()};
    capture.droppedEvents = reader.readVarU64();
    const u64 nameCount = reader.readVarU64();
    for (u64 i = 0; i < nameCount && !reader.failed(); ++i) {
        capture.names.push(String(reader.readString()));
    }
    const u64 threadCount = reader.readVarU64();
    for (u64 t = 0; t < threadCount && !reader.failed(); ++t) {
        CaptureThread& thread = capture.threads.emplace();
        thread.threadId = reader.readVarU64();
        thread.name = reader.readString();
        const u64 eventCount = reader.readVarU64();
        i64 time = 0;
        for (u64 e = 0; e < eventCount && !reader.failed(); ++e) {
            CaptureEvent event{};
            event.type = static_cast<EventType>(reader.read<u8>());
            if (event.type > EventType::Counter) {
                return makeError("Corrupt capture: unknown event type");
            }
            if (event.type != EventType::Frame) {
                event.nameIndex = static_cast<u32>(reader.readVarU64());
                if (event.nameIndex >= capture.names.size()) {
                    return makeError("Corrupt capture: bad name index");
                }
            }
            time += reader.readVarI64();
            event.time = time;
            if (event.type == EventType::Plot || event.type == EventType::Counter) {
                event.value = reader.read<f64>();
            }
            thread.events.push(event);
        }
    }
    if (reader.failed()) {
        return makeError("Truncated capture");
    }
    return capture;
}

#if NT_ENABLE_PROFILER

// --- Recording ----------------------------------------------------------------------------------

namespace {

constexpr u32 kMaxEventsPerThread = 4u << 20;

struct RawEvent {
    i64 time;
    const char* name;
    f64 value;
    EventType type;
};

struct ThreadBuffer {
    u64 threadId = 0;
    char name[64] = {};
    SpinLock lock; // held by the owner while appending and by the collector while draining
    Array<RawEvent> events;
    u64 dropped = 0;
    ThreadBuffer* next = nullptr;
};

constinit Atomic<bool> g_capturing{false};
constinit Atomic<i64> g_captureStart{0};
constinit SpinLock g_registryLock;
constinit ThreadBuffer* g_buffers = nullptr;

thread_local ThreadBuffer* t_buffer = nullptr;

ThreadBuffer& threadBuffer() {
    if (!t_buffer) {
        // Buffers live for the whole process: threads may exit, but their events stay collectable.
        ThreadBuffer* buffer = newObject<ThreadBuffer>(heapAllocator());
        buffer->threadId = currentThreadId();
        SpinLockGuard guard(g_registryLock);
        buffer->next = g_buffers;
        g_buffers = buffer;
        t_buffer = buffer;
    }
    return *t_buffer;
}

void record(EventType type, const char* name, f64 value) {
    if (!g_capturing.load(MemoryOrder::Relaxed)) {
        return;
    }
    const i64 now = Instant::now().nanoseconds;
    ThreadBuffer& buffer = threadBuffer();
    SpinLockGuard guard(buffer.lock);
    if (buffer.events.size() >= kMaxEventsPerThread) {
        ++buffer.dropped;
        return;
    }
    buffer.events.push(RawEvent{now, name, value, type});
}

} // namespace

void beginZone(const char* name) { record(EventType::ZoneBegin, name, 0.0); }
void endZone() { record(EventType::ZoneEnd, nullptr, 0.0); }
void frameMark() { record(EventType::Frame, nullptr, 0.0); }
void plot(const char* name, f64 value) { record(EventType::Plot, name, value); }
void counterAdd(const char* name, f64 delta) { record(EventType::Counter, name, delta); }

void setThreadName(const char* name) {
    ThreadBuffer& buffer = threadBuffer();
    SpinLockGuard guard(buffer.lock);
    usize i = 0;
    for (; name[i] != '\0' && i + 1 < sizeof(buffer.name); ++i) {
        buffer.name[i] = name[i];
    }
    buffer.name[i] = '\0';
}

void startCapture() {
    SpinLockGuard guard(g_registryLock);
    for (ThreadBuffer* buffer = g_buffers; buffer; buffer = buffer->next) {
        SpinLockGuard bufferGuard(buffer->lock);
        buffer->events.clear();
        buffer->dropped = 0;
    }
    g_captureStart.store(Instant::now().nanoseconds);
    g_capturing.store(true);
}

bool isCapturing() { return g_capturing.load(); }

Capture stopCapture() {
    g_capturing.store(false);
    const i64 start = g_captureStart.load();
    Capture capture;
    capture.duration = Duration{Instant::now().nanoseconds - start};

    // Names are recorded as pointers; merge equal strings (literals may be duplicated per module).
    HashMap<const char*, u32> byPointer;
    HashMap<StringView, u32> byText;
    auto nameIndex = [&](const char* name) -> u32 {
        if (const u32* index = byPointer.find(name)) {
            return *index;
        }
        const StringView text(name);
        u32 index;
        if (const u32* existing = byText.find(text)) {
            index = *existing;
        } else {
            index = capture.names.size();
            capture.names.push(String(text));
            byText.insert(text, index);
        }
        byPointer.insert(name, index);
        return index;
    };

    SpinLockGuard guard(g_registryLock);
    for (ThreadBuffer* buffer = g_buffers; buffer; buffer = buffer->next) {
        SpinLockGuard bufferGuard(buffer->lock);
        capture.droppedEvents += buffer->dropped;
        if (buffer->events.empty()) {
            continue;
        }
        CaptureThread& thread = capture.threads.emplace();
        thread.threadId = buffer->threadId;
        thread.name = buffer->name;
        thread.events.reserve(buffer->events.size());
        Array<u32> openZones; // zone-end events carry the name of the zone they close
        for (const RawEvent& raw : buffer->events) {
            CaptureEvent event{raw.time - start, 0, raw.type, raw.value};
            if (raw.type == EventType::ZoneBegin) {
                event.nameIndex = nameIndex(raw.name);
                openZones.push(event.nameIndex);
            } else if (raw.type == EventType::ZoneEnd) {
                if (openZones.empty()) {
                    continue; // the zone began before the capture started
                }
                event.nameIndex = openZones.back();
                openZones.pop();
            } else if (raw.type != EventType::Frame) {
                event.nameIndex = nameIndex(raw.name);
            }
            thread.events.push(event);
        }
        buffer->events.clear();
    }
    return capture;
}

#endif

} // namespace nt::profiler
