#include "ReplicationDetail.h"

#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::network {

using detail::Bits, detail::Block, detail::States;

// --- Entities from elsewhere --------------------------------------------------------------------------------------------------

Replicas::Replicas(ecs::World& world, const ReplicatedTypes& types, const ReplicationDesc& desc) : m_world(world), m_types(copyOf(types)), m_desc(desc) {
    u32 largest = 16;
    for (const ReplicatedTypes::Type& t : m_types.all()) largest = max(largest, t.size);
    m_scratch.resize((largest + 15) / 16);
}
Replicas::~Replicas() = default;

Entity Replicas::entityOf(u32 id) const {
    const u32* const index = m_byId.find(id);
    return index ? m_all[*index]->entity : Entity{};
}

// The newest value that has arrived, into the world
void Replicas::put(Replica& r, u32 i) {
    const ReplicatedTypes::Type& type = m_types.all()[i];
    const Part& part = r.parts[i];
    if (!part.present) {
        if (part.known) m_world.removeComponent(r.entity, type.component);
        return;
    }
    if (!m_world.hasComponent(r.entity, type.component)) m_world.addComponent(r.entity, type.component, nullptr);
    if (!type.read) return;
    BitReader s(part.bits.data.span());
    type.read(s, m_world.getComponentMut(r.entity, type.component));
}

void Replicas::spawn(Replica& r) {
    const Replicated what{.kind = r.kind, .owner = {}, .id = r.id, .mine = r.mine};
    r.entity = m_world.create(Replicated(what));
    for (u32 i = 0; i < r.parts.size(); ++i) put(r, i);
    if (onSpawn) onSpawn(r.entity, what);
}

void Replicas::despawn(Replica& r) {
    if (r.entity.isNull() || !m_world.alive(r.entity)) return;
    if (onDespawn) onDespawn(r.entity, {.kind = r.kind, .owner = {}, .id = r.id, .mine = r.mine});
    if (m_world.alive(r.entity)) m_world.destroyRecursive(r.entity);
}

void Replicas::remove(u32 index) {
    despawn(*m_all[index]);
    m_byId.remove(m_all[index]->id);
    m_all.removeAtSwap(index);
    if (index < m_all.size()) *m_byId.find(m_all[index]->id) = index;
}

void Replicas::clear() {
    while (!m_all.empty()) remove(m_all.size() - 1);
    m_gone.clear();
}

bool Replicas::read(Span<const u8> data, Header& header) {
    BitReader s(data);
    header.tick = s.take(32);
    header.number = static_cast<u16>(s.take(16));
    header.first = s.take(1);
    if (header.first) header.input = s.take(32);
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    while (s.take(1)) {
        u32 id = 0;
        s.count(id);
        const bool gone = s.take(1);
        if (!s.ok() || id == 0) return false;
        const u32* const known = m_byId.find(id);
        Replica* r = known ? m_all[*known].get() : nullptr;
        if (gone) {
            if (r && r->since > header.tick) continue;
            for (const Gone& g : m_gone) {
                if (g.id == id && g.tick >= header.tick) r = nullptr;
            }
            if (r) r->gone = header.tick;
            if (m_gone.size() >= 256) m_gone.removeAt(0);
            m_gone.push({id, header.tick});
            continue;
        }
        const bool isNew = s.take(1);
        u32 kind = 0;
        if (isNew) s.count(kind);
        const bool mine = s.take(1);
        const u32 mask = s.take(types.size());
        if (!s.ok()) return false;
        bool wanted = r || isNew;
        for (const Gone& g : m_gone) wanted &= g.id != id || g.tick < header.tick;
        if (wanted && r && r->gone) { // it went and has come back before we have shown that
            remove(*known);
            r = nullptr;
            wanted = isNew;
        }
        if (wanted && !r) {
            m_byId.insert(id, m_all.size());
            m_all.push(makeUnique<Replica>());
            r = m_all.back().get();
            r->id = id;
            r->kind = kind;
            r->since = header.tick;
            r->parts.resize(types.size());
        }
        if (wanted && header.tick >= r->headTick) {
            r->headTick = header.tick;
            if (r->mine != mine && !r->entity.isNull() && m_world.alive(r->entity)) m_world.getMut<Replicated>(r->entity)->mine = mine;
            r->mine = mine;
        }
        for (u32 i = 0; i < types.size(); ++i) {
            if (!(mask >> i & 1)) continue;
            const ReplicatedTypes::Type& type = types[i];
            const bool present = s.take(1), rested = present && type.mix && s.take(1);
            const BitReader start = s;
            const ecs::ComponentInfo& info = ecs::componentInfo(type.component);
            if (present && type.read) {
                info.construct(m_scratch.data());
                type.read(s, m_scratch.data());
            }
            const bool ok = s.ok(), use = ok && wanted && header.tick > r->parts[i].tick;
            if (use) {
                Part& part = r->parts[i];
                part.tick = header.tick;
                part.known = true;
                part.present = present;
                if (present) take(start, start.bitsLeft() - s.bitsLeft(), part.bits);
                if (present && type.mix) {
                    States& keys = part.keys;
                    if (rested && !keys.ticks.empty() && keys.ticks.back() + m_desc.interval < header.tick) {
                        Array<Block> last;
                        for (u32 b = 0; b < (type.size + 15) / 16; ++b) last.push(static_cast<const Block*>(keys.at(keys.ticks.size() - 1, type.size))[b]);
                        keys.push(header.tick - m_desc.interval, last.data(), type.size);
                    }
                    keys.push(header.tick, m_scratch.data(), type.size);
                    if (keys.ticks.size() > 64) keys.dropFirst(1, type.size);
                    part.settled = false;
                } else if (!present) {
                    part.keys = {};
                }
                const bool there = !r->entity.isNull() && m_world.alive(r->entity);
                if (there && !(r->mine && type.options.predicted) && (!type.mix || !present || !m_world.hasComponent(r->entity, type.component))) put(*r, i);
            }
            if (present && type.read) info.destruct(m_scratch.data());
            if (!ok) return false;
        }
    }
    return s.ok();
}

