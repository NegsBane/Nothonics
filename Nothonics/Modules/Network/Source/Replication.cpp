#include "ReplicationDetail.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::network {

using detail::Bits, detail::Block, detail::States;

// --- What both sides use ------------------------------------------------------------------------------------------------------

void ReplicatedTypes::pushType(const Type& type) {
    NT_VERIFY(m_types.size() < kMost, "too many replicated types");
    NT_VERIFY(!type.options.predicted || type.write, "a type without values cannot be predicted");
    for (const Type& t : m_types) NT_VERIFY(t.component != type.component, "this type is replicated already");
    m_types.push(type);
}

namespace detail {

bool Bits::operator==(const Bits& o) const { return count == o.count && data.size() == o.data.size() && __builtin_memcmp(data.data(), o.data.data(), data.size()) == 0; }

void append(BitWriter& s, const Bits& bits) {
    u32 at = 0;
    for (; at + 32 <= bits.count; at += 32) s.put(static_cast<u32>(bits.data[at / 8]) | static_cast<u32>(bits.data[at / 8 + 1]) << 8 | static_cast<u32>(bits.data[at / 8 + 2]) << 16 | static_cast<u32>(bits.data[at / 8 + 3]) << 24, 32);
    for (; at < bits.count; at += 8) s.put(bits.data[at / 8], min(bits.count - at, 8u));
}

void take(BitWriter& s, Bits& out) {
    out.count = s.bitCount();
    const Span<const u8> data = s.finish();
    out.data.resize(static_cast<u32>(data.size()));
    copyMemory(out.data.data(), data.data(), data.size());
}

void take(BitReader from, u32 count, Bits& out) {
    out.count = count;
    out.data.resize((count + 7) / 8);
    for (u32 i = 0; i < out.data.size(); ++i) out.data[i] = static_cast<u8>(from.take(min(count - i * 8, 8u)));
}

void States::push(u32 tick, const void* value, u32 size) {
    const u32 blocks = (size + 15) / 16, at = values.size();
    values.resize(at + blocks);
    copyMemory(values.data() + at, value, size);
    ticks.push(tick);
}

void States::dropFirst(u32 count, u32 size) {
    if (count == 0) return;
    const u32 blocks = (size + 15) / 16, left = ticks.size() - count;
    for (u32 i = 0; i < left; ++i) ticks[i] = ticks[i + count];
    for (u32 i = 0; i < left * blocks; ++i) values[i] = values[i + count * blocks];
    ticks.resize(left);
    values.resize(left * blocks);
}

void States::mix(const ReplicatedTypes::Type& type, f64 tick, void* out) const {
    u32 after = 0;
    while (after < ticks.size() && ticks[after] <= tick) ++after;
    const u32 a = after > 0 ? after - 1 : 0, b = min(after, ticks.size() - 1);
    const f32 t = a == b ? 0.0f : static_cast<f32>((tick - ticks[a]) / (ticks[b] - ticks[a]));
    type.mix(out, at(a, type.size), at(b, type.size), t);
}

} // namespace detail

// --- Server -------------------------------------------------------------------------------------------------------------------

struct ReplicationServer::View {
    PeerId peer;
    Array<Seen> seen; // by slot
    Array<Message> messages;
    u16 next = 1, newestArrived = 0;
    // Inputs, the oldest first
    Array<Input> inputs;
    u32 newestInput = 0, used = 0;
    f64 allowance = 4.0; // steps: nobody is faster than the others for long
    u32 taken = 0, surplus = 0, least = kMaxU32;
    bool all = false; // a recording: all arrives, and nothing is too much
};

ReplicationServer::ReplicationServer(ecs::World& world, Host* host, const ReplicatedTypes& types, const ReplicationDesc& desc) : m_world(world), m_host(host), m_desc(desc) {
    for (const ReplicatedTypes::Type& t : types.all()) NT_VERIFY(t.component != ecs::componentId<Replicated>(), "Replicated is sent by itself");
    m_types = copyOf(types);
    m_desc.interval = max(m_desc.interval, 1u);
}

ReplicationServer::~ReplicationServer() = default;

ReplicationServer::View* ReplicationServer::viewOf(PeerId player) const {
    for (const UniquePtr<View>& v : m_views) {
        if (v->peer == player) return v.get();
    }
    return nullptr;
}

