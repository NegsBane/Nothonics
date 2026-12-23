#include "Mixer.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Platform/Audio.h>
#include <Nothonics/Platform/Time.h>

namespace nt::audio {

namespace {

constexpr const char* kLog = "Audio";

// A sound that is read from its file while it plays. Belongs to the thread that reads, until the voice is done.
struct Stream {
    Sound sound;
    PlayOrder order;
    BlockCache cache;
    Atomic<u32> done{0};
};

void prepareCache(const Sound& sound, BlockCache& cache, u32 slots) {
    cache.slotCount = slots;
    for (u32 i = 0; i < slots; ++i) cache.slots[i].samples.resize(kBlockFrames * sound.info().channels);
    cache.scratch.resize(sound.data()->scratchBytes()); // the mixer must not have to allocate
}

} // namespace

struct AudioSystem::Impl {
    struct Slot {
        u32 generation = 1;
        bool used = false, spatial = false, loop = false;
        BusId bus = kMasterBus;
        Stream* stream = nullptr;
    };
    struct BusInfo {
        String name;
        f32 volume = 1.0f;
        bool muted = false;
        u32 effects = 0;
    };
    struct EffectSlot {
        EffectUnit* unit = nullptr;
        u32 generation = 1;
        BusId bus = 0;
    };

    AudioSystemDesc desc;
    Mixer mixer;
    platform::AudioDevice device;
    String output; // the device's id
    Array<UniquePtr<HeadData>> heads; // all that were set: the mixer may still use one
    platform::Mutex renderMutex; // the device's thread against update() when the device has stopped
    Atomic<u32> ready{0};
    Array<Slot> slots;
    Array<u32> freeSlots;
    Array<Command> waiting; // when the queue is full
    Array<BusInfo> buses;
    Array<EffectSlot> effects;
    Pcg32 random{0x50A1D};
    f64 seconds = 0.0;
    // Time goes on without a device, or when it does not ask for samples
    u64 lastTime = 0;
    f64 stalled = 0.0, owed = 0.0;
    bool rendered = false; // by render()
    // Streams
    platform::Thread thread;
    platform::Semaphore wake;
    Atomic<u32> stopThread{0};
    Atomic<u32> rounds{0}; // through all streams
    SpscQueue<Stream*, 1024> newStreams;
    Array<Stream*> streams; // the thread's

    void send(const Command& command) {
        if (!waiting.empty() || !mixer.commands.push(command)) waiting.push(command);
    }
    void flush() {
        u32 sent = 0;
        while (sent < waiting.size() && mixer.commands.push(waiting[sent])) ++sent;
        if (sent == waiting.size()) {
            waiting.clear();
            return;
        }
        for (u32 i = sent; i < waiting.size(); ++i) waiting[i - sent] = waiting[i];
        waiting.resize(waiting.size() - sent);
    }
    bool alive(VoiceId voice) const { return voice.index < slots.size() && slots[voice.index].used && slots[voice.index].generation == voice.generation; }
    // A command for a voice; type Start and index kMaxU32 if it is gone.
    bool command(VoiceId voice, Command::Type type, Command& out) const {
        if (!alive(voice)) return false;
        out.type = type;
        out.index = voice.index;
        out.generation = voice.generation;
        return true;
    }

    void collect() {
        u32 index = 0;
        while (mixer.finished.pop(index)) {
            Voice& v = *mixer.voices[index];
            Slot& slot = slots[index];
            release(v, slot);
            slot.used = false;
            ++slot.generation;
            freeSlots.push(index);
        }
        EffectUnit* effect = nullptr;
        while (mixer.removedEffects.pop(effect)) destroyEffect(effect);
    }
    void release(Voice& v, Slot& slot) {
        if (slot.stream) slot.stream->done.store(1, MemoryOrder::Release);
        else if (v.cache) deleteObject(heapAllocator(), v.cache);
        slot.stream = nullptr;
        v.cache = nullptr;
        v.sound = Sound();
    }

