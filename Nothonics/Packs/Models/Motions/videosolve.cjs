// From the points that videopose.cjs has found in every frame of a video to motion on the engine's people:
//   clipOf(pose, options) -> { clip, notes, facts }   clip: as convert.cjs stores them; notes: what looked unreliable
// What it does, in this order:
//   1. fills frames in which the body was lost, and moments in which a limb was hidden
//   2. puts every point into the room: the picture says in which direction from the camera it lies, the size of the body in
//      the picture how far away the body is, and the pose finder's model only how much nearer or farther each point is than
//      the hips. All of it is calmed without slowing fast moves down (a one-euro filter, run forwards and backwards)
//   3. finds which way is up, from how the body keeps its balance over its feet and from the ground that they stand on
//   4. makes the legs as long as ours, and 5. puts the floor under the feet that stand: those that do not move in the picture
//   6. holds the body so that a standing foot does not slide
//   7. cuts the part that is wanted, builds the turn of every joint from the points around it, and leaves the legs to
//      retarget.cjs, which puts the feet exactly where they were
// How well this works, and what limits it (how deep a point is in the picture is a guess): video.md
const { V, Q } = require('./mathkit.cjs'); const { retarget, OFFSET, PARENTS, NAMES, J, ANKLE } = require('./retarget.cjs'); const { finish } = require('./convert.cjs');

const RATE = 30, LEG = 0.835, UP = [0, 1, 0], DOWN = [0, -1, 0];
// The points of the pose finder (BlazePose); "left" is the person's left
const P = { nose: 0, eye: [2, 5], ear: [7, 8], mouth: [9, 10], shoulder: [11, 12], elbow: [13, 14], wrist: [15, 16], pinky: [17, 18], index: [19, 20], hip: [23, 24], knee: [25, 26], ankle: [27, 28], heel: [29, 30], toe: [31, 32] };
const BODY = [11, 12, 13, 14, 15, 16, 23, 24, 25, 26, 27, 28], COUNT = 33;
const LIMBS = { 'the head': [0, 7, 8], 'the left arm': [13, 15], 'the right arm': [14, 16], 'the left leg': [25, 27], 'the right leg': [26, 28], 'the left foot': [29, 31], 'the right foot': [30, 32] };
// Where our own joints are at rest, and where the points of a face are from the joint of the head (Humanoid.cpp)
const AT = []; for (let i = 0; i < 17; i++) AT.push(PARENTS[i] < 0 ? OFFSET[i] : V.add(AT[PARENTS[i]], OFFSET[i]));
const FACE = { eye: [0.031, 0.102, -0.0775], ear: [0.076, 0.092, 0.012], nose: [0, 0.072, -0.103], mouth: [0.017, 0.0445, -0.0885] };