bool ReplicationServer::handle(const NetEvent& event) {
    if (event.kind == NetEvent::Kind::Connected) {
        UniquePtr<View> v = makeUnique<View>();
        v->peer = event.peer;
        v->messages.resize(kMessages);
        m_views.push(move(v));
    } else if (event.kind == NetEvent::Kind::Disconnected) {
        for (u32 i = 0; i < m_views.size(); ++i) {
            if (!(m_views[i]->peer == event.peer)) continue;
            m_views.removeAt(i);
            break;
        }
    } else if (event.channel == m_desc.channel) {
        if (View* const v = viewOf(event.peer)) receive(*v, event.data);
        return true;
    }
    return false;
}

Entity ReplicationServer::entityOf(u32 id) const {
    const u32* const slot = m_byId.find(id);
    return slot && !m_tracked[*slot].gone ? m_tracked[*slot].entity : Entity{};
}

// What has changed in the world
void ReplicationServer::look() {
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    const u32 oldest = static_cast<u32>(max(static_cast<f64>(m_tick) - m_desc.maxRewind * m_desc.tickRate - m_desc.interval, 0.0));
    BitWriter s;
    Bits bits;
    m_world.each<Replicated>([&](Entity entity, Replicated& r) {
        const u32* known = r.id ? m_byId.find(r.id) : nullptr;
        if (known && !(m_tracked[*known].entity == entity)) known = nullptr; // a copy of another one
        if (!known) {
            u32 slot = m_tracked.size();
            if (m_free.empty()) {
                m_tracked.push(Tracked{});
            } else {
                slot = m_free.back();
                m_free.pop();
            }
            r.id = m_nextId++;
            Tracked& t = m_tracked[slot] = Tracked{};
            t.entity = entity;
            t.id = r.id;
            t.parts.resize(types.size());
            t.headVersion = m_tick;
            m_byId.insert(r.id, slot);
            known = m_byId.find(r.id);
        }
        Tracked& t = m_tracked[*known];
        t.seen = m_tick;
        if (t.kind != r.kind || !(t.owner == r.owner)) t.headVersion = m_tick;
        t.kind = r.kind;
        t.owner = r.owner;
        t.latest = max(t.latest, t.headVersion);
        for (u32 i = 0; i < types.size(); ++i) {
            const ReplicatedTypes::Type& type = types[i];
            Part& part = t.parts[i];
            const bool present = m_world.hasComponent(entity, type.component);
            const void* const value = present && type.write ? m_world.getComponent(entity, type.component) : nullptr;
            bool changed = present != part.present;
            if (value) {
                s.clear();
                type.write(s, value);
                take(s, bits);
                if (!(bits == part.bits)) {
                    changed = true;
                    swap(bits, part.bits);
                }
                if (type.mix) {
                    u32 old = 0;
                    while (old < part.past.ticks.size() && part.past.ticks[old] < oldest) ++old;
                    part.past.dropFirst(old, type.size);
                    part.past.push(m_tick, value, type.size);
                }
            }
            if (!changed) continue;
            part.present = present;
            part.before = part.version;
            part.version = t.latest = m_tick;
        }
    });
    for (u32 slot = 0; slot < m_tracked.size(); ++slot) {
        Tracked& t = m_tracked[slot];
        if (t.id == 0 || t.seen == m_tick) continue;
        t.gone = true;
        const auto knows = [&](const UniquePtr<View>& v) { return v && slot < v->seen.size() && v->seen[slot].stage != Stage::Unknown; };
        bool any = knows(m_recorder);
        for (const UniquePtr<View>& v : m_views) any |= knows(v);
        if (any) continue;
        m_byId.remove(t.id);
        t = Tracked{};
        m_free.push(slot);
    }
}

void ReplicationServer::tick() {
    ++m_tick;
    for (const UniquePtr<View>& v : m_views) {
        v->allowance = min(v->allowance + 1.02, 8.0); // the clock of a player may be a little faster
        v->taken = 0;
        // Those that always wait only make the player's steps later than they need to be.
        v->least = min(v->least, v->inputs.size());
        if (m_tick % 60 == 0) {
            v->surplus = v->least > 1 && v->least != kMaxU32 ? v->least - 1 : 0;
            v->least = kMaxU32;
        }
    }
    if (m_tick % m_desc.interval != 0) return;
    look();
    for (const UniquePtr<View>& v : m_views) {
        if (m_host && m_host->connected(v->peer)) write(*v, min(m_desc.maxBytes, max(m_host->room(v->peer), 200u)));
    }
    if (!m_recorder) return;
    const bool first = m_lastKeyframe == 0;
    if (!first) write(*m_recorder, kMaxU32);
    if (first || m_tick - m_lastKeyframe >= kKeyframeSeconds * m_desc.tickRate) keyframe();
}