    bool openDevice(u32 rate, u32 channels) {
        platform::AudioDesc d;
        d.sampleRate = rate;
        d.channels = channels;
        d.device = output.empty() ? nullptr : output.cStr();
        d.callback = &Impl::deviceCallback;
        d.user = this;
        return device.open(d);
    }

    EffectId addEffect(BusId bus, EffectKind kind, const void* settings);
    void setEffect(EffectId effect, EffectKind kind, const void* settings, usize size);

    void readStreams() {
        Stream* added = nullptr;
        while (newStreams.pop(added)) streams.push(added);
        for (u32 i = 0; i < streams.size();) {
            Stream* stream = streams[i];
            if (stream->done.load(MemoryOrder::Acquire)) {
                deleteObject(heapAllocator(), stream);
                streams[i] = streams.back();
                streams.pop();
                continue;
            }
            fillStream(*stream->sound.data(), stream->order, stream->cache);
            ++i;
        }
    }
    static void streamThread(void* user) {
        Impl& self = *static_cast<Impl*>(user);
        while (!self.stopThread.load(MemoryOrder::Acquire)) {
            self.readStreams();
            self.rounds.fetchAdd(1, MemoryOrder::Release);
            self.wake.acquireFor(0.02);
        }
    }
    static void deviceCallback(f32* samples, u32 frames, u32 channels, void* user) {
        Impl& self = *static_cast<Impl*>(user);
        if (!self.ready.load(MemoryOrder::Acquire) || channels != self.mixer.channels) {
            zeroMemory(samples, sizeof(f32) * frames * channels);
            return;
        }
        platform::MutexGuard guard(self.renderMutex);
        self.mixer.render(samples, frames);
    }
};

AudioSystem::AudioSystem() = default;
AudioSystem::~AudioSystem() { shutdown(); }

bool AudioSystem::initialize(const AudioSystemDesc& desc) {
    shutdown();
    if (desc.sampleRate < 8000 || desc.sampleRate > 192000 || (desc.channels != 2 && desc.channels != 4 && desc.channels != 6 && desc.channels != 8) || desc.maxVoices == 0 ||
        desc.maxVoices > 4096) {
        NT_LOG_ERROR(kLog, "Impossible audio settings");
        return false;
    }
    m = makeUnique<Impl>();
    m->desc = desc;
    u32 rate = desc.sampleRate, channels = desc.channels;
    if (desc.device) {
        if (desc.output) m->output = String(desc.output);
        const bool open = m->openDevice(rate, channels) || (channels != 2 && m->openDevice(rate, 2));
        if (open) {
            rate = m->device.format().sampleRate;
            channels = m->device.format().channels;
            NT_LOG_INFO(kLog, "Audio output: %u Hz, %u channels", rate, channels);
        } else {
            NT_LOG_WARNING(kLog, "No audio output: sounds play silently");
        }
    }
    m->mixer.initialize(rate, channels, desc.maxVoices, desc.maxAudible);
    m->slots.resize(desc.maxVoices);
    m->freeSlots.reserve(desc.maxVoices);
    for (u32 i = desc.maxVoices; i-- > 0;) m->freeSlots.push(i);
    m->buses.push({});
    m->buses[kMasterBus].name = String("Master");
    addEffect(kMasterBus, LimiterDesc{});
    m->ready.store(1, MemoryOrder::Release);
    return true;
}

void AudioSystem::shutdown() {
    if (!m) return;
    m->device.close(); // the mixer is ours from here on
    if (m->thread.joinable()) {
        m->stopThread.store(1, MemoryOrder::Release);
        m->wake.release();
        m->thread.join();
    }
    for (u32 i = 0; i < m->slots.size(); ++i) m->release(*m->mixer.voices[i], m->slots[i]);
    m->readStreams(); // all are done
    EffectUnit* removed = nullptr;
    while (m->mixer.removedEffects.pop(removed)) {} // still listed below
    for (const Impl::EffectSlot& e : m->effects) destroyEffect(e.unit);
    m.reset();
}

void AudioSystem::update(f64 deltaSeconds) {
    if (!m) return;
    m->seconds += deltaSeconds;
    m->flush();
    const u64 now = m->mixer.time.load(MemoryOrder::Acquire);
    m->stalled = now == m->lastTime ? m->stalled + deltaSeconds : 0.0;
    const bool alone = !m->device.isOpen() && !m->rendered;
    if (alone || (m->device.isOpen() && m->stalled > 0.4)) { // before the first click on a Web page, for example
        m->owed = min(m->owed + deltaSeconds * m->mixer.sampleRate, 0.25 * m->mixer.sampleRate);
        if (m->renderMutex.tryLock()) {
            m->mixer.render(nullptr, static_cast<u32>(m->owed));
            m->owed -= floor(m->owed);
            m->renderMutex.unlock();
        }
        m->lastTime = m->mixer.time.load(MemoryOrder::Relaxed);
    } else {
        m->lastTime = now;
    }
    m->collect();
}

bool AudioSystem::setOutput(const char* device) {
    if (!m || !m->desc.device) return false;
    m->device.close(); // the voices stay where they are
    m->output = String(device ? device : "");
    // The mixer keeps its rate and channels: the system converts them
    if (m->openDevice(m->mixer.sampleRate, m->mixer.channels)) return true;
    NT_LOG_WARNING(kLog, "No audio output: sounds play silently");
    return false;
}
StringView AudioSystem::output() const { return m ? m->output.view() : StringView(); }

bool AudioSystem::hasDevice() const { return m && m->device.isOpen(); }
u32 AudioSystem::sampleRate() const { return m ? m->mixer.sampleRate : 0; }
u32 AudioSystem::channels() const { return m ? m->mixer.channels : 0; }

// --- Voices ------------------------------------------------------------------------------------------------------

VoiceId AudioSystem::play(const Sound& sound, const VoiceDesc& desc) {
    if (!m || !sound) return {};
    if (m->freeSlots.empty()) m->collect();
    if (m->freeSlots.empty()) return {};
    const u32 index = m->freeSlots.back();
    m->freeSlots.pop();
    Impl::Slot& slot = m->slots[index];
    slot.used = true;
    Voice& v = *m->mixer.voices[index]; // the mixer leaves it alone until it gets the command
    v.sound = sound;
    v.desc = desc;
    if (v.desc.bus >= m->buses.size()) v.desc.bus = kMasterBus;
    if (v.desc.sendBus >= m->buses.size()) v.desc.sendBus = kNoBus;
    v.generation = slot.generation;
    slot.bus = v.desc.bus;
    slot.spatial = desc.spatial;
    slot.loop = desc.loop;
    v.loudness.store(0.0f, MemoryOrder::Relaxed);
    v.seconds.store(desc.start, MemoryOrder::Relaxed);
    const Sound::Data& data = *sound.data();
    if (data.isFile()) {
        Stream* stream = newObject<Stream>(heapAllocator());
        stream->sound = sound;
        stream->order = PlayOrder(sound.info(), desc.loop);
        prepareCache(sound, stream->cache, BlockCache::kStreamSlots);
        if (stream->cache.file.open(data.path.cStr(), platform::FileAccess::Read) != platform::FileError::None) NT_LOG_WARNING(kLog, "Could not open %s", data.path.cStr());
        const u64 place = static_cast<u64>(max(desc.start, 0.0) * sound.info().sampleRate);
        stream->cache.wanted.store(stream->order.blockPlaceAt(place > Resampler::kBefore ? place - Resampler::kBefore : 0), MemoryOrder::Relaxed);
        fillStream(data, stream->order, stream->cache, 2); // enough to start at once
        v.cache = &stream->cache;
        slot.stream = stream;
        if (!m->thread.joinable()) m->thread.start(&Impl::streamThread, m.get(), {.name = "Audio streams", .priority = platform::ThreadPriority::High});
        while (!m->newStreams.push(stream)) platform::yieldThread();
        m->wake.release();
    } else if (data.encoding == Sound::Data::Encoding::Qoa) {
        v.cache = newObject<BlockCache>(heapAllocator());
        prepareCache(sound, *v.cache, BlockCache::kMemorySlots);
    }
    Command command;
    command.index = index;
    command.generation = slot.generation;
    m->send(command);
    return {index, slot.generation};
}

VoiceId AudioSystem::play(SoundEvent& event) {
    if (!m || event.sounds.empty() || m->seconds - event.m_lastTime < static_cast<f64>(event.cooldown)) return {};
    for (u32 i = 0; i < event.m_playing.size();) {
        if (isPlaying(event.m_playing[i])) ++i;
        else event.m_playing.removeAt(i);
    }
    if (event.maxPlaying > 0) {
        while (event.m_playing.size() >= event.maxPlaying) {
            stop(event.m_playing[0], 0.03f);
            event.m_playing.removeAt(0);
        }
    }
    const u32 count = event.sounds.size();
    u32 take = m->random.nextU32() % count;
    if (count > 1 && take == event.m_last) take = (take + 1 + m->random.nextU32() % (count - 1)) % count;
    event.m_last = take;
    event.m_lastTime = m->seconds;
    VoiceDesc desc = event.voice;
    const auto between = [&](f32 low, f32 high) { return low + (high - low) * static_cast<f32>(m->random.nextU32() >> 8) / 16777216.0f; };
    desc.volume *= between(event.volumeLow, event.volumeHigh);
    desc.pitch *= between(event.pitchLow, event.pitchHigh);
    const VoiceId voice = play(event.sounds[take], desc);
    if (voice.valid()) event.m_playing.push(voice);
    return voice;
}

VoiceId AudioSystem::playAt(SoundEvent& event, Vec3 position, Vec3 velocity) {
    const VoiceDesc before = event.voice;
    event.voice.spatial = true;
    event.voice.position = position;
    event.voice.velocity = velocity;
    const VoiceId voice = play(event);
    event.voice = before;
    return voice;
}

void AudioSystem::stop(VoiceId voice, f32 fadeSeconds) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Stop, c)) return;
    c.values[0] = fadeSeconds;
    m->send(c);
}
void AudioSystem::stopAll(f32 fadeSeconds) {
    if (!m) return;
    Command c;
    c.type = Command::Type::StopAll;
    c.values[0] = fadeSeconds;
    m->send(c);
}
bool AudioSystem::isPlaying(VoiceId voice) const { return m && m->alive(voice); }
void AudioSystem::setVolume(VoiceId voice, f32 volume, f32 fadeSeconds) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Volume, c)) return;
    c.values[0] = max(volume, 0.0f);
    c.values[1] = fadeSeconds;
    m->send(c);
}
void AudioSystem::setPitch(VoiceId voice, f32 pitch) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Pitch, c)) return;
    c.values[0] = pitch;
    m->send(c);
}
void AudioSystem::setPan(VoiceId voice, f32 pan) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Pan, c)) return;
    c.values[0] = pan;
    m->send(c);
}
void AudioSystem::setPaused(VoiceId voice, bool paused) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Pause, c)) return;
    c.other = paused;
    m->send(c);
}
void AudioSystem::setPosition(VoiceId voice, Vec3 position, Vec3 velocity, Vec3 direction) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Position, c)) return;
    const Vec3 all[] = {position, velocity, direction};
    copyMemory(c.values, all, sizeof(all));
    m->send(c);
}
void AudioSystem::setOcclusion(VoiceId voice, f32 amount) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Occlusion, c)) return;
    c.values[0] = clamp(amount, 0.0f, 1.0f);
    m->send(c);
}
void AudioSystem::setSend(VoiceId voice, f32 amount) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Send, c)) return;
    c.values[0] = amount;
    m->send(c);
}
void AudioSystem::seek(VoiceId voice, f64 seconds) {
    Command c;
    if (!m || !m->command(voice, Command::Type::Seek, c)) return;
    c.values[0] = static_cast<f32>(seconds);
    m->send(c);
}
f64 AudioSystem::position(VoiceId voice) const { return m && m->alive(voice) ? m->mixer.voices[voice.index]->seconds.load(MemoryOrder::Relaxed) : 0.0; }