void Replicas::show(f64 tick) {
    m_view = tick;
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    for (u32 index = 0; index < m_all.size();) {
        Replica& r = *m_all[index];
        if (r.gone && (tick >= r.gone || r.mine || r.entity.isNull())) {
            remove(index);
            continue;
        }
        ++index;
        if (r.entity.isNull()) {
            if (!r.mine && tick < r.since) continue;
            spawn(r);
        }
        if (!m_world.alive(r.entity)) continue; // the game has destroyed it
        for (u32 i = 0; i < types.size(); ++i) {
            Part& part = r.parts[i];
            if (!types[i].mix || part.settled || part.keys.ticks.empty() || (r.mine && types[i].options.predicted)) continue;
            void* const value = m_world.getComponentMut(r.entity, types[i].component);
            if (!value) continue;
            part.keys.mix(types[i], tick, value);
            u32 old = 0;
            while (old + 1 < part.keys.ticks.size() && part.keys.ticks[old + 1] <= tick) ++old;
            part.keys.dropFirst(old, types[i].size);
            part.settled = part.keys.ticks.size() == 1 && part.keys.ticks[0] <= tick;
        }
    }
}

// --- Client -------------------------------------------------------------------------------------------------------------------

ReplicationClient::ReplicationClient(ecs::World& world, Host& host, PeerId server, const ReplicatedTypes& types, const ReplicationDesc& desc)
    : replicas(world, types, desc), m_world(world), m_host(host), m_server(server), m_types(copyOf(types)), m_desc(desc) {}

bool ReplicationClient::handle(const NetEvent& event) {
    if (event.kind != NetEvent::Kind::Message || !(event.peer == m_server) || event.channel != m_desc.channel) return false;
    Replicas::Header h;
    if (!replicas.read(event.data, h)) return true;
    const i32 ahead = static_cast<i16>(static_cast<u16>(h.number - m_newest));
    if (!m_anything || ahead > 0) {
        m_before = !m_anything || ahead > 64 ? 0 : (ahead == 64 ? 0 : m_before << ahead) | 1ull << (ahead - 1);
        m_newest = h.number;
    } else if (ahead < 0 && ahead >= -64) {
        m_before |= 1ull << (-ahead - 1);
    }
    m_mustAnswer = true;
    if (!m_anything) {
        m_newestTick = h.tick;
        m_sinceNewest = 0.0;
        m_anything = true;
        m_delay = m_desc.delay > 0.0 ? m_desc.delay : 2.0 * m_desc.interval / m_desc.tickRate;
        replicas.m_view = h.tick - m_delay * m_desc.tickRate;
    } else if (h.tick > m_newestTick) {
        const f64 late = m_sinceNewest - (h.tick - m_newestTick) / m_desc.tickRate;
        m_jitter += (abs(late) - m_jitter) * 0.1;
        m_newestTick = h.tick;
        m_sinceNewest = 0.0;
    }
    if (h.first && h.tick == m_newestTick) {
        for (const UniquePtr<Replicas::Replica>& r : replicas.m_all) {
            if (r->mine && r->entity.isNull() && !r->gone) replicas.spawn(*r);
        }
        correct(h.input);
    }
    return true;
}