void ReplicationServer::writeItem(BitWriter& s, const Tracked& t, u32 mask, bool isNew, bool mine) const {
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    const auto flag = [&](bool on) { s.put(on, 1); };
    u32 id = t.id, kind = t.kind;
    flag(true);
    s.count(id);
    flag(false);
    flag(isNew);
    if (isNew) s.count(kind);
    flag(mine);
    s.put(mask, types.size());
    for (u32 i = 0; i < types.size(); ++i) {
        if (!(mask >> i & 1)) continue;
        const Part& part = t.parts[i];
        flag(part.present);
        if (!part.present) continue;
        if (types[i].mix) flag(part.version - part.before > m_desc.interval); // it was still until then
        append(s, part.bits);
    }
}

void ReplicationServer::write(View& view, u32 budget) {
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    const u32 head = types.size();
    struct Wish {
        u32 slot, mask;
        f32 order;
        bool gone, isNew, mine;
    };
    Array<Wish> wishes;
    while (view.seen.size() < m_tracked.size()) {
        view.seen.push(Seen{});
        view.seen.back().sent.resize(types.size() + 1);
        view.seen.back().arrived.resize(types.size() + 1);
    }
    const auto reset = [&](Seen& seen) {
        for (u32& v : seen.sent) v = 0;
        for (u32& v : seen.arrived) v = 0;
        seen.clean = 0;
        seen.goneSent = 0;
        seen.priority = 0.0f;
    };
    const u32 patience = static_cast<u32>(m_desc.forgetAfter * m_desc.tickRate);
    for (u32 slot = 0; slot < m_tracked.size(); ++slot) {
        const Tracked& t = m_tracked[slot];
        if (t.id == 0) continue;
        Seen& seen = view.seen[slot];
        const bool mine = !view.all && t.owner == view.peer;
        const f32 weight = t.gone ? 0.0f : mine || view.all || !importance ? 1.0f : importance(view.peer, t.entity);
        if (weight > 0.0f) seen.wanted = m_tick;
        if (t.gone || (weight <= 0.0f && (seen.stage == Stage::Unknown || m_tick - seen.wanted > patience))) {
            if (seen.stage == Stage::Unknown) continue;
            seen.stage = Stage::Leaving;
            if (seen.goneSent == 0) wishes.push({slot, 0, 1e30f, true, false, false});
            continue;
        }
        if (seen.stage == Stage::Leaving) continue; // it must be gone there before it can come again
        if (seen.stage == Stage::Known && !mine && seen.clean >= t.latest) continue;
        // Until all of it has arrived once, and always for what is predicted, all that has not arrived is sent again: the player
        // must not take an old value for a new one.
        const Array<u32>& base = mine || seen.stage != Stage::Known ? seen.arrived : seen.sent;
        u32 mask = 0;
        bool fresh = false;
        for (u32 i = 0; i <= head; ++i) {
            if (i < head && types[i].options.audience != Audience::Everyone && !view.all && (types[i].options.audience == Audience::Owner) != mine) continue;
            const u32 version = i < head ? t.parts[i].version : t.headVersion;
            if (version > base[i]) mask |= 1u << i;
            fresh |= version > (mine ? seen.arrived[i] : seen.sent[i]);
        }
        if (!fresh) {
            seen.clean = t.latest;
            continue;
        }
        seen.priority += weight;
        wishes.push({slot, mask, mine ? 1e31f : seen.priority, false, seen.stage != Stage::Known, mine});
    }
    sort(wishes.span(), [](const Wish& a, const Wish& b) { return a.order > b.order; });

    BitWriter s;
    u32 next = 0, bytes = 0;
    bool first = true;
    while (first || (next < wishes.size() && bytes < budget)) {
        Message& message = view.messages[view.next % kMessages];
        if (message.open) lost(view, message); // nobody has said anything for long
        message.number = view.next++;
        message.tick = m_tick;
        message.open = true;
        message.items.clear();
        s.clear();
        s.put(m_tick, 32);
        s.put(message.number, 16);
        s.put(first, 1);
        if (first) s.put(view.used, 32);
        first = false;
        while (next < wishes.size()) {
            const Wish& wish = wishes[next];
            const Tracked& t = m_tracked[wish.slot];
            const BitWriter::Mark mark = s.mark();
            if (wish.gone) {
                u32 id = t.id;
                s.put(1, 1);
                s.count(id);
                s.put(1, 1);
            } else {
                writeItem(s, t, wish.mask, wish.isNew, wish.mine);
            }
            if (!view.all && s.bitCount() / 8 + 1 > min(kMessageBytes, budget - bytes) && !message.items.empty()) {
                s.rewind(mark);
                break;
            }
            message.items.push({wish.slot, t.id, wish.mask, wish.gone});
            Seen& seen = view.seen[wish.slot];
            ++next;
            if (wish.gone) {
                seen.goneSent = m_tick;
                continue;
            }
            if (seen.stage == Stage::Unknown) {
                reset(seen);
                seen.stage = Stage::Told;
                seen.since = m_tick;
            }
            seen.priority = 0.0f;
            for (u32 i = 0; i <= head; ++i) {
                if (wish.mask >> i & 1) seen.sent[i] = m_tick;
            }
        }
        s.put(0, 1);
        const Span<const u8> data = s.finish();
        bytes += static_cast<u32>(data.size());
        if (view.all) {
            arrived(view, message);
            record(kChanges, data);
        } else if (!m_host->send(view.peer, m_desc.channel, data)) {
            lost(view, message);
            break;
        }
    }
}

