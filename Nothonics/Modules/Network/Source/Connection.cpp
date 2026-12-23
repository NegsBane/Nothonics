#include "Connection.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::network {

namespace {
constexpr u8 kHasAcknowledgement = 1, kAsks = 2;
constexpr u8 kSeveralParts = 0x20, kChannelBits = 0x1F;
constexpr u32 kPartialMessages = 4; // unreliable ones that are put together at the same time
constexpr f64 kLeastWindow = 8.0 * kMaxPacket;

u32 partsOf(u32 size) { return size == 0 ? 1 : (size + Connection::kPart - 1) / Connection::kPart; }
u32 varSize(u32 value) {
    u32 bytes = 1;
    for (; value >= 128; value >>= 7) ++bytes;
    return bytes;
}
// The number nearest to `near` that ends with these bits
u64 whole(u16 low, u64 near) {
    const i16 difference = static_cast<i16>(static_cast<u16>(low - static_cast<u16>(near)));
    return difference < 0 && static_cast<u64>(-static_cast<i64>(difference)) > near ? near + 65536 + static_cast<u64>(static_cast<i64>(difference)) : near + static_cast<u64>(static_cast<i64>(difference));
}
} // namespace

Connection::Connection(const HostDesc& desc, f64 now) : m_desc(desc) {
    for (const Delivery d : desc.channels) {
        Channel c;
        c.delivery = d;
        c.in.resize(reliable(d) ? kMessageWindow : kPartialMessages);
        m_channels.push(move(c));
    }
    m_records.resize(kRecords);
    begin(now);
}

// --- Sending ------------------------------------------------------------------------------------------------------------------

bool Connection::send(u32 channel, Span<const u8> data) {
    if (channel >= m_channels.size()) return false;
    Channel& c = m_channels[channel];
    if (data.size() > (reliable(c.delivery) ? m_desc.maxMessage : kMaxUnreliable) || m_queued + data.size() > m_desc.maxQueued) return false;
    Outgoing message;
    message.id = c.nextOut++;
    message.data.resize(static_cast<u32>(data.size()));
    copyMemory(message.data.data(), data.data(), data.size());
    message.parts.resize(partsOf(message.data.size()));
    for (PartState& p : message.parts) p = PartState::Waiting;
    m_queued += data.size();
    c.out.pushBack(move(message));
    return true;
}

u32 Connection::sizeOf(const Outgoing& message, u32 part) { return min(kPart, message.data.size() - part * kPart); }

void Connection::writePart(BinaryWriter& out, Record& record, u32 channel, const Outgoing& message, u32 part) {
    const bool several = message.parts.size() > 1;
    out.write(static_cast<u8>(channel | (several ? kSeveralParts : 0)));
    if (several || m_channels[channel].delivery != Delivery::Unreliable) out.write(static_cast<u16>(message.id));
    if (several) out.writeVarU64(part);
    out.writeVarU64(message.data.size());
    out.writeBytes(message.data.data() + part * kPart, sizeOf(message, part));
    if (reliable(m_channels[channel].delivery)) record.items.push({channel, part, message.id});
}

Connection::Outgoing* Connection::find(Channel& channel, u64 id) {
    if (channel.out.empty() || id < channel.out.front().id) return nullptr; // all of it has arrived
    return &channel.out[static_cast<u32>(id - channel.out.front().id)];
}