void AudioSystem::setListener(const Listener& listener) {
    if (!m) return;
    Command c;
    c.type = Command::Type::SetListener;
    static_assert(sizeof(Listener) == sizeof(c.values));
    copyMemory(c.values, &listener, sizeof(listener));
    m->send(c);
}
void AudioSystem::shiftOrigin(Vec3 offset) {
    if (!m) return;
    Command c;
    c.type = Command::Type::ShiftOrigin;
    copyMemory(c.values, &offset, sizeof(offset));
    m->send(c);
}
void AudioSystem::setHeadphones(bool headphones) {
    if (!m) return;
    Command c;
    c.type = Command::Type::Headphones;
    c.other = headphones;
    m->send(c);
}

void AudioSystem::setHeadData(const HeadData& head) {
    if (!m) return;
    Command c;
    c.type = Command::Type::Head;
    if (head.valid()) {
        m->heads.push(makeUnique<HeadData>(head.resampled(m->mixer.sampleRate)));
        c.head = m->heads.back().get();
    }
    m->send(c);
}

// --- Buses -------------------------------------------------------------------------------------------------------

BusId AudioSystem::createBus(StringView name, BusId parent) {
    if (!m || m->buses.size() >= kMaxBuses || parent >= m->buses.size()) return kNoBus;
    const BusId bus = m->buses.size();
    Impl::BusInfo info;
    info.name = String(name);
    m->buses.push(move(info));
    Command c;
    c.type = Command::Type::CreateBus;
    c.index = bus;
    c.other = parent;
    m->send(c);
    return bus;
}
BusId AudioSystem::findBus(StringView name) const {
    for (u32 i = 0; m && i < m->buses.size(); ++i) {
        if (m->buses[i].name == name) return i;
    }
    return kNoBus;
}
u32 AudioSystem::busCount() const { return m ? m->buses.size() : 0; }
StringView AudioSystem::busName(BusId bus) const { return m && bus < m->buses.size() ? m->buses[bus].name.view() : StringView(); }
void AudioSystem::setBusVolume(BusId bus, f32 volume, f32 fadeSeconds) {
    if (!m || bus >= m->buses.size()) return;
    m->buses[bus].volume = max(volume, 0.0f);
    Command c;
    c.type = Command::Type::BusVolume;
    c.index = bus;
    c.values[0] = m->buses[bus].muted ? 0.0f : m->buses[bus].volume;
    c.values[1] = fadeSeconds;
    m->send(c);
}
f32 AudioSystem::busVolume(BusId bus) const { return m && bus < m->buses.size() ? m->buses[bus].volume : 0.0f; }
void AudioSystem::setBusMuted(BusId bus, bool muted) {
    if (!m || bus >= m->buses.size()) return;
    m->buses[bus].muted = muted;
    setBusVolume(bus, m->buses[bus].volume);
}
void AudioSystem::setBusPaused(BusId bus, bool paused) {
    if (!m || bus >= m->buses.size()) return;
    Command c;
    c.type = Command::Type::BusPause;
    c.index = bus;
    c.other = paused;
    m->send(c);
}
f32 AudioSystem::busPeak(BusId bus) const { return m && bus < m->buses.size() ? m->mixer.buses[bus].peak.load(MemoryOrder::Relaxed) : 0.0f; }
void AudioSystem::duck(BusId bus, BusId by, f32 depthDecibels, f32 thresholdDecibels, f32 attack, f32 release) {
    if (!m || bus >= m->buses.size() || by >= m->buses.size() || bus == by) return;
    Command c;
    c.type = Command::Type::Duck;
    c.index = bus;
    c.other = depthDecibels < 0.0f ? by : kNoBus;
    c.values[0] = depthDecibels;
    c.values[1] = thresholdDecibels;
    c.values[2] = attack;
    c.values[3] = release;
    m->send(c);
}