void ReplicationServer::arrived(View& view, Message& message) {
    message.open = false;
    for (const Item& item : message.items) {
        if (m_tracked[item.slot].id != item.id) continue;
        Seen& seen = view.seen[item.slot];
        if (item.gone) {
            if (seen.stage == Stage::Leaving && message.tick >= seen.since) seen = {.stage = Stage::Unknown, .since = 0, .sent = move(seen.sent), .arrived = move(seen.arrived)};
            continue;
        }
        if (seen.stage == Stage::Unknown || message.tick < seen.since) continue; // from the time before it was gone
        if (seen.stage == Stage::Told) seen.stage = Stage::Known;
        for (u32 i = 0; i < seen.arrived.size(); ++i) {
            if (item.mask >> i & 1) seen.arrived[i] = max(seen.arrived[i], message.tick);
        }
    }
}

void ReplicationServer::lost(View& view, Message& message) {
    message.open = false;
    for (const Item& item : message.items) {
        if (m_tracked[item.slot].id != item.id) continue;
        Seen& seen = view.seen[item.slot];
        if (item.gone) {
            if (seen.goneSent == message.tick) seen.goneSent = 0;
            continue;
        }
        for (u32 i = 0; i < seen.sent.size(); ++i) {
            if ((item.mask >> i & 1) && seen.sent[i] == message.tick) seen.sent[i] = seen.arrived[i], seen.clean = 0;
        }
    }
}

// --- What players say ---------------------------------------------------------------------------------------------------------

void ReplicationServer::receive(View& view, Span<const u8> data) {
    BitReader s(data);
    const u16 newest = static_cast<u16>(s.take(16));
    u64 before = 0;
    s.bits(before, 64);
    const u32 tick = s.take(32), part = s.take(8), count = s.take(5);
    if (!s.ok()) return;
    const auto newer = [](u16 a, u16 b) { return static_cast<i16>(static_cast<u16>(a - b)) > 0; };
    if (newest != 0 && newer(view.next, newest)) {
        if (newer(newest, view.newestArrived) || view.newestArrived == 0) view.newestArrived = newest;
        for (u32 back = 0; back <= 64; ++back) {
            const u16 number = static_cast<u16>(newest - back);
            Message& m = view.messages[number % kMessages];
            if (m.open && m.number == number && (back == 0 || before >> (back - 1) & 1)) arrived(view, m);
        }
        for (Message& m : view.messages) {
            if (m.open && static_cast<i16>(static_cast<u16>(view.newestArrived - m.number)) > static_cast<i16>(kLateBy)) lost(view, m);
        }
    }
    if (count == 0) return;
    const ReplicatedTypes::Type& type = m_types.input();
    if (!type.read) return;
    const u32 first = s.take(32);
    const f64 now = clamp(tick + part / 256.0, 0.0, static_cast<f64>(m_tick));
    Array<Block> value;
    value.resize((type.size + 15) / 16);
    for (u32 i = 0; i < count; ++i) {
        const bool same = i > 0 && s.take(1);
        if (!same) type.read(s, value.data());
        if (!s.ok()) return;
        const u32 number = first + i;
        if (number <= view.newestInput) continue;
        view.newestInput = number;
        Input input;
        input.number = number;
        input.view = max(now - (count - 1 - i), 0.0);
        for (const Block& b : value) input.data.push(b);
        if (view.inputs.size() >= kMostInputs) view.inputs.removeAt(0);
        view.inputs.push(move(input));
    }
}

