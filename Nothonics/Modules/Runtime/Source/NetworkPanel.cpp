#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/NetworkPanel.h>

namespace nt::runtime {

using namespace network;

void NetworkPanel::draw(ui::Context& ui, const Host& host, SimulatedTransport* simulation) {
    if (!open) return;
    if (ui.beginWindow("Network", {.position = position, .size = {640, 480}, .open = &open})) {
        host.peers(m_peers);
        bool there = false;
        f64 up = 0.0, down = 0.0;
        for (const PeerId p : m_peers) {
            const PeerStats s = host.stats(p);
            there |= p == m_chosen;
            up += static_cast<f64>(s.sentRate);
            down += static_cast<f64>(s.receivedRate);
        }
        if (!there) {
            m_chosen = m_peers.empty() ? PeerId{} : m_peers[0];
            m_count = 0;
        }
        ui.labelFormat("%u connected, %.1f KB/s out, %.1f KB/s in", m_peers.size(), up / 1024.0, down / 1024.0);

        const ui::TableColumn columns[] = {{"Peer"}, {"Ping", 90.0f}, {"Loss", 60.0f}, {"Out KB/s", 80.0f}, {"In KB/s", 80.0f}, {"Waiting", 80.0f}, {"Dropped", 70.0f}};
        if (ui.beginTable("peers", columns, {.height = 150.0f})) {
            const ui::RowRange rows = ui.beginRows(m_peers.size(), ui.tableRowHeight());
            for (u32 i = rows.begin; i < rows.end; ++i) {
                const PeerId p = m_peers[i];
                const PeerStats s = host.stats(p);
                ui.tableRow();
                ui.tableCell();
                ui.pushId(i);
                if (ui.selectable(host.endpointOf(p).address.text().view(), p == m_chosen) && !(p == m_chosen)) {
                    m_chosen = p;
                    m_count = 0;
                }
                ui.popId();
                ui.tableCell();
                ui.labelFormat("%.0f \xC2\xB1 %.0f ms", s.roundTrip * 1000.0, s.jitter * 1000.0);
                ui.tableCell();
                ui.labelFormat("%.0f%%", static_cast<f64>(s.loss * 100.0f));
                ui.tableCell();
                ui.labelFormat("%.1f", static_cast<f64>(s.sentRate) / 1024.0);
                ui.tableCell();
                ui.labelFormat("%.1f", static_cast<f64>(s.receivedRate) / 1024.0);
                ui.tableCell();
                ui.labelFormat("%.1f KB", static_cast<f64>(s.queued) / 1024.0);
                ui.tableCell();
                ui.labelFormat("%u", s.dropped);
            }
            ui.endRows();
            ui.endTable();
        }

        if (!m_chosen.isNull()) {
            const PeerStats s = host.stats(m_chosen);
            if (m_count == 0 || host.now() - m_sampled >= 0.1) {
                if (m_count == kSamples) {
                    for (u32 i = 1; i < kSamples; ++i) m_roundTrips[i - 1] = m_roundTrips[i], m_rates[i - 1] = m_rates[i];
                    --m_count;
                }
                m_roundTrips[m_count] = static_cast<f32>(s.roundTrip * 1000.0);
                m_rates[m_count++] = (s.sentRate + s.receivedRate) / 1024.0f;
                m_sampled = host.now();
            }
            const auto most = [&](const f32* values, f32 least) {
                for (u32 i = 0; i < m_count; ++i) least = max(least, values[i]);
                return least;
            };
            ui.labelFormat("Ping, up to %.0f ms", static_cast<f64>(most(m_roundTrips, 50.0f)));
            ui.plotLines("##ping", {m_roundTrips, m_count}, 0.0f, most(m_roundTrips, 50.0f), 44.0f);
            ui.labelFormat("Traffic, up to %.0f KB/s", static_cast<f64>(most(m_rates, 5.0f)));
            ui.plotLines("##traffic", {m_rates, m_count}, 0.0f, most(m_rates, 5.0f), 44.0f);
            ui.labelFormat("%u packets out, %u in, %u lost; window %u KB; heard %.0f ms ago", s.sentPackets, s.receivedPackets, s.lostPackets, s.window / 1024, s.silence * 1000.0);
        }

        if (simulation) {
            ui.heading("Simulated network");
            SimulatedTransport::Desc d = simulation->desc();
            f32 latency = d.latency * 1000.0f, jitter = d.jitter * 1000.0f, loss = d.loss * 100.0f, twice = d.twice * 100.0f;
            bool changed = ui.slider("Delay (ms)", latency, 0.0f, 500.0f);
            changed |= ui.slider("Jitter (ms)", jitter, 0.0f, 200.0f);
            changed |= ui.slider("Loss (%)", loss, 0.0f, 50.0f);
            changed |= ui.slider("Duplicates (%)", twice, 0.0f, 50.0f);
            if (changed) {
                d.latency = latency / 1000.0f, d.jitter = jitter / 1000.0f, d.loss = loss / 100.0f, d.twice = twice / 100.0f;
                simulation->set(d);
            }
        }
    }
    ui.endWindow();
}

} // namespace nt::runtime