EffectId AudioSystem::Impl::addEffect(BusId bus, EffectKind kind, const void* settings) {
    if (bus >= buses.size() || buses[bus].effects >= kMaxBusEffects) return {};
    ++buses[bus].effects;
    u32 index = 0;
    while (index < effects.size() && effects[index].unit) ++index;
    if (index == effects.size()) effects.push({});
    EffectSlot& slot = effects[index];
    slot.unit = makeEffect(kind, settings, mixer.channels, static_cast<f32>(mixer.sampleRate));
    slot.bus = bus;
    Command c;
    c.type = Command::Type::AddEffect;
    c.index = bus;
    c.effect = slot.unit;
    send(c);
    return {index, slot.generation};
}
void AudioSystem::Impl::setEffect(EffectId effect, EffectKind kind, const void* settings, usize size) {
    if (effect.index >= effects.size()) return;
    const EffectSlot& slot = effects[effect.index];
    if (slot.generation != effect.generation || !slot.unit || slot.unit->kind() != kind) return;
    Command c;
    c.type = Command::Type::SetEffect;
    c.effect = slot.unit;
    copyMemory(c.values, settings, size);
    send(c);
}
#define NT_AUDIO_EFFECT(Kind, Desc)                                                                                                   \
    static_assert(sizeof(Desc) <= sizeof(Command::values));                                                                           \
    EffectId AudioSystem::addEffect(BusId bus, const Desc& desc) { return m ? m->addEffect(bus, EffectKind::Kind, &desc) : EffectId{}; } \
    void AudioSystem::setEffect(EffectId effect, const Desc& desc) {                                                                  \
        if (m) m->setEffect(effect, EffectKind::Kind, &desc, sizeof(desc));                                                           \
    }