bool ReplicationServer::takeInput(PeerId player, void* out, f64* when) {
    View* const view = viewOf(player);
    if (!view || view->inputs.empty() || view->allowance < 1.0) return false;
    if (view->taken > 0) {
        if (view->surplus == 0) return false;
        --view->surplus;
    }
    ++view->taken;
    view->allowance -= 1.0;
    const Input& input = view->inputs[0];
    copyMemory(out, input.data.data(), m_types.input().size);
    if (when) *when = input.view;
    view->used = input.number;
    view->inputs.removeAt(0);
    return true;
}

void ReplicationServer::rewind(PeerId player, f64 view, FunctionRef<void()> then) {
    struct Kept {
        Entity entity;
        u32 type;
        Array<Block> value;
    };
    Array<Kept> kept;
    const f64 tick = clamp(view, static_cast<f64>(m_tick) - m_desc.maxRewind * m_desc.tickRate, static_cast<f64>(m_tick));
    const Span<const ReplicatedTypes::Type> types = m_types.all();
    for (const Tracked& t : m_tracked) {
        if (t.id == 0 || t.gone || (t.owner == player && !player.isNull()) || !m_world.alive(t.entity)) continue;
        for (u32 i = 0; i < types.size(); ++i) {
            void* const value = types[i].mix ? const_cast<void*>(m_world.getComponent(t.entity, types[i].component)) : nullptr;
            if (!value || t.parts[i].past.ticks.empty()) continue;
            Kept k{t.entity, i, {}};
            k.value.resize((types[i].size + 15) / 16);
            copyMemory(k.value.data(), value, types[i].size);
            kept.push(move(k));
            t.parts[i].past.mix(types[i], tick, value);
        }
    }
    then();
    for (const Kept& k : kept) {
        if (!m_world.alive(k.entity)) continue;
        if (void* const value = const_cast<void*>(m_world.getComponent(k.entity, types[k.type].component))) copyMemory(value, k.value.data(), types[k.type].size);
    }
}

// --- Recording ----------------------------------------------------------------------------------------------------------------

void ReplicationServer::startRecording() {
    m_recorder = makeUnique<View>();
    m_recorder->all = true;
    m_recorder->messages.resize(kMessages);
    m_lastKeyframe = 0;
    BinaryWriter w;
    w.write(kReplayMagic);
    w.write(m_desc.tickRate);
    w.write(m_desc.interval);
    w.write(m_types.all().size() | 0ull);
    m_recording.clear();
    for (const u8 b : w.bytes()) m_recording.push(b);
}

void ReplicationServer::record(u8 kind, Span<const u8> data) {
    BinaryWriter w;
    w.write(kind);
    w.write(m_tick);
    w.write(static_cast<u32>(data.size()));
    w.writeBytes(data.data(), data.size());
    const u32 at = m_recording.size();
    m_recording.resize(at + static_cast<u32>(w.size()));
    copyMemory(m_recording.data() + at, w.bytes().data(), w.size());
}

void ReplicationServer::recordEvent(Span<const u8> data) {
    if (m_recorder) record(kEvent, data);
}

// All there is, to begin a replay at
void ReplicationServer::keyframe() {
    BitWriter s;
    s.put(m_tick, 32);
    s.put(0, 17);
    const u32 all = (1u << m_types.all().size()) - 1;
    const bool first = m_lastKeyframe == 0;
    for (u32 slot = 0; slot < m_tracked.size(); ++slot) {
        const Tracked& t = m_tracked[slot];
        if (t.id && !t.gone) writeItem(s, t, all, true, false);
    }
    s.put(0, 1);
    record(kEverything, s.finish());
    m_lastKeyframe = m_tick;
    if (!first) return;
    // From here on the changes
    while (m_recorder->seen.size() < m_tracked.size()) {
        const Tracked& t = m_tracked[m_recorder->seen.size()];
        Seen seen;
        for (u32 i = 0; i <= m_types.all().size(); ++i) seen.sent.push(m_tick), seen.arrived.push(m_tick);
        seen.stage = t.id && !t.gone ? Stage::Known : Stage::Unknown;
        m_recorder->seen.push(move(seen));
    }
}

Array<u8> ReplicationServer::stopRecording() {
    m_recorder.reset();
    return move(m_recording);
}

} // namespace nt::network