Array<BitMeasure::Value> ReplicationClient::predicted() const {
    BitMeasure s;
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    for (const UniquePtr<Replicas::Replica>& r : replicas.m_all) {
        if (!r->mine || r->entity.isNull()) continue;
        for (u32 i = 0; i < types.size(); ++i) {
            if (!types[i].options.predicted || !r->parts[i].present) continue;
            if (const void* const value = m_world.getComponent(r->entity, types[i].component)) types[i].measure(s, value);
        }
    }
    return move(s.values);
}

Array<BitMeasure::Value> ReplicationClient::confirmed() {
    BitMeasure s;
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    for (const UniquePtr<Replicas::Replica>& r : replicas.m_all) {
        if (!r->mine || r->entity.isNull()) continue;
        for (u32 i = 0; i < types.size(); ++i) {
            const Replicas::Part& part = r->parts[i];
            if (!types[i].options.predicted || !part.present) continue;
            const ecs::ComponentInfo& info = ecs::componentInfo(types[i].component);
            void* const value = replicas.m_scratch.data();
            info.construct(value);
            BitReader from(part.bits.data.span());
            types[i].read(from, value);
            types[i].measure(s, value);
            info.destruct(value);
        }
    }
    return move(s.values);
}

void ReplicationClient::correct(u32 input) {
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    Frame theirs;
    theirs.number = input;
    theirs.state = confirmed();
    const Frame* ours = m_confirmed.number == input ? &m_confirmed : nullptr;
    u32 used = 0;
    for (const Frame& f : m_frames) {
        if (f.number == input) ours = &f;
        used += f.number <= input;
    }
    const bool right = ours && BitMeasure::same(ours->state.span(), theirs.state.span());
    for (u32 i = used; i < m_frames.size(); ++i) swap(m_frames[i - used], m_frames[i]);
    m_frames.resize(m_frames.size() - used);
    m_confirmed = move(theirs);
    m_stats.waiting = m_frames.size();
    if (right) return;
    m_stats.corrections += used > 0;
    for (const UniquePtr<Replicas::Replica>& r : replicas.m_all) {
        for (u32 i = 0; i < types.size() && r->mine && m_world.alive(r->entity); ++i) {
            if (types[i].options.predicted) replicas.put(*r, i);
        }
    }
    if (!m_simulate) return;
    m_repeating = true;
    for (Frame& f : m_frames) {
        m_simulate(f.input.data());
        f.state = predicted();
    }
    m_repeating = false;
}

void ReplicationClient::stepWith(const void* input) {
    Frame f;
    f.number = m_nextInput++;
    f.input.resize((m_types.input().size + 15) / 16);
    // As the server will read it
    BitWriter w;
    m_types.input().write(w, input);
    BitReader r(w.finish());
    m_types.input().read(r, f.input.data());
    if (m_simulate) m_simulate(f.input.data());
    f.state = predicted();
    if (m_frames.size() >= kMostFrames) m_frames.removeAt(0); // the server has not answered for long
    m_frames.push(move(f));
    m_stats.waiting = m_frames.size();
    send();
}

void ReplicationClient::send() {
    BitWriter s;
    s.put(m_anything ? m_newest : 0, 16);
    u64 before = m_before;
    s.bits(before, 64);
    const f64 view = max(replicas.m_view, 0.0);
    s.put(static_cast<u32>(view), 32);
    s.put(static_cast<u32>((view - static_cast<u32>(view)) * 256.0), 8);
    const u32 count = min(m_frames.size(), 24u), first = m_frames.size() - count;
    s.put(count, 5);
    if (count > 0) s.put(m_frames[first].number, 32);
    for (u32 i = 0; i < count; ++i) {
        const Frame& f = m_frames[first + i];
        if (i > 0) {
            const bool same = __builtin_memcmp(f.input.data(), m_frames[first + i - 1].input.data(), m_types.input().size) == 0;
            s.put(same, 1);
            if (same) continue;
        }
        m_types.input().write(s, f.input.data());
    }
    m_host.send(m_server, m_desc.channel, s.finish());
    m_mustAnswer = false;
}