NT_AUDIO_EFFECT(Filter, FilterDesc)
NT_AUDIO_EFFECT(Reverb, ReverbDesc)
NT_AUDIO_EFFECT(Delay, DelayDesc)
NT_AUDIO_EFFECT(Compressor, CompressorDesc)
NT_AUDIO_EFFECT(Limiter, LimiterDesc)
#undef NT_AUDIO_EFFECT

void AudioSystem::removeEffect(EffectId effect) {
    if (!m || effect.index >= m->effects.size() || m->effects[effect.index].generation != effect.generation || !m->effects[effect.index].unit) return;
    Impl::EffectSlot& slot = m->effects[effect.index];
    --m->buses[slot.bus].effects;
    Command c;
    c.type = Command::Type::RemoveEffect;
    c.index = slot.bus;
    c.effect = slot.unit;
    m->send(c);
    slot.unit = nullptr; // comes back through removedEffects
    ++slot.generation;
}

// --- Mixer -------------------------------------------------------------------------------------------------------

u64 AudioSystem::time() const { return m ? m->mixer.time.load(MemoryOrder::Acquire) : 0; }

AudioStats AudioSystem::stats() const {
    AudioStats s;
    if (!m) return s;
    s.voices = m->mixer.playingCount.load(MemoryOrder::Relaxed);
    s.audible = m->mixer.audibleCount.load(MemoryOrder::Relaxed);
    s.load = m->mixer.load.load(MemoryOrder::Relaxed);
    s.streamGaps = m->mixer.streamGaps.load(MemoryOrder::Relaxed);
    s.time = time();
    return s;
}

void AudioSystem::listVoices(Array<VoiceInfo>& voices) const {
    voices.clear();
    for (u32 i = 0; m && i < m->slots.size(); ++i) {
        const Impl::Slot& slot = m->slots[i];
        if (!slot.used) continue;
        const Voice& v = *m->mixer.voices[i];
        voices.push({{i, slot.generation}, slot.bus, v.seconds.load(MemoryOrder::Relaxed), v.sound.info().seconds(), v.loudness.load(MemoryOrder::Relaxed), slot.spatial, slot.loop});
    }
}

void AudioSystem::render(f32* samples, u32 frames) {
    if (!m || m->device.isOpen()) return;
    m->rendered = true;
    m->flush();
    m->mixer.render(samples, frames);
    m->collect();
}

void AudioSystem::waitForStreams() {
    if (!m || !m->thread.joinable()) return;
    // The round that goes on now may have begun before the last samples were taken; the next one has not.
    const u32 before = m->rounds.load(MemoryOrder::Acquire);
    while (m->rounds.load(MemoryOrder::Acquire) - before < 2) {
        m->wake.release();
        platform::sleepSeconds(0.0005);
    }
}

} // namespace nt::audio
