// Walks and runs from recordings of people (100STYLE, CMU): out of each, the one stride that goes straightest and closes best
// on itself, made into a loop on the spot. A stride is from one time the left foot comes down to the next.
const fs = require('fs'), path = require('path'); const { V, Q } = require('./mathkit.cjs');
const yawQ = a => Q.axis([0, 1, 0], a), wrap = a => Math.atan2(Math.sin(a), Math.cos(a));
// Which take of 100STYLE, the name of the clip, and what the body must do in it (forward and to the right, m/s)
const KINDS = [
    { take: 'FW', name: 'Walk_Fwd', fits: (f, r) => f > 0.4 && Math.abs(r) < 0.35 * f }, { take: 'BW', name: 'Walk_Back', fits: (f, r) => f < -0.3 && Math.abs(r) < 0.35 * -f },
    { take: 'SW', name: 'Walk_Right', fits: (f, r) => r > 0.25 && Math.abs(f) < 0.5 * r }, { take: 'SW', name: 'Walk_Left', fits: (f, r) => r < -0.25 && Math.abs(f) < 0.5 * -r },
    { take: 'FR', name: 'Run_Fwd', fast: true, fits: (f, r) => f > 1.0 && Math.abs(r) < 0.35 * f }, { take: 'BR', name: 'Run_Back', fast: true, fits: (f, r) => f < -0.6 && Math.abs(r) < 0.35 * -f },
    { take: 'SR', name: 'Run_Right', fast: true, fits: (f, r) => r > 0.5 && Math.abs(f) < 0.5 * r }, { take: 'SR', name: 'Run_Left', fast: true, fits: (f, r) => r < -0.5 && Math.abs(f) < 0.5 * -r }];
// From the CMU database: people who really run. Which recordings, and how fast the stride must be
const CMU = [
    { name: 'Jog_Fwd', files: ['16_35', '16_36', '16_45', '16_55', '35_17', '35_20', '35_22', '02_03'], fits: (f, r) => f > 2.2 && f < 3.9 && Math.abs(r) < 0.2 * f },
    { name: 'Dash_Fwd', files: ['09_01', '09_02', '09_03', '09_05', '09_07', '127_03', '127_04', '16_35', '16_36', '16_45', '16_55', '35_17', '35_20', '35_22'], fast: true, fits: (f, r) => f > 3.2 && Math.abs(r) < 0.2 * f }];
// The same motion seen in a mirror: left and right change places
const SWAP = [0, 1, 2, 3, 4, 8, 9, 10, 5, 6, 7, 14, 15, 16, 11, 12, 13];
const mirrored = frames => frames.map(f => ({ ...f, stands: f.stands && [f.stands[1], f.stands[0]], touches: f.touches && [f.touches[1], f.touches[0]], hips: [-f.hips[0], f.hips[1], f.hips[2]], q: SWAP.map(j => { const q = f.q[j]; return [q[0], -q[1], -q[2], q[3]]; }), ankle: [1, 0].map(s => [-f.ankle[s][0], f.ankle[s][1], f.ankle[s][2]]), toe: [1, 0].map(s => [-f.toe[s][0], f.toe[s][1], f.toe[s][2]]) }));

// A loop turned so that it begins as the left foot comes down
const fromLeft = frames => { const n = frames.length; for (let i = 0; i < n; i++) if (frames[i].touches[0] && !frames[(i + n - 1) % n].touches[0]) return frames.slice(i).concat(frames.slice(0, i)); return frames; };