bool Connection::build(BinaryWriter& out, u64& number, f64 now, bool acknowledge) {
    while (m_next - m_oldest >= kRecords) { // too many on the way to remember them all
        if (Record& r = m_records[m_oldest % kRecords]; r.open) lost(r, now);
        ++m_oldest;
    }
    const f64 rate = static_cast<f64>(m_desc.maxRate);
    m_allowed = min(m_allowed + (now - m_allowedAt) * rate, max(rate * 0.1, 4.0 * kMaxPacket));
    m_allowedAt = now;

    Record& record = m_records[m_next % kRecords];
    record.items.clear();
    out.clear();
    out.write(u8{0});
    if (m_newest > 0) {
        out.write(static_cast<u16>(m_newest));
        out.write(static_cast<u16>(clamp((now - m_newestAt) * 8000.0, 0.0, 65535.0)));
        const u8 bytes = static_cast<u8>(min((m_newest - min(m_knownBefore, m_newest) + 7) / 8, u64{32}));
        out.write(bytes);
        for (u32 i = 0; i < bytes; ++i) {
            u8 bits = 0;
            for (u32 k = 0; k < 8; ++k) {
                const u64 back = i * 8 + k + 1;
                if (back < m_newest && m_seen[(m_newest - back) % kRecords / 64] >> ((m_newest - back) % 64) & 1) bits |= static_cast<u8>(1u << k);
            }
            out.write(bits);
        }
    }
    const usize empty = out.size();

    for (u32 i = 0; i < m_channels.size(); ++i) {
        Channel& c = m_channels[i];
        const auto fits = [&](const Outgoing& m, u32 part) {
            const u32 head = 3 + (m.parts.size() > 1 ? varSize(part) : 0) + varSize(m.data.size());
            return out.size() + head + sizeOf(m, part) <= kMaxPayload;
        };
        if (!reliable(c.delivery)) {
            bool full = false;
            while (!c.out.empty() && !full) {
                Outgoing& m = c.out.front();
                if (m.next == 0 && m_inFlight + m.data.size() > m_window * 2.0) { // they would only wait in the network
                    ++m_stats.dropped;
                } else {
                    while (m.next < m.parts.size() && !(full = !fits(m, m.next))) writePart(out, record, i, m, m.next++);
                    if (full) break;
                }
                m_queued -= m.data.size();
                c.out.popFront();
            }
            continue;
        }
        const auto may = [&] { return m_inFlight + out.size() <= m_window && m_allowed > 0.0; };
        for (u32 k = 0; k < c.lost.size() && may();) {
            Outgoing* const m = find(c, c.lost[k].id);
            const u32 part = c.lost[k].part;
            if (m && m->parts[part] == PartState::Waiting) {
                if (!fits(*m, part)) {
                    ++k;
                    continue;
                }
                m->parts[part] = PartState::OnTheWay;
                writePart(out, record, i, *m, part);
            }
            c.lost.removeAt(k);
        }
        u64 bytes = 0;
        for (u32 k = 0; k < c.out.size() && k < kMessageWindow && may(); ++k) {
            Outgoing& m = c.out[k];
            bytes += m.data.size();
            if (k > 0 && bytes > windowBytes()) break;
            while (m.next < m.parts.size() && fits(m, m.next)) {
                m.parts[m.next] = PartState::OnTheWay;
                writePart(out, record, i, m, m.next++);
            }
            if (m.next < m.parts.size()) break;
        }
    }

    const bool content = out.size() > empty, ping = now - m_lastAsked >= 0.5;
    if (!content && !ping && !(acknowledge && m_toAcknowledge > 0)) return false;
    record.number = number = m_next++;
    record.time = now;
    record.heardThen = m_newest;
    record.counts = record.open = content || ping;
    record.bytes = 0;
    if (record.counts) m_lastAsked = now;
    const_cast<u8&>(out.bytes()[0]) = static_cast<u8>((m_newest > 0 ? kHasAcknowledgement : 0) | (record.counts ? kAsks : 0));
    m_toAcknowledge = 0;
    return true;
}

void Connection::sent(u32 bytes, f64) {
    Record& record = m_records[(m_next - 1) % kRecords];
    m_allowed -= bytes;
    if (!record.counts) return;
    record.bytes = bytes;
    m_inFlight += bytes;
}

// --- What became of them ------------------------------------------------------------------------------------------------------

void Connection::arrived(Record& record, f64) {
    m_knownBefore = max(m_knownBefore, record.heardThen);
    if (record.open) {
        record.open = false;
        // Only a window that was used says something about the network.
        if (m_inFlight * 2 >= m_window) m_window += m_window < m_threshold ? record.bytes : static_cast<f64>(kMaxPacket) * record.bytes / m_window;
        m_window = min(m_window, 64.0 * 1024 * 1024);
        m_inFlight -= record.bytes;
        m_loss += (0.0f - m_loss) * 0.02f;
    }
    // Also of one that was given up too early
    for (const Item& item : record.items) {
        Channel& c = m_channels[item.channel];
        Outgoing* const m = find(c, item.id);
        if (!m || m->parts[item.part] == PartState::Arrived) continue;
        m->parts[item.part] = PartState::Arrived;
        if (++m->arrived < m->parts.size()) continue;
        while (!c.out.empty() && c.out.front().arrived == c.out.front().parts.size()) {
            m_queued -= c.out.front().data.size();
            c.out.popFront();
        }
    }
    record.items.clear();
}