void ReplicationClient::update(f64 dt) {
    if (!m_anything) return;
    const f64 rate = m_desc.tickRate;
    m_sinceNewest += dt;
    const f64 wanted = m_desc.delay > 0.0 ? m_desc.delay : min(2.0 * m_desc.interval / rate + 2.5 * m_jitter, 0.5);
    m_delay += (wanted - m_delay) * min(dt, 1.0);
    const f64 target = m_newestTick + (min(m_sinceNewest, 0.25) - m_delay) * rate, behind = target - replicas.m_view;
    // It goes with the time, a little faster or slower to stay right.
    const f64 view = abs(behind) > rate * 0.5 ? target : replicas.m_view + max(dt * rate + (behind - dt * rate) * min(dt * 2.0, 1.0), 0.0);
    replicas.show(view);
    for (u32 i = 0; i < m_later.size();) {
        if (static_cast<f64>(m_later[i].tick) > view) {
            ++i;
            continue;
        }
        const Delegate<void()> what = move(m_later[i].what); // which may add others
        m_later.removeAt(i);
        what();
    }
    if (m_mustAnswer) send();
}


// --- Replay -------------------------------------------------------------------------------------------------------------------

namespace {
constexpr u32 kReplayHead = 4 + 8 + 4 + 8;
} // namespace

ReplicationDesc Replay::descOf(Span<const u8> recording) {
    BinaryReader r(recording);
    ReplicationDesc d;
    r.read<u32>();
    const f64 rate = r.read<f64>();
    const u32 interval = r.read<u32>();
    if (!r.failed() && rate >= 1.0 && rate <= 1000.0) d.tickRate = rate;
    if (!r.failed()) d.interval = clamp(interval, 1u, 1000u);
    return d;
}

Replay::Replay(ecs::World& world, const ReplicatedTypes& types, Array<u8> recording) : replicas(world, types, descOf(recording)), m_data(move(recording)) {
    m_tickRate = replicas.m_desc.tickRate;
    BinaryReader r(m_data.span());
    const u32 magic = r.read<u32>();
    r.read<f64>();
    r.read<u32>();
    if (r.read<u64>() != types.all().size() || r.failed() || magic != kReplayMagic) return;
    u32 last = 0;
    for (u32 at = kReplayHead; at < m_data.size();) {
        BinaryReader e(Span<const u8>(m_data.data() + at, m_data.size() - at));
        Entry entry;
        entry.kind = e.read<u8>();
        entry.tick = e.read<u32>();
        entry.size = e.read<u32>();
        entry.at = at + 9;
        if (e.failed() || entry.size > e.remaining() || entry.kind > kEvent || entry.tick < last) break; // what is before it is good
        last = entry.tick;
        at = entry.at + entry.size;
        m_entries.push(entry);
    }
    while (!m_entries.empty() && m_first < m_entries.size() && m_entries[m_first].kind != kEverything) ++m_first;
    m_valid = m_first < m_entries.size();
    if (!m_valid) return;
    m_length = (last - m_entries[m_first].tick) / m_tickRate;
    seek(0.0);
}

void Replay::play(f64 tick) {
    Replicas::Header h;
    // A little more, so that there are two states to show something between
    while (m_next < m_entries.size() && m_entries[m_next].tick <= tick + 2.0 * replicas.m_desc.interval) {
        const Entry& e = m_entries[m_next];
        if (e.kind == kEvent && e.tick > tick) break;
        ++m_next;
        const Span<const u8> data(m_data.data() + e.at, e.size);
        if (e.kind == kEvent) {
            if (onEvent) onEvent(data);
        } else if (e.kind == kChanges && !replicas.read(data, h)) {
            m_valid = false;
            return;
        }
    }
    replicas.show(tick);
}

void Replay::update(f64 dt) {
    if (!m_valid) return;
    m_time = clamp(m_time + max(dt, 0.0), 0.0, m_length);
    play(m_entries[m_first].tick + m_time * m_tickRate);
}

void Replay::seek(f64 seconds) {
    if (!m_valid) return;
    m_time = clamp(seconds, 0.0, m_length);
    const f64 tick = m_entries[m_first].tick + m_time * m_tickRate;
    u32 from = m_first;
    for (u32 i = m_first; i < m_entries.size() && m_entries[i].tick <= tick; ++i) {
        if (m_entries[i].kind == kEverything) from = i;
    }
    replicas.clear();
    Replicas::Header h;
    if (!replicas.read({m_data.data() + m_entries[from].at, m_entries[from].size}, h)) {
        m_valid = false;
        return;
    }
    m_next = from + 1;
    while (m_next < m_entries.size() && m_entries[m_next].tick <= tick) {
        const Entry& e = m_entries[m_next++];
        if (e.kind == kChanges) replicas.read({m_data.data() + e.at, e.size}, h);
    }
    play(tick);
}

} // namespace nt::network
