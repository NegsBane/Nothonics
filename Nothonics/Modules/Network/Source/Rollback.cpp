#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Rollback.h>

namespace nt::network {

Rollback::Rollback(const RollbackDesc& desc) : m_desc(desc) {
    NT_VERIFY(desc.me < desc.players && desc.players <= 16 && desc.inputSize > 0 && desc.inputSize <= 32, "a rollback with these players and inputs is not possible");
    NT_VERIFY(desc.most > 0 && desc.most + desc.delay < kKept / 4 && desc.checkEvery > 0, "a rollback cannot go back so far");
    m_players.resize(desc.players);
    for (Player& p : m_players) {
        p.inputs.resize(kKept * desc.inputSize);
        for (u8& b : p.inputs) b = 0;
        p.have = p.knows = desc.delay; // nobody does anything before
    }
    m_states.resize(desc.most + 2);
    m_used.resize(kKept * desc.players * desc.inputSize);
    m_now.resize(desc.players * desc.inputSize);
    m_theirs.resize(desc.players * 4);
}

void Rollback::runStep(u32 frame, bool repeating) {
    save(m_states[frame % m_states.size()]);
    const u32 size = m_desc.inputSize;
    for (u32 i = 0; i < m_players.size(); ++i) {
        Player& p = m_players[i];
        // Not known yet: probably the same as the last one
        const u32 from = frame < p.have ? frame : p.have - 1;
        if (p.have == 0) zeroMemory(m_now.data() + i * size, size);
        else copyMemory(m_now.data() + i * size, input(p, from), size);
    }
    copyMemory(m_used.data() + frame % kKept * m_now.size(), m_now.data(), m_now.size());
    advance(m_now.span(), repeating);
}

void Rollback::repeat() {
    if (m_wrong >= m_frame) {
        m_wrong = kMaxU32;
        return;
    }
    const u32 count = m_frame - m_wrong;
    ++m_stats.rollbacks;
    m_stats.repeated += count;
    m_stats.longest = max(m_stats.longest, count);
    load(m_states[m_wrong % m_states.size()].span());
    for (u32 f = m_wrong; f < m_frame; ++f) runStep(f, true);
    m_wrong = kMaxU32;
}

void Rollback::compare(const Check& a, const Check& b) {
    if (a.frame == b.frame && a.frame != kMaxU32 && a.hash != b.hash) m_diverged = min(m_diverged, a.frame);
}

void Rollback::confirm() {
    u32 all = m_frame;
    for (const Player& p : m_players) all = min(all, p.have);
    for (u32 f = m_confirmed + 1; f <= all && f < m_frame; ++f) {
        m_confirmed = f;
        if (f % m_desc.checkEvery) continue;
        const Array<u8>& state = m_states[f % m_states.size()];
        const Check check{f, hash64(state.data(), state.size())};
        m_mine[f / m_desc.checkEvery % 4] = check;
        for (const Check& other : m_theirs) compare(check, other);
    }
}

bool Rollback::step(const void* mine) {
    repeat();
    confirm();
    u32 all = kMaxU32;
    i32 ahead = -1000000;
    for (u32 i = 0; i < m_players.size(); ++i) {
        if (i == m_desc.me) continue;
        Player& p = m_players[i];
        all = min(all, p.have);
        // Both see the other as late as the network is slow, so half of the difference is by how much we are really ahead.
        ahead = max(ahead, (static_cast<i32>(m_frame + m_desc.delay - p.have) - p.ahead) / 2);
    }
    if (m_players.size() > 1 && (m_frame >= all + m_desc.most || (ahead >= 1 && m_frame - m_lastWait >= 10))) {
        m_lastWait = m_frame;
        ++m_stats.waited;
        tell();
        return false;
    }
    Player& me = m_players[m_desc.me];
    copyMemory(input(me, me.have), mine, m_desc.inputSize);
    ++me.have;
    runStep(m_frame, false);
    ++m_frame;
    tell();
    return true;
}

void Rollback::tell() {
    if (!send) return;
    Player& me = m_players[m_desc.me];
    for (u32 i = 0; i < m_players.size(); ++i) {
        if (i == m_desc.me) continue;
        Player& p = m_players[i];
        BinaryWriter w;
        w.write(p.have);
        w.write(static_cast<i32>(m_frame + m_desc.delay - p.have));
        Check newest;
        for (const Check& c : m_mine) {
            if (c.frame != kMaxU32 && (newest.frame == kMaxU32 || c.frame > newest.frame)) newest = c;
        }
        w.write(newest.frame);
        w.write(newest.hash);
        w.write(p.knows);
        const u32 count = min(me.have - p.knows, kKept / 2);
        w.write(static_cast<u8>(count));
        for (u32 f = p.knows; f < p.knows + count; ++f) w.writeBytes(input(me, f), m_desc.inputSize);
        send(i, w.bytes());
    }
}

bool Rollback::receive(u32 player, Span<const u8> data) {
    if (player >= m_players.size() || player == m_desc.me) return false;
    Player& p = m_players[player];
    BinaryReader r(data);
    const u32 knows = r.read<u32>();
    const i32 ahead = r.read<i32>();
    Check check;
    check.frame = r.read<u32>();
    check.hash = r.read<u64>();
    const u32 first = r.read<u32>(), count = r.read<u8>();
    if (r.failed() || r.remaining() != count * m_desc.inputSize || knows > m_players[m_desc.me].have) return false;
    if (knows >= p.knows) p.knows = knows, p.ahead = clamp(ahead, -60, 60);
    if (check.frame != kMaxU32) {
        m_theirs[player * 4 + check.frame / m_desc.checkEvery % 4] = check;
        for (const Check& c : m_mine) compare(c, check);
    }
    if (first > p.have || count > kKept) return true; // something is missing in between: it comes again
    for (u32 f = first; f < first + count; ++f) {
        u8 value[32];
        r.readBytes(value, m_desc.inputSize);
        if (f != p.have || f >= m_frame + kKept / 2) continue;
        copyMemory(input(p, f), value, m_desc.inputSize);
        ++p.have;
        const u8* const used = m_used.data() + f % kKept * m_now.size() + player * m_desc.inputSize;
        if (f < m_frame && __builtin_memcmp(used, value, m_desc.inputSize) != 0) m_wrong = min(m_wrong, f);
    }
    return true;
}

} // namespace nt::network