void Connection::lost(Record& record, f64 now) {
    record.open = false;
    m_inFlight -= record.bytes;
    ++m_stats.lostPackets;
    m_loss += (1.0f - m_loss) * 0.02f;
    if (record.time > m_lossSince) {
        m_window = m_threshold = max(m_window * 0.7, kLeastWindow);
        m_lossSince = now;
    }
    for (const Item& item : record.items) {
        Channel& c = m_channels[item.channel];
        Outgoing* const m = find(c, item.id);
        if (!m || m->parts[item.part] != PartState::OnTheWay) continue;
        m->parts[item.part] = PartState::Waiting;
        c.lost.push({item.id, item.part});
    }
}

void Connection::update(f64 now) {
    for (u64 number = m_oldest; number < m_next; ++number) {
        Record& r = m_records[number % kRecords];
        if (r.open && now - r.time > patience() * (number < m_newestArrived ? 1.0 : 2.0)) lost(r, now);
        if (!r.open && number == m_oldest) ++m_oldest;
    }
}

bool Connection::acknowledgements(BinaryReader& in, f64 now) {
    const u64 newest = whole(in.read<u16>(), m_next - 1);
    const f64 delay = in.read<u16>() / 8000.0;
    const u32 bytes = in.read<u8>();
    u8 bits[32];
    if (bytes > 32 || !in.readBytes(bits, bytes) || newest >= m_next || newest == 0) return false;
    if (m_next - newest > kRecords) return true; // much too late
    const auto one = [&](u64 number) {
        Record& r = m_records[number % kRecords];
        if (r.number == number) arrived(r, now);
    };
    if (Record& r = m_records[newest % kRecords]; r.number == newest && r.open) {
        const f64 sample = max(now - r.time - delay, 0.0);
        if (!m_measured) m_roundTrip = sample, m_variation = sample * 0.5;
        m_variation += (abs(sample - m_roundTrip) - m_variation) * 0.25;
        m_roundTrip += (sample - m_roundTrip) * 0.125;
        m_measured = true;
    }
    m_newestArrived = max(m_newestArrived, newest);
    one(newest);
    for (u32 i = 0; i < bytes * 8; ++i) {
        const u64 back = i + 1;
        if (back >= newest || m_next - (newest - back) > kRecords) break;
        if (bits[i / 8] >> (i % 8) & 1) one(newest - back);
    }
    return true;
}

// --- Receiving ----------------------------------------------------------------------------------------------------------------

u64 Connection::numberOf(u16 low) const { return whole(low, m_newest + 1); }

bool Connection::isNew(u64 number) const {
    if (number == 0) return false;
    if (number > m_newest) return true;
    return m_newest - number < kRecords && !(m_seen[number % kRecords / 64] >> (number % 64) & 1);
}