const mid = (a, b) => V.mul(V.add(a, b), 0.5), clamp = (x, a, b) => Math.max(a, Math.min(b, x)), smooth = (a, b, x) => { const t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
const median = list => { const s = list.slice().sort((a, b) => a - b); return s.length ? s[s.length >> 1] : 0; }, part = (list, share) => { const s = list.slice().sort((a, b) => a - b); return s.length ? s[Math.min(s.length - 1, Math.floor(s.length * share))] : 0; };
const across = (v, axis) => V.sub(v, V.mul(axis, V.dot(v, axis))); // what is left of v at right angles to axis
// The turn that takes our x, y and z to these three directions
function basis(x, y, z) {
    const t = x[0] + y[1] + z[2]; let q;
    if (t > 0) { const s = Math.sqrt(t + 1) * 2; q = [(y[2] - z[1]) / s, (z[0] - x[2]) / s, (x[1] - y[0]) / s, s / 4]; }
    else if (x[0] > y[1] && x[0] > z[2]) { const s = Math.sqrt(1 + x[0] - y[1] - z[2]) * 2; q = [s / 4, (y[0] + x[1]) / s, (z[0] + x[2]) / s, (y[2] - z[1]) / s]; }
    else if (y[1] > z[2]) { const s = Math.sqrt(1 + y[1] - x[0] - z[2]) * 2; q = [(y[0] + x[1]) / s, s / 4, (z[1] + y[2]) / s, (z[0] - x[2]) / s]; }
    else { const s = Math.sqrt(1 + z[2] - x[0] - y[1]) * 2; q = [(z[0] + x[2]) / s, (z[1] + y[2]) / s, s / 4, (x[1] - y[0]) / s]; }
    return Q.norm(q);
}
const upBack = (y, z) => { const x = V.norm(V.cross(y, z)); return basis(x, y, V.cross(x, y)); };   // y is kept, z as near as can be
const rightUp = (x, y) => { const z = V.norm(V.cross(x, y)); return basis(x, V.cross(z, x), z); }; // x is kept
const limited = (q, most) => { const w = clamp(Math.abs(q[3]), 0, 1), a = 2 * Math.acos(w); return a <= most ? q : Q.slerp([0, 0, 0, 1], q[3] < 0 ? q.map(x => -x) : q, most / a); };

// --- Smoothing ---------------------------------------------------------------------------------------------------------------

// The one-euro filter (Casiez, Roussel, Vogel 2012): holds still what is slow, and lets through what is fast. Offline it can
// be run from both ends, so that nothing comes late. `sizes`: how strongly each coordinate is held, 1 as given
function oneEuro(points, least, beta, sizes) {
    const n = points.length, d = points[0].length, alpha = cut => 1 / (1 + RATE / (2 * Math.PI * cut));
    const run = list => {
        const out = [list[0].slice()]; let speed = new Array(d).fill(0);
        for (let i = 1; i < n; i++) {
            const last = out[i - 1], now = list[i], a1 = alpha(1); let fast = 0;
            speed = speed.map((s, k) => s + a1 * ((now[k] - last[k]) * RATE - s)); for (const s of speed) fast += s * s;
            const cut = least + beta * Math.sqrt(fast);
            out.push(now.map((x, k) => last[k] + alpha(cut * (sizes ? sizes[k] : 1)) * (x - last[k])));
        }
        return out;
    };
    const there = run(points), back = run(points.slice().reverse()).reverse();
    return there.map((p, i) => p.map((x, k) => 0.5 * (x + back[i][k])));
}
// Numbers that change slowly: the same from both ends, with one cut
const slow = (list, cut) => oneEuro(list.map(x => [x]), cut, 0).map(p => p[0]);

// Fills the frames of a list that are not `good` from their neighbors; holds the first and the last good one at the ends
function fill(list, good, most = Infinity) {
    const n = list.length; let last = -1;
    for (let i = 0; i <= n; i++) {
        if (i < n && !good[i]) continue;
        if (i - last > 1 && i - last - 1 <= most) for (let k = last + 1; k < i; k++) {
            if (last < 0 && i === n) break;
            list[k] = last < 0 ? list[i].slice() : i === n ? list[last].slice() : list[last].map((x, c) => x + (list[i][c] - x) * (k - last) / (i - last));
        }
        last = i;
    }
}

// The three axes of a spread of points, the widest first: [[size, axis], …] of a symmetric 3x3 matrix (Jacobi)
function axesOf(m) {
    const a = m.map(r => r.slice()), v = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];
    for (let sweep = 0; sweep < 30; sweep++) for (const [p, q] of [[0, 1], [0, 2], [1, 2]]) {
        if (Math.abs(a[p][q]) < 1e-15) continue;
        const th = 0.5 * Math.atan2(2 * a[p][q], a[q][q] - a[p][p]), c = Math.cos(th), s = Math.sin(th);
        for (let k = 0; k < 3; k++) { const x = a[k][p], y = a[k][q]; a[k][p] = c * x - s * y, a[k][q] = s * x + c * y; }
        for (let k = 0; k < 3; k++) { const x = a[p][k], y = a[q][k]; a[p][k] = c * x - s * y, a[q][k] = s * x + c * y; }
        for (let k = 0; k < 3; k++) { const x = v[k][p], y = v[k][q]; v[k][p] = c * x - s * y, v[k][q] = s * x + c * y; }
    }
    return [0, 1, 2].map(k => [a[k][k], [v[0][k], v[1][k], v[2][k]]]).sort((x, y) => y[0] - x[0]);
}

// --- The solver --------------------------------------------------------------------------------------------------------------