module.exports = function (SRC, { retarget, readBvh, finish, J, RATE }, styles = { Neutral: '' }) {
    const out = [], log = [];
    // A recording on our people: which way the body looks, without the sway of each step, and when each foot comes down
    const take = (file, rig, from, to) => {
        const clip = retarget(readBvh(file, RATE, from, to), rig, { floor: 0 })[0], F = clip.frames, n = F.length;
        // The floor of the recording is where the feet stand most of the time
        const heights = F.flatMap(f => [f.ankle[0][1], f.ankle[1][1]]).sort((x, y) => x - y), down = heights[Math.floor(heights.length * 0.05)] - 0.085;
        for (const f of F) { f.hips = [f.hips[0], f.hips[1] - down, f.hips[2]]; for (const p of [...f.ankle, ...f.toe]) p[1] -= down; }
        const yaw = F.map(f => { const a = Q.rot(f.world[J.hips], [0, 0, -1]); return Math.atan2(-a[0], -a[2]); });
        for (let i = 1; i < n; i++) yaw[i] = yaw[i - 1] + wrap(yaw[i] - yaw[i - 1]);
        const sole = (f, s) => { const heel = f.ankle[s][1] - 0.085, toe = f.toe[s][1] - clip.toeRest; return { p: toe < heel ? f.toe[s] : f.ankle[s], high: Math.min(heel, toe) }; };
        const stands = [0, 1].map(s => F.map((f, i) => { const a = sole(f, s), b = sole(F[Math.min(i + 1, n - 1)], s); return a.high < 0.05 && V.len(V.sub(b.p, a.p)) * RATE < 1.2; }));
        const strikes = [0, 1].map(s => { const at = []; for (let i = 2; i + 1 < n; i++) if (stands[s][i] && stands[s][i + 1] && !stands[s][i - 1] && !stands[s][i - 2]) at.push(i); return at; });
        // For holding a foot where it stands, only the time counts in which its heel is down: after that it rolls over its toes
        F.forEach((f, i) => { f.touches = [stands[0][i], stands[1][i]], f.stands = [0, 1].map(s => stands[s][i] && f.ankle[s][1] < 0.085 + 0.045); });
        // A frame or two in which a standing foot seemed to move are part of its standing
        for (const key of ['stands', 'touches']) for (const s of [0, 1]) for (let i = 1; i + 2 < n; i++) if (F[i - 1][key][s] && !F[i][key][s] && (F[i + 1][key][s] || F[i + 2][key][s])) F[i][key][s] = true;
        return { clip, F, yaw, strikes, file: path.basename(file) };
    };
    // All strides of a recording that do what is asked
    const strides = (t, kind) => {
        const { F, yaw, strikes } = t, found = [];
        // From left foot to left foot, and from right to right: those are shown in a mirror, to begin with the left one too
        for (const side of [0, 1]) for (let k = 0; k + 1 < strikes[side].length; k++) {
            const a = strikes[side][k], b = strikes[side][k + 1], T = (b - a) / RATE; if (T < 0.4 || T > 2.8) continue;
            if (strikes[1 - side].filter(i => i > a && i < b).length !== 1) continue;
            const mean = yaw.slice(a, b).reduce((x, y) => x + y, 0) / (b - a), d = V.sub(F[b].hips, F[a].hips), local = Q.rot(yawQ(-mean), V.mul(d, 1 / T)), forward = -local[2], right = side ? -local[0] : local[0];
            if (!kind.fits(forward, right)) continue;
            const turn = Math.abs(yaw[b] - yaw[a]); let close = 0; for (let j = 1; j < 17; j++) close = Math.max(close, Q.angle(F[a].q[j], F[b].q[j]));
            close = Math.max(close, Math.abs(F[b].hips[1] - F[a].hips[1]) * 4);
            if (turn > 0.45 || close > 0.6) continue;
            found.push({ t, a, b, T, forward, right, turn, close, mean, mirror: side === 1 });
        }
        return found;
    };
    // The best of them as a loop on the spot
    const loop = (found, kind, label) => {
        if (!found.length) { log.push(`${label}: no stride fits`); return null; }
        const speeds = found.map(c => Math.hypot(c.forward, c.right)).sort((x, y) => x - y), usual = speeds[Math.floor((speeds.length - 1) * (kind.fast ? 0.8 : 0.5))], times = found.map(c => c.T).sort((x, y) => x - y), usualT = times[times.length >> 1];
        const cost = c => 1.5 * c.turn + c.close + Math.abs(Math.hypot(c.forward, c.right) - usual) / usual + Math.abs(c.T - usualT) / usualT;
        const best = found.reduce((x, y) => (cost(y) < cost(x) ? y : x)), count = best.b - best.a, { F, yaw, clip } = best.t;
        // On the spot: seen from a place that goes straight on at the same pace, and turns evenly if the body did
        const p0 = F[best.a].hips, step = V.mul(V.sub(F[best.b].hips, p0), 1 / count), y0 = best.mean - 0.5 * (yaw[best.b] - yaw[best.a]), yStep = (yaw[best.b] - yaw[best.a]) / count, frames = [];
        for (let i = 0; i <= count; i++) {
            const f = F[best.a + i], at = [p0[0] + step[0] * i, 0, p0[2] + step[2] * i], back = yawQ(-(y0 + yStep * i)), rel = p => Q.rot(back, V.sub(p, at));
            const q = f.q.slice(); q[0] = Q.norm(Q.mul(back, q[0]));
            frames.push({ hips: rel(f.hips), q, ankle: f.ankle.map(rel), toe: f.toe.map(rel), stands: f.stands, touches: f.touches, rootPos: [0, 0, 0], rootYaw: 0 });
        }
        // The end meets the beginning: what is missing is spread over the stride
        const last = frames[count], first = frames[0], gap = first.q.map((q, j) => Q.mul(q, Q.inv(last.q[j]))), drift = V.sub(first.hips, last.hips);
        for (let i = 0; i < count; i++) { const t = i / count, f = frames[i]; f.q = f.q.map((q, j) => Q.norm(Q.mul(Q.slerp([0, 0, 0, 1], gap[j], t), q))), f.hips = V.add(f.hips, V.mul(drift, t)); }
        frames.pop();
        if (best.mirror) frames.splice(0, frames.length, ...mirrored(frames));
        log.push(`${label}: ${found.length} strides, took ${best.t.file} ${best.a}..${best.b} (${best.T.toFixed(2)} s, ${best.forward.toFixed(2)} forward, ${best.right.toFixed(2)} right, turn ${best.turn.toFixed(2)}, gap ${best.close.toFixed(2)})`);
        // On the spot it goes straight: forward, back or to a side
        const sideways = Math.abs(best.right) > Math.abs(best.forward);
        return { frames, toeRest: clip.toeRest, speed: sideways ? [best.right, 0] : [0, -best.forward], cost: cost(best) };
    };
    const root = path.join(SRC, '100STYLE/100STYLE');
    if (fs.existsSync(root)) {
        const cuts = Object.fromEntries(fs.readFileSync(path.join(root, 'Frame_Cuts.csv'), 'utf8').trim().split(/\r?\n/).slice(1).map(l => { const c = l.split(','); return [c[0], c]; }));
        const column = { BR: 1, BW: 3, FR: 5, FW: 7, ID: 9, SR: 11, SW: 13, TR1: 15 };
        for (const [style, prefix] of Object.entries(styles)) {
            const takes = {}, made = {};
            for (const kind of KINDS) {
                const file = path.join(root, style, `${style}_${kind.take}.bvh`); if (!fs.existsSync(file)) continue;
                takes[kind.take] = takes[kind.take] || take(file, 'xsens', +cuts[style][column[kind.take]], +cuts[style][column[kind.take] + 1]);
                const m = loop(strides(takes[kind.take], kind), kind, `${style} ${kind.name}`); if (m) made[kind.name] = m;
            }
            // To the left as to the right: the better of the two, and its mirror image
            for (const pace of ['Walk', 'Run']) {
                const l = made[pace + '_Left'], r = made[pace + '_Right']; if (!l && !r) continue;
                const from = !r || (l && l.cost < r.cost) ? l : r, other = { ...from, frames: fromLeft(mirrored(from.frames)), speed: [-from.speed[0], 0] };
                made[pace + '_Left'] = from === l ? from : other, made[pace + '_Right'] = from === r ? from : other;
            }
            for (const [name, m] of Object.entries(made)) out.push(finish({ name: prefix + name, frames: m.frames, toeRest: m.toeRest }, { loops: true, speed: m.speed, cut: true }));
        }
    }
    const cmu = path.join(SRC, 'cmu'), loaded = {};
    for (const kind of fs.existsSync(cmu) ? CMU : []) {
        const found = [];
        for (const name of kind.files) {
            const file = path.join(cmu, name + '.bvh'); if (!fs.existsSync(file)) continue;
            loaded[name] = loaded[name] || take(file, 'cmu', 4); // their first frame is the rest pose
            found.push(...strides(loaded[name], kind));
        }
        const m = loop(found, kind, `CMU ${kind.name}`); if (m) out.push(finish({ name: kind.name, frames: m.frames, toeRest: m.toeRest }, { loops: true, speed: m.speed, cut: true }));
    }
    fs.writeFileSync(path.join(__dirname, 'walks.txt'), log.join('\n') + '\n');
    return out;
};