template <typename OnMessage>
bool Connection::receive(u64 number, Span<const u8> payload, f64 now, const OnMessage& onMessage) {
    BinaryReader in(payload);
    const u8 flags = in.read<u8>();
    if (number > m_newest) {
        for (u64 n = m_newest + 1; n < number && n <= m_newest + kRecords; ++n) m_seen[n % kRecords / 64] &= ~(1ull << (n % 64));
        m_newest = number;
        m_newestAt = now;
    }
    m_seen[number % kRecords / 64] |= 1ull << (number % 64);
    m_lastHeard = now;
    if ((flags & kAsks) && m_toAcknowledge++ == 0) m_acknowledgeSince = now;
    if ((flags & kHasAcknowledgement) && !acknowledgements(in, now)) return false;

    while (!in.failed() && !in.atEnd()) {
        const u8 head = in.read<u8>();
        const u32 channel = head & kChannelBits;
        const bool several = head & kSeveralParts;
        if ((head & ~(kChannelBits | kSeveralParts)) || channel >= m_channels.size()) return false;
        Channel& c = m_channels[channel];
        const bool sure = reliable(c.delivery);
        const u16 low = several || c.delivery != Delivery::Unreliable ? in.read<u16>() : u16{0};
        const u64 part = several ? in.readVarU64() : 0, size = in.readVarU64();
        if (in.failed() || size > (sure ? m_desc.maxMessage : kMaxUnreliable)) return false;
        const u32 count = partsOf(static_cast<u32>(size));
        if (part >= count || several != (count > 1)) return false;
        const u32 here = min(kPart, static_cast<u32>(size) - static_cast<u32>(part) * kPart);
        if (in.remaining() < here) return false;
        const u8* const data = payload.data() + in.position();
        in = BinaryReader({data + here, in.remaining() - here});
        payload = {data + here, in.remaining()};

        const auto tooOld = [&] { return c.delivery == Delivery::Latest && c.any && static_cast<i16>(static_cast<u16>(low - c.newest)) <= 0; };
        const auto give = [&](Array<u8>&& bytes) {
            if (!sure) c.any = true, c.newest = low;
            onMessage(channel, move(bytes));
        };
        const auto copy = [&](Array<u8>& to) {
            if (to.size() != size) to.resize(static_cast<u32>(size));
            copyMemory(to.data() + part * kPart, data, here);
        };
        Incoming* slot = nullptr;
        if (sure) {
            const i32 ahead = static_cast<i16>(static_cast<u16>(low - static_cast<u16>(c.nextIn)));
            if (ahead < 0) continue; // known already
            if (ahead >= static_cast<i32>(kMessageWindow)) return false;
            const u64 id = c.nextIn + static_cast<u64>(ahead);
            slot = &c.in[id % kMessageWindow];
            if (!slot->used) {
                c.inBytes += size;
                if (c.inBytes > windowBytes() && c.inBytes != size) return false;
                slot->id = size; // (its size: the place says which one it is)
                slot->used = true;
            } else if (slot->id != size) {
                return false;
            }
        } else {
            if (tooOld()) continue;
            if (!several) {
                Array<u8> bytes;
                copy(bytes);
                give(move(bytes));
                continue;
            }
            Incoming* oldest = &c.in[0];
            for (Incoming& i : c.in) {
                if (i.used && i.id == low) slot = &i;
                if (!i.used || (oldest->used && static_cast<i16>(static_cast<u16>(i.id - oldest->id)) < 0)) oldest = &i;
            }
            if (!slot || slot->data.size() != size) {
                slot = oldest;
                *slot = {};
                slot->used = true;
                slot->id = low;
            }
        }
        if (slot->done) continue;
        if (slot->parts.empty()) {
            slot->parts.resize(count);
            for (bool& b : slot->parts) b = false;
        }
        if (slot->parts[static_cast<u32>(part)]) continue;
        slot->parts[static_cast<u32>(part)] = true;
        copy(slot->data);
        if (++slot->have < count) continue;
        slot->done = true;
        if (!sure) {
            give(move(slot->data));
            *slot = {};
            continue;
        }
        if (c.delivery == Delivery::Unordered) give(move(slot->data));
        for (;;) {
            Incoming& next = c.in[c.nextIn % kMessageWindow];
            if (!next.used || !next.done) break;
            c.inBytes -= next.id;
            if (c.delivery == Delivery::Reliable) give(move(next.data));
            next = {};
            ++c.nextIn;
        }
    }
    return !in.failed();
}

void Connection::fill(PeerStats& s) const {
    s.roundTrip = m_roundTrip;
    s.jitter = m_variation;
    s.loss = m_loss;
    s.lostPackets = m_stats.lostPackets;
    s.dropped = m_stats.dropped;
    s.queued = static_cast<u32>(m_queued);
    s.window = static_cast<u32>(m_window);
}

template bool Connection::receive(u64, Span<const u8>, f64, const FunctionRef<void(u32, Array<u8>&&)>&);

} // namespace nt::network