// Steps 1 to 6, for all frames. options: from, to (seconds of the video), loop, mode ('stay', 'travel', 'spot'), fov (degrees
// along the longer side of the picture), tilt, roll (degrees, of the camera: instead of finding them), smooth (1: as usual),
// face (degrees to turn the clip), loose (true: without step 6)
function solve(pose, o = {}) {
    const notes = [], facts = {}, wide = pose.width, high = pose.height, n = pose.frames.length;
    if (Math.abs((pose.rate || RATE) - RATE) > 0.01) throw new Error('The frames have to be 30 a second');
    const found = pose.frames.map(f => !!f), lostCount = found.filter(x => !x).length;
    if (n - lostCount < 8) throw new Error(`Nobody was found in the picture (${n - lostCount} of ${n} frames). The whole body has to be in view, large enough, and well lit`);

    // 1. The points: as the pose finder's model has them around the hips, in meters (here x right, y up, z towards the
    // camera), where they are in the picture, in pixels, and how sure the finder is that it sees each
    const cam = [], pix = [], seen = [];
    for (const f of pose.frames) cam.push(f ? f.w.map(p => [p[0], -p[1], -p[2]]) : null), pix.push(f ? f.p.map(p => [p[0] * wide, p[1] * high]) : null), seen.push(f ? f.p.map(p => p[3]) : new Array(COUNT).fill(0));
    let longest = 0, run = 0, runs = 0; for (let i = 0; i < n; i++) { run = found[i] ? 0 : run + 1; if (run === 1) runs++; longest = Math.max(longest, run); }
    facts.frames = n, facts.lost = lostCount, facts.longestGap = longest;
    if (lostCount) notes.push(`The body was lost in ${lostCount} of ${n} frames (${runs} times, at most ${(longest / RATE).toFixed(2)} s on end): they were filled in from the frames around them${longest > 10 ? '. A gap that long is a guess: cut the clip around it with --from and --to' : ''}`);
    const track = k => { const c = cam.map(f => (f ? f[k] : [0, 0, 0])), p = pix.map(f => (f ? f[k] : [0, 0])); fill(c, found), fill(p, found); return { c, p }; };
    const tracks = []; for (let k = 0; k < COUNT; k++) tracks.push(track(k));
    // A limb that is hidden for a moment is guessed worse than what its path says: up to a fifth of a second is bridged
    for (let k = 11; k < COUNT; k++) fill(tracks[k].c, seen.map((s, i) => !found[i] || s[k] >= 0.3), 6);
    facts.hidden = {};
    for (const [name, points] of Object.entries(LIMBS)) {
        let hid = 0; for (let i = 0; i < n; i++) if (found[i] && Math.min(...points.map(k => seen[i][k])) < 0.5) hid++;
        facts.hidden[name] = hid / Math.max(1, n - lostCount);
        if (hid > 0.2 * (n - lostCount)) notes.push(`${name[0].toUpperCase() + name.slice(1)} was hidden in ${Math.round(100 * facts.hidden[name])}% of the frames: there its motion is a guess`);
    }
    let outside = 0, small = []; for (let i = 0; i < n; i++) if (found[i]) {
        const ys = pose.frames[i].p.map(p => p[1]), xs = pose.frames[i].p.map(p => p[0]);
        if (Math.min(...xs, ...ys) < 0 || Math.max(...xs, ...ys) > 1) outside++;
        small.push(Math.max(...ys) - Math.min(...ys));
    }
    facts.outside = outside / (n - lostCount), facts.size = median(small);
    if (outside > 0.05 * (n - lostCount)) notes.push(`Part of the body was outside the picture in ${Math.round(100 * facts.outside)}% of the frames`);
    if (facts.size < 0.3) notes.push(`The body fills only ${Math.round(100 * facts.size)}% of the height of the picture: closer would be more exact`);

    // 2. Where every point is in the room. The picture says exactly in which direction from the camera a point lies; how
    // far away the body is follows from how large it is in the picture ('size' pixels a meter, around the hips); and only
    // how much nearer or farther each point is than the hips is taken from the model of the pose finder, which guesses it
    const size = [];
    for (let i = 0; i < n; i++) {
        let w = 0, mx = 0, my = 0, mu = 0, mv = 0;
        for (const k of BODY) { const g = Math.max(seen[i][k], 0.05), c = tracks[k].c[i], p = tracks[k].p[i]; w += g, mx += g * c[0], my -= g * c[1], mu += g * p[0], mv += g * p[1]; }
        mx /= w, my /= w, mu /= w, mv /= w; let top = 0, bottom = 0;
        for (const k of BODY) { const g = Math.max(seen[i][k], 0.05), c = tracks[k].c[i], p = tracks[k].p[i], dx = c[0] - mx, dy = -c[1] - my; top += g * (dx * (p[0] - mu) + dy * (p[1] - mv)), bottom += g * (dx * dx + dy * dy); }
        size.push(Math.max(top / Math.max(bottom, 1e-9), 1e-3));
    }
    const k0 = o.smooth ?? 1, lens = 0.5 * Math.max(wide, high) / Math.tan(0.5 * (o.fov ?? 62) * Math.PI / 180), calm = slow(size.map(Math.log), 0.8 / k0).map(Math.exp), usual = median(calm);
    // Calmed: the places in the picture, which are seen well, less than the depths, which are guessed. Hands, feet and face tremble most
    const fine = k => (k < 11 || k > 28 || (k > 16 && k < 23) ? 2.5 : 3.5) / k0;
    const seenAt = tracks.map((t, k) => oneEuro(t.p.map(p => [p[0] / usual, p[1] / usual]), fine(k), 4)), deep = tracks.map(t => oneEuro(t.c, 1.5 / k0, 2));
    // Along the line from the camera through the point in the picture, as far as the hips are and the model's bit more or less
    let pts = seenAt.map((list, k) => list.map((p, i) => { const far = lens / calm[i] - deep[k][i][2]; return [(p[0] * usual - 0.5 * wide) * far / lens, -(p[1] * usual - 0.5 * high) * far / lens, -far]; }));
    const at = (i, k) => pts[k][i];
    // How fast a point moves in the picture, in meters a second at the body: a camera that stands still sees a foot that stands, still
    const moves = (k, i) => { const x = Math.min(i + 1, n - 1), y = Math.max(i - 1, 0), p = seenAt[k][x], q = seenAt[k][y]; return Math.hypot(p[0] - q[0], p[1] - q[1]) * usual / calm[i] * RATE / (x - y || 1); };
    // Whoever runs through the picture rolls over the foot that stands: it rests if it is much slower than the body
    const pace = slow(pts[0].map((_, i) => 0.5 * (moves(23, i) + moves(24, i))), 1), slowly = i => Math.max(0.25, 0.35 * pace[i]);
    const rests = (s, i) => found[i] && Math.min(seen[i][P.heel[s]], seen[i][P.toe[s]]) > 0.3 && Math.min(moves(P.heel[s], i), moves(P.toe[s], i)) < slowly(i);

    // 3. Which way is up: a camera seldom looks straight ahead, and the model of the pose finder sees bodies a little from
    // above whatever the camera did. Whoever stands keeps the middle of the body's weight above the feet, bent over or not:
    // that says it well when somebody stays where they are. And whatever feet stand on is level: that says it better once
    // they have stood in places far enough apart, as when somebody walks through the picture
    const soles = [...P.heel, ...P.toe], between = (i, x, y, t) => V.lerp(pts[x][i], pts[y][i], t);
    const weight = i => { // the middle of the weight: head, trunk, arms and legs by their share of it
        let c = V.mul(mid(pts[7][i], pts[8][i]), 0.08); c = V.add(c, V.mul(V.lerp(mid(pts[11][i], pts[12][i]), mid(pts[23][i], pts[24][i]), 0.5), 0.5));
        for (let s = 0; s < 2; s++) c = V.add(c, V.add(V.add(V.mul(between(i, 11 + s, 13 + s, 0.5), 0.027), V.mul(between(i, 13 + s, 15 + s, 0.55), 0.023)), V.add(V.mul(between(i, 23 + s, 25 + s, 0.43), 0.1), V.mul(between(i, 25 + s, 27 + s, 0.5), 0.06))));
        return c;
    };
    const trunk = V.norm([0, 1, 2].map(c => median(pts[0].map((_, i) => V.norm(V.sub(mid(pts[11][i], pts[12][i]), mid(pts[23][i], pts[24][i])))[c]))));
    const told = o.tilt !== undefined || o.roll !== undefined, SOLE = 0.02; // how high the points of heel and toes are over the ground
    let up, upFrom;
    if (told) { const t = (o.tilt || 0) * Math.PI / 180, r = (o.roll || 0) * Math.PI / 180; up = V.norm([Math.sin(r), Math.cos(t) * Math.cos(r), Math.sin(t)]), upFrom = 'as it was told'; }
    else { const leans = Math.acos(clamp(trunk[1], -1, 1)); up = leans < 0.4 ? trunk : UP, upFrom = leans < 0.4 ? 'from how upright the body is: no foot was seen to stand' : 'taken as level: no foot was seen to stand, and the body leans too far to tell'; }
    for (let pass = 0; pass < 3; pass++) {
        // A foot that does not move in the picture stands on the ground, unless it is held in the air: that shows once the ground is known
        const heights = []; for (let i = 0; i < n; i++) for (let s = 0; s < 2; s++) if (rests(s, i)) heights.push(Math.min(V.dot(up, at(i, P.heel[s])), V.dot(up, at(i, P.toe[s]))));
        if (heights.length < 8) break;
        const floor = median(heights) - SOLE, stood = [], balance = [0, 0, 0]; let stand = 0;
        for (let i = 0; i < n; i++) if (found[i]) {
            const under = [];
            for (let s = 0; s < 2; s++) if (rests(s, i) && (pass === 0 || Math.min(V.dot(up, at(i, P.heel[s])), V.dot(up, at(i, P.toe[s]))) - floor < 0.17)) stood.push(at(i, P.heel[s]), at(i, P.toe[s])), under.push(mid(at(i, P.heel[s]), at(i, P.toe[s])));
            // Knees and hands on the ground carry the body too
            if (pass > 0) for (const k of [...P.knee, ...P.wrist]) if (seen[i][k] > 0.3 && V.dot(up, at(i, k)) - floor < 0.12 && moves(k, i) < 0.25 && pace[i] < 0.5) under.push(at(i, k));
            if (under.length) { const d = V.sub(weight(i), under.reduce((x, y) => V.add(x, y), [0, 0, 0]).map(x => x / under.length)); for (let c = 0; c < 3; c++) balance[c] += d[c]; stand++; }
        }
        if (told || stand < 8) break;
        // Nobody films a whole body with the camera tilted by more than 30 degrees: then the body is not in balance, but leans on something or lies
        if (Math.acos(clamp(V.norm(balance)[1], -1, 1)) > 0.52) { up = UP, upFrom = 'taken as level: the body does not stand over its feet'; continue; }
        const first = V.norm(balance); upFrom = 'from how the body keeps its balance over its feet';
        const mean = stood.reduce((x, y) => V.add(x, y), [0, 0, 0]).map(x => x / stood.length), m = [[0, 0, 0], [0, 0, 0], [0, 0, 0]];
        for (const p of stood) { const d = V.sub(p, mean); for (let x = 0; x < 3; x++) for (let y = 0; y < 3; y++) m[x][y] += d[x] * d[y] / stood.length; }
        // The flattest direction of the places where feet stood, held towards the balance as strongly as places a quarter of
        // a meter apart would: the points of a foot are not found exactly enough for less to say much
        const hold = 0.25 * 0.25; for (let x = 0; x < 3; x++) for (let y = 0; y < 3; y++) m[x][y] -= hold * first[x] * first[y];
        const axes = axesOf(m), flat = axes[2][1]; up = V.dot(flat, first) < 0 ? V.mul(flat, -1) : flat;
        if (Math.sqrt(Math.max(0, axes[1][0])) > 0.25) upFrom = 'from the ground under the feet';
    }
    facts.tilt = Math.atan2(up[2], up[1]) * 180 / Math.PI, facts.roll = Math.asin(clamp(up[0], -1, 1)) * 180 / Math.PI, facts.upFrom = upFrom;
    const upright = Q.fromTo(up, UP);

    // 4. As large as our people: by the legs, where they were seen
    const legs = []; for (let i = 0; i < n; i++) if (found[i]) for (let s = 0; s < 2; s++) if (Math.min(seen[i][P.knee[s]], seen[i][P.ankle[s]]) > 0.5) legs.push(V.len(V.sub(pts[P.knee[s]][i], pts[P.hip[s]][i])) + V.len(V.sub(pts[P.ankle[s]][i], pts[P.knee[s]][i])));
    if (legs.length < 8) for (let i = 0; i < n; i++) if (found[i]) for (let s = 0; s < 2; s++) legs.push(V.len(V.sub(pts[P.knee[s]][i], pts[P.hip[s]][i])) + V.len(V.sub(pts[P.ankle[s]][i], pts[P.knee[s]][i])));
    const scale = LEG / median(legs); facts.scale = scale;
    pts = pts.map(list => list.map(p => V.mul(Q.rot(upright, p), scale)));

    // 5. The floor, and when each foot stands on it. A foot that stands flat has its ankle as high as ours
    const flatAnkles = [], heelDrops = [], toeDrops = [], lows = [];
    for (let i = 0; i < n; i++) for (let s = 0; s < 2; s++) if (rests(s, i)) {
        const heel = at(i, P.heel[s]), toe = at(i, P.toe[s]), ankle = at(i, P.ankle[s]); lows.push(Math.min(heel[1], toe[1]));
        if (Math.max(moves(P.heel[s], i), moves(P.toe[s], i)) < slowly(i)) flatAnkles.push(ankle[1]), heelDrops.push(ankle[1] - heel[1]), toeDrops.push(ankle[1] - toe[1]);
    }
    const sure = flatAnkles.length >= 6, heelDrop = sure ? median(heelDrops) : 0.065, toeDrop = sure ? median(toeDrops) : 0.065;
    let floor = sure ? median(flatAnkles) - ANKLE : lows.length >= 6 ? median(lows) - (ANKLE - 0.065) : null;
    if (floor === null) { const all = []; for (let i = 0; i < n; i++) if (found[i]) for (const k of soles) all.push(at(i, k)[1]); floor = part(all, 0.05) - (ANKLE - 0.065); notes.push('No foot was seen to stand: the height of the floor is a guess, from the lowest that the feet came'); }
    pts = pts.map(list => list.map(p => [p[0], p[1] - floor, p[2]]));
    const heelUp = (i, s) => at(i, P.heel[s])[1] - (ANKLE - heelDrop), toeUp = (i, s) => at(i, P.toe[s])[1] - (ANKLE - toeDrop);
    const touches = [[], []], stands = [[], []], carried = [[], []];
    for (let s = 0; s < 2; s++) {
        for (let i = 0; i < n; i++) carried[s].push(moves(P.heel[s], i) > slowly(i) && moves(P.toe[s], i) < moves(P.heel[s], i) ? P.toe[s] : P.heel[s]), touches[s].push(rests(s, i) && Math.min(heelUp(i, s), toeUp(i, s)) < 0.12);
        // A frame or two in which a standing foot seemed to move belong to its standing; a touch of two frames is none
        for (let i = 1; i + 2 < n; i++) if (touches[s][i - 1] && !touches[s][i] && (touches[s][i + 1] || touches[s][i + 2])) touches[s][i] = true;
        for (let i = 0; i < n;) { let e = i; while (e < n && touches[s][e] === touches[s][i]) e++; if (touches[s][i] && e - i < 3 && i > 0 && e < n) for (let k = i; k < e; k++) touches[s][k] = false; i = e; }
        for (let i = 0; i < n; i++) stands[s].push(touches[s][i] && Math.max(moves(P.heel[s], i), moves(P.toe[s], i)) < 1.2 * slowly(i) && heelUp(i, s) < 0.08);
        for (let i = 1; i + 2 < n; i++) if (stands[s][i - 1] && !stands[s][i] && touches[s][i] && (stands[s][i + 1] || stands[s][i + 2])) stands[s][i] = true;
    }
    facts.stood = [0, 1].map(s => touches[s].filter(Boolean).length / n);

    // 6. The body is held by the feet that stand: each stays where it stood, at the height of the floor. Between two
    // stands, what had to be changed goes over evenly
    if (!o.loose) {
        const fix = new Array(n).fill(null), count = new Array(n).fill(0);
        for (let s = 0; s < 2; s++) for (let i = 0; i < n;) {
            let e = i; while (e < n && touches[s][e] === touches[s][i] && carried[s][e] === carried[s][i]) e++;
            if (touches[s][i] && e - i >= 3) {
                const k = carried[s][i], where = [0, 0, 0]; for (let f = i; f < e; f++) { const p = at(f, k); where[0] += p[0] / (e - i), where[2] += p[2] / (e - i); }
                where[1] = ANKLE - (k === P.toe[s] ? toeDrop : heelDrop);
                for (let f = i; f < e; f++) { const d = V.sub(where, at(f, k)); fix[f] = fix[f] ? V.add(fix[f], d) : d, count[f]++; }
            }
            i = e;
        }
        const held = count.map(w => w > 0); for (let i = 0; i < n; i++) fix[i] = fix[i] ? V.mul(fix[i], 1 / count[i]) : [0, 0, 0];
        if (held.some(Boolean)) { fill(fix, held); const even = oneEuro(fix, 5, 0); pts = pts.map(list => list.map((p, i) => V.add(p, even[i]))); }
        facts.held = held.filter(Boolean).length / n;
    }

    // 7. The part that is wanted, and which way the body looks
    const start = pose.start || 0, a = clamp(Math.round(((o.from ?? start) - start) * RATE), 0, n - 1), b = clamp(o.to === undefined ? n - 1 : Math.round((o.to - start) * RATE), a + 1, n - 1);
    const heading = []; for (let i = 0; i < n; i++) { const right = V.add(V.sub(pts[P.hip[1]][i], pts[P.hip[0]][i]), V.mul(V.sub(pts[P.shoulder[1]][i], pts[P.shoulder[0]][i]), 0.5)), ahead = V.cross(UP, right); heading.push(Math.atan2(-ahead[0], -ahead[2])); }
    for (let i = 1; i < n; i++) heading[i] = heading[i - 1] + Math.atan2(Math.sin(heading[i] - heading[i - 1]), Math.cos(heading[i] - heading[i - 1]));
    // How flat each foot stands, from 0 to 1: it comes and goes over a few frames, so that nothing jumps
    const flat = stands.map(list => list.map((_, i) => { let sum = 0; for (let k = -2; k <= 2; k++) sum += list[clamp(i + k, 0, n - 1)] ? 0.2 : 0; return sum; }));
    const ground = pts[0].map((_, i) => { const m = mid(pts[23][i], pts[24][i]); return [m[0], 0, m[2]]; });
    return { pts, ground, touches, stands, flat, heading: slow(heading, 1.5), seen, a, b, notes, facts, toeDrop };
}

// The turn of every joint, from the points of one frame that stand in our world already: at(k) gives the place of point k
function turnsOf(at, seen, flat) {
    const W = new Array(17), side = s => (s ? 3 : 0), dir = (from, to) => V.norm(V.sub(at(to), at(from)));
    const hipMid = mid(at(23), at(24)), shoulderMid = mid(at(11), at(12)), spine = V.norm(V.sub(shoulderMid, hipMid));
    const sideways = (l, r) => { const x = across(V.sub(at(r), at(l)), spine); return V.len(x) > 1e-4 ? V.norm(x) : [1, 0, 0]; };
    // Hips and chest share one line from the hips to the shoulders, and each looks where its own two points say
    W[J.hips] = upBack(spine, V.cross(sideways(23, 24), spine)), W[J.chest] = upBack(spine, V.cross(sideways(11, 12), spine)), W[J.spine] = Q.slerp(W[J.hips], W[J.chest], 0.5);
    // The head: across from ear to ear, up from the mouth to the eyes, as far as the face is seen
    const faceSeen = smooth(0.3, 0.7, Math.min(seen[0], seen[7], seen[8])), across2 = V.sub(at(8), at(7)), rise = V.sub(mid(at(2), at(5)), mid(at(9), at(10)));
    let head = W[J.chest];
    if (faceSeen > 0 && V.len(across2) > 1e-4 && V.len(V.cross(across2, rise)) > 1e-6) head = Q.norm(Q.mul(rightUp(V.norm(across2), V.norm(rise)), Q.inv(FACE_REST)));
    const turned = limited(Q.norm(Q.mul(Q.inv(W[J.chest]), head)), 1.2);
    W[J.head] = Q.norm(Q.mul(W[J.chest], Q.slerp([0, 0, 0, 1], turned, faceSeen))), W[J.neck] = Q.slerp(W[J.chest], W[J.head], 0.5);
    for (let s = 0; s < 2; s++) {
        // An arm: the elbow bends forward. A straight one says nothing about how it is turned: then it hangs from the chest
        const upper = dir(P.shoulder[s], P.elbow[s]), fore = dir(P.elbow[s], P.wrist[s]), bend = across(fore, upper), hang = Q.rot(Q.fromTo(Q.rot(W[J.chest], DOWN), upper), Q.rot(W[J.chest], [0, 0, 1]));
        const w = smooth(0.3, 0.7, V.len(bend)), back = V.add(V.mul(V.norm(bend), -w), V.mul(V.norm(across(hang, upper)), 1 - w));
        const shoulder = upBack(V.mul(upper, -1), V.len(back) > 1e-3 ? back : hang), elbow = Q.norm(Q.mul(Q.fromTo(upper, fore), shoulder));
        const handSeen = smooth(0.3, 0.7, Math.min(seen[P.wrist[s]], seen[P.index[s]], seen[P.pinky[s]])), hand = V.sub(mid(at(P.index[s]), at(P.pinky[s])), at(P.wrist[s]));
        const wrist = V.len(hand) > 1e-4 ? Q.slerp([0, 0, 0, 1], limited(Q.fromTo(fore, hand), 1.0), handSeen) : [0, 0, 0, 1];
        W[J['shoulder.l'] + side(s)] = shoulder, W[J['elbow.l'] + side(s)] = elbow, W[J['wrist.l'] + side(s)] = Q.norm(Q.mul(wrist, elbow));
        // A leg: the knee bends backward. A straight one is turned as its foot points
        const thigh = dir(P.hip[s], P.knee[s]), shin = dir(P.knee[s], P.ankle[s]), fold = across(shin, thigh), foot = V.sub(at(P.toe[s]), at(P.heel[s])), toes = across(foot, thigh);
        const wl = smooth(0.12, 0.45, V.len(fold)), behind = V.add(V.mul(V.norm(fold), wl), V.mul(V.len(toes) > 1e-4 ? V.norm(toes) : Q.rot(W[J.hips], [0, 0, -1]), -(1 - wl)));
        const hip = upBack(V.mul(thigh, -1), V.len(behind) > 1e-3 ? behind : Q.rot(W[J.hips], [0, 0, 1])), knee = Q.norm(Q.mul(Q.fromTo(thigh, shin), hip));
        // A foot: along from heel to toes, level from side to side; flat on the ground while it stands
        let along = V.len(foot) > 1e-4 ? V.norm(foot) : Q.rot(knee, [0, 0, -1]); along = V.norm([along[0], along[1] * (1 - flat[s]), along[2]]);
        const level = V.cross(UP, V.mul(along, -1)), ankle = V.len(level) > 0.25 ? upBack(V.cross(V.mul(along, -1), V.norm(level)), V.mul(along, -1)) : knee;
        W[J['thigh.l'] + side(s)] = hip, W[J['knee.l'] + side(s)] = knee, W[J['ankle.l'] + side(s)] = ankle;
    }
    return W;
}
const FACE_REST = rightUp([1, 0, 0], V.norm([0, FACE.eye[1] - FACE.mouth[1], FACE.eye[2] - FACE.mouth[2]]));

// The motion on our people. See solve() for the options
function clipOf(pose, o = {}) {
    const S = solve(pose, o), { pts, ground, notes, facts } = S, mode = o.mode || 'stay', n = pts[0].length;
    let a = S.a, b = S.b;
    const yawQ = t => Q.axis(UP, t);
    // A loop ends where it began: near the two cuts, the two moments that are most alike
    const world = i => { const turn = yawQ(-S.heading[i]); return k => Q.rot(turn, V.sub(pts[k][i], ground[i])); };
    if (o.loop) {
        const shape = i => { const at = world(i); return BODY.map(k => at(k)); }, apart = (x, y) => { let d = 0; for (let k = 0; k < x.length; k++) d += V.len(V.sub(x[k], y[k])); return d / x.length; };
        const reach = o.from === undefined && o.to === undefined ? 0 : 6; let best = Infinity, ba = a, bb = b;
        const shapes = new Map(), get = i => { if (!shapes.has(i)) shapes.set(i, { now: shape(i), next: shape(Math.min(i + 1, n - 1)) }); return shapes.get(i); };
        for (let i = Math.max(0, a - reach); i <= Math.min(n - 2, a + reach); i++) for (let k = Math.max(i + 8, b - reach); k <= Math.min(n - 2, b + reach); k++) {
            const x = get(i), y = get(k), cost = apart(x.now, y.now) + apart(x.next, y.next) + 0.004 * (Math.abs(i - a) + Math.abs(k - b));
            if (cost < best) best = cost, ba = i, bb = k;
        }
        a = ba, b = bb, facts.loopGap = apart(get(a).now, get(b).now);
        if (facts.loopGap > 0.08) notes.push(`The end of the loop is ${(100 * facts.loopGap).toFixed(0)} cm away from its beginning in the mean of the body: it was pulled shut, which shows. Cut it where the motion repeats`);
    }
    facts.from = (pose.start || 0) + a / RATE, facts.to = (pose.start || 0) + b / RATE;
    const count = b - a + 1;
    // Where the character is while the body moves: it stays where it was, goes along, or the going is taken out of a walk
    const facing = (o.loop || mode === 'spot' ? median(S.heading.slice(a, b + 1)) : S.heading[a]) - (o.face || 0) * Math.PI / 180, home = yawQ(-facing);
    const gone = V.sub(ground[b], ground[a]), far = V.len(gone), calmGround = oneEuro(ground, 1.2, 0);
    let origin; // of each frame: the place on the ground, and the turn, from which the body is seen
    if (mode === 'spot') origin = i => ({ p: V.add(ground[a], V.mul(gone, (i - a) / (count - 1))), yaw: facing });
    else if (mode === 'travel') origin = i => ({ p: calmGround[i], yaw: facing });
    else { const p = o.loop ? ground.slice(a, b + 1).reduce((x, y) => V.add(x, y), [0, 0, 0]).map(x => x / count) : ground[a]; origin = () => ({ p, yaw: facing }); }
    if (mode !== 'travel' && mode !== 'spot' && far > 0.6) notes.push(`The body goes ${far.toFixed(1)} m in this clip, and the character stays where it is: say --travel to take it along, or --spot for a walk on the spot`);
    const depth = Math.abs(ground[b][2] - ground[a][2]); if (depth > 0.5) notes.push(`The body comes ${depth.toFixed(1)} m nearer or goes farther: how far depends on the lens. Say --fov if it looks wrong, or film from the side`);

    // Our own joints by name, with the points and turns of every frame, for retarget.cjs
    const names = NAMES.concat(['toe.l', 'toe.r']), rest = { pos: AT.concat([[-0.095, 0, -0.17], [0.095, 0, -0.17]]), rot: names.map(() => [0, 0, 0, 1]) }, frames = [];
    for (let i = a; i <= b; i++) {
        const from = origin(i), place = k => Q.rot(home, V.sub(pts[k][i], from.p));
        const flat = [S.flat[0][i], S.flat[1][i]], W = turnsOf(place, S.seen[i], flat), pos = AT.map(p => p.slice());
        for (let s = 0; s < 2; s++) {
            const o3 = s ? 3 : 0; pos[J['thigh.l'] + o3] = place(P.hip[s]), pos[J['ankle.l'] + o3] = place(P.ankle[s]);
            // A foot that stands flat has its ankle exactly as high as ours; toes on the ground are at 0
            const ankle = pos[J['ankle.l'] + o3]; ankle[1] = Math.max(0.04, ankle[1] + (ANKLE - ankle[1]) * flat[s]);
            const toe = place(P.toe[s]); pos.push([toe[0], toe[1] - (ANKLE - S.toeDrop), toe[2]]);
        }
        frames.push({ pos, rot: W.concat([[0, 0, 0, 1], [0, 0, 0, 1]]) });
    }
    // Hips that were measured too high for a leg to reach the foot it stands on come down as far as it takes
    const drop = frames.map((f, i) => {
        let d = 0;
        for (let s = 0; s < 2; s++) if (S.touches[s][a + i]) { const hip = f.pos[J['thigh.l'] + (s ? 3 : 0)], ankle = f.pos[J['ankle.l'] + (s ? 3 : 0)], reach = 0.97 * LEG; d = Math.min(d, Math.sqrt(Math.max(0.01, reach * reach - (hip[0] - ankle[0]) ** 2 - (hip[2] - ankle[2]) ** 2)) - (hip[1] - ankle[1])); }
        return d;
    }), evenDrop = slow(drop, 4);
    frames.forEach((f, i) => { for (const j of [J['thigh.l'], J['thigh.r']]) f.pos[j] = [f.pos[j][0], f.pos[j][1] + Math.min(0, evenDrop[i]), f.pos[j][2]]; });
    facts.dropped = -Math.min(...evenDrop);
    const made = retarget({ names, parents: PARENTS.concat([J['ankle.l'], J['ankle.r']]), rest, clips: [{ name: o.name || 'Video', rate: RATE, frames }] }, 'ours', { floor: 0 })[0];
    let short = 0;
    made.frames.forEach((f, i) => {
        f.stands = [S.stands[0][a + i], S.stands[1][a + i]], f.touches = [S.touches[0][a + i], S.touches[1][a + i]];
        for (let s = 0; s < 2; s++) if (f.touches[s] && V.len(V.sub(f.ankle[s], frames[i].pos[J['ankle.l'] + (s ? 3 : 0)])) > 0.03) short++;
        if (mode === 'travel') { const p = Q.rot(home, V.sub(calmGround[a + i], calmGround[a])); f.rootPos = [p[0], 0, p[2]], f.hips = V.add(f.hips, f.rootPos), f.ankle = f.ankle.map(x => V.add(x, f.rootPos)), f.toe = f.toe.map(x => V.add(x, f.rootPos)); }
    });
    facts.short = short / (2 * count); if (facts.short > 0.1) notes.push(`A leg was too short to reach the foot it stood on in ${Math.round(100 * facts.short)}% of the frames: there the foot is not where it was seen`);
    if (o.loop) { // what is missing between the end and the beginning is spread over the loop
        const F = made.frames, last = F[count - 1], first = F[0], gap = first.q.map((q, j) => Q.mul(q, Q.inv(last.q[j]))), drift = V.sub(first.hips, last.hips);
        for (let i = 0; i < count; i++) { const t = i / (count - 1), f = F[i]; f.q = f.q.map((q, j) => Q.norm(Q.mul(Q.slerp([0, 0, 0, 1], gap[j], t), q))), f.hips = V.add(f.hips, V.mul(drift, t)); }
        F[count - 1].ankle = first.ankle, F[count - 1].toe = first.toe;
    }
    const velocity = Q.rot(home, V.mul(gone, RATE / (count - 1)));
    facts.count = count, facts.far = far, facts.mode = mode;
    // A walk on the spot begins as the left foot comes down, as all walks do; anything else begins where it was cut
    return { clip: finish(made, { name: o.name || 'Video', loops: !!o.loop, speed: mode === 'spot' ? [velocity[0], velocity[2]] : [0, 0], cut: mode !== 'spot' }), notes, facts };
}
module.exports = { clipOf, solve, turnsOf, oneEuro, RATE, FACE, AT };
