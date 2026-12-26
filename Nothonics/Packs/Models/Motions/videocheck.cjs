// Says how well video.cjs works, by sending motion that is known through it and comparing what comes back.
//   node videocheck.cjs <clip that video.cjs made, .json> <name of the clip it shows> [--shift=frames]
//       for a film of one of our own people doing a clip of Human.motions (video.md says how to make one)
//   node videocheck.cjs --self <name of a clip> [--view=60 --tilt=10 --far=4 --noise=0.01 --fov=62 --loop]
//       without any picture: the points that a perfect pose finder would give for the clip, seen by a camera that stands
//       `view` degrees to the side of the front and looks down by `tilt`, with `noise` meters of trembling on every point.
//       This shows what the arithmetic after the pose finder costs, and nothing about the pose finder
// The numbers: how far the limbs point away from where they should (degrees), how far each joint is turned away (degrees,
// with the twist along the limb, which points alone cannot show), how far the joints and the feet are from their places
// (cm, after the hips of both are laid on each other, and for the feet also as they are), and how often the feet stand
// when they should.
const fs = require('fs'), path = require('path'); const { V, Q } = require('./mathkit.cjs'); const { fk, J, PARENTS, NAMES } = require('./retarget.cjs');
const RATE = 30, deg = 180 / Math.PI;

// Human.motions as convert.cjs writes it: [{ name, loops, moves, speed, frames: [{ hips, q, root, contacts }] }]
function readMotions(file) {
    const b = fs.readFileSync(file); if (b.toString('latin1', 0, 4) !== 'NTMO') throw new Error(file + ' is not a file of motions');
    const count = b.readUInt32LE(12), HEAD = 24, CLIP = 64, FRAME = 164, clips = [];
    for (let c = 0; c < count; c++) {
        const at = HEAD + c * CLIP, first = b.readUInt32LE(at + 40), n = b.readUInt32LE(at + 44), flags = b.readUInt32LE(at + 48), frames = [];
        let end = at; while (end < at + 40 && b[end]) end++;
        for (let i = 0; i < n; i++) {
            const o = HEAD + count * CLIP + (first + i) * FRAME, q = [];
            for (let j = 0; j < 17; j++) q.push(Q.norm([0, 1, 2, 3].map(k => b.readInt16LE(o + 12 + j * 8 + k * 2) / 32767)));
            frames.push({ hips: [0, 1, 2].map(k => b.readFloatLE(o + k * 4)), q, root: [0, 1, 2].map(k => b.readFloatLE(o + 148 + k * 4)), contacts: b[o + 160] });
        }
        clips.push({ name: b.toString('latin1', at, end), loops: !!(flags & 1), moves: !!(flags & 2), speed: [b.readFloatLE(at + 52), b.readFloatLE(at + 56)], frames });
    }
    return clips;
}
const HUMAN = path.join(__dirname, '../Assets/Motions/Human.motions');
const known = name => { const c = readMotions(HUMAN).find(x => x.name === name); if (!c) throw new Error('There is no clip ' + name + ' in Human.motions'); return c; };

// The 33 points that a pose finder would give for a clip of ours, seen by a camera. See the top of the file
function pointsOf(clip, o = {}) {
    const { FACE } = require('./videosolve.cjs'), wide = o.wide || 1280, high = o.high || 720, lens = 0.5 * Math.max(wide, high) / Math.tan(0.5 * (o.fov ?? 62) / deg);
    const view = (o.view ?? 60) / deg, tilt = (o.tilt ?? 0) / deg, far = o.far ?? 4, noise = o.noise || 0, walk = o.walk || [0, 0];
    // The camera: `view` to the side of where the body looks at rest (-z), a little above the hips, looking down by `tilt`
    const turn = Q.mul(Q.axis([0, 1, 0], Math.PI - view), Q.axis([1, 0, 0], -tilt)), right = Q.rot(turn, [1, 0, 0]), up = Q.rot(turn, [0, 1, 0]), back = Q.rot(turn, [0, 0, 1]), eye = V.add([0, o.look ?? 1, 0], V.mul(back, far));
    let seed = 7; const rnd = () => { seed = (seed * 1664525 + 1013904223) >>> 0; return seed / 4294967296; }, gauss = () => Math.sqrt(-2 * Math.log(rnd() + 1e-12)) * Math.cos(2 * Math.PI * rnd());
    const frames = clip.frames.map((f, i) => {
        const { pos, rot } = fk(V.add(f.hips, [walk[0] * i / RATE, 0, walk[1] * i / RATE]), f.q), from = (j, p) => V.add(pos[j], Q.rot(rot[j], p)), pts = new Array(33);
        const face = (name, s) => from(J.head, [FACE[name][0] * (s ? 1 : -1), FACE[name][1], FACE[name][2]]);
        pts[0] = face('nose', 0); for (const k of [1, 2, 3]) pts[k] = face('eye', 0); for (const k of [4, 5, 6]) pts[k] = face('eye', 1);
        pts[7] = face('ear', 0), pts[8] = face('ear', 1), pts[9] = face('mouth', 0), pts[10] = face('mouth', 1);
        for (let s = 0; s < 2; s++) {
            const o3 = s ? 3 : 0, m = s ? 1 : -1, wrist = J['wrist.l'] + o3, ankle = J['ankle.l'] + o3;
            pts[11 + s] = pos[J['shoulder.l'] + o3], pts[13 + s] = pos[J['elbow.l'] + o3], pts[15 + s] = pos[wrist];
            pts[17 + s] = from(wrist, [0, -0.09, 0.03]), pts[19 + s] = from(wrist, [0, -0.1, -0.03]), pts[21 + s] = from(wrist, [-m * 0.03, -0.05, -0.04]);
            pts[23 + s] = pos[J['thigh.l'] + o3], pts[25 + s] = pos[J['knee.l'] + o3], pts[27 + s] = pos[ankle], pts[29 + s] = from(ankle, [0, -0.065, 0.05]), pts[31 + s] = from(ankle, [0, -0.07, -0.17]);
        }
        const seen = pts.map(p => { const d = V.sub(p.map(x => x + noise * gauss()), eye); return [V.dot(d, right), V.dot(d, up), V.dot(d, back)]; }), mid = V.mul(V.add(seen[23], seen[24]), 0.5);
        return { p: seen.map(c => [(0.5 * wide + lens * c[0] / -c[2]) / wide, (0.5 * high - lens * c[1] / -c[2]) / high, 0, 1]), w: seen.map(c => [c[0] - mid[0], -(c[1] - mid[1]), -(c[2] - mid[2]), 1]) };
    });
    return { width: wide, height: high, rate: RATE, start: 0, frames };
}

// Where the joints of a stored clip are, frame by frame, from the place of the character
const posed = clip => clip.frames.map(f => fk(f.hips, f.q));
const BONES = [['hips', 'chest'], ['neck', 'head'], ['shoulder.l', 'elbow.l'], ['elbow.l', 'wrist.l'], ['shoulder.r', 'elbow.r'], ['elbow.r', 'wrist.r'], ['thigh.l', 'knee.l'], ['knee.l', 'ankle.l'], ['thigh.r', 'knee.r'], ['knee.r', 'ankle.r']];

// made and truth: stored clips. Returns the numbers, after the made one has been turned and moved as a whole to lie on the
// truth as well as it can: which way a clip looks and where it stands is for whoever cuts it to say
function compare(made, truth, shift) {
    const A = posed(made), B = posed(truth), nb = B.length, pick = i => (truth.loops ? ((i % nb) + nb) % nb : Math.max(0, Math.min(nb - 1, i)));
    const lay = s => { // the turn about the upright and the shift along the ground that fit best
        let sxx = 0, sxz = 0, n = 0; const ca = [0, 0, 0], cb = [0, 0, 0];
        A.forEach((a, i) => a.pos.forEach((p, j) => { const q = B[pick(i + s)].pos[j]; for (let k = 0; k < 3; k++) ca[k] += p[k], cb[k] += q[k]; n++; }));
        for (let k = 0; k < 3; k++) ca[k] /= n, cb[k] /= n;
        A.forEach((a, i) => a.pos.forEach((p, j) => { const q = B[pick(i + s)].pos[j], x = p[0] - ca[0], z = p[2] - ca[2], u = q[0] - cb[0], w = q[2] - cb[2]; sxx += x * u + z * w, sxz += z * u - x * w; }));
        const yaw = Math.atan2(sxz, sxx), turn = Q.axis([0, 1, 0], yaw), moved = V.sub(cb, Q.rot(turn, ca)); moved[1] = 0;
        let err = 0; A.forEach((a, i) => a.pos.forEach((p, j) => { err += V.len(V.sub(V.add(Q.rot(turn, p), moved), B[pick(i + s)].pos[j])); }));
        return { yaw, turn, moved, err: err / n };
    };
    let best = null, at = 0;
    // In time too: a few frames either way, and a loop may begin anywhere in its round
    for (const s of shift !== undefined ? [shift] : truth.loops ? B.map((_, i) => i) : [-4, -3, -2, -1, 0, 1, 2, 3, 4]) { const l = lay(s); if (!best || l.err < best.err) best = l, at = s; }
    const limb = [], turnOff = [], shape = [], feet = [], hipsOff = [], perJoint = NAMES.map(() => []), perBone = BONES.map(() => []), overTime = []; let agree = 0, flatAgree = 0;
    A.forEach((a, i) => {
        const b = B[pick(i + at)], pos = a.pos.map(p => V.add(Q.rot(best.turn, p), best.moved)), rot = a.rot.map(r => Q.norm(Q.mul(best.turn, r))), off = V.sub(b.pos[0], pos[0]), now = { limb: [], feet: [] };
        for (const [x, y] of BONES) { const d = Math.acos(Math.max(-1, Math.min(1, V.dot(V.norm(V.sub(pos[J[y]], pos[J[x]])), V.norm(V.sub(b.pos[J[y]], b.pos[J[x]])))))) * deg; limb.push(d), now.limb.push(d), perBone[now.limb.length - 1].push(d); }
        for (let j = 0; j < 17; j++) { const d = Q.angle(rot[j], b.rot[j]) * deg; turnOff.push(d), perJoint[j].push(d); shape.push(100 * V.len(V.sub(V.add(pos[j], off), b.pos[j]))); }
        for (const j of [J['ankle.l'], J['ankle.r']]) { const d = 100 * V.len(V.sub(pos[j], b.pos[j])); feet.push(d), now.feet.push(d); }
        hipsOff.push(100 * V.len(off));
        const ca = made.frames[i].contacts, cb = truth.frames[pick(i + at)].contacts; agree += ((ca >> 2) & 3) === ((cb >> 2) & 3) ? 1 : 0, flatAgree += (ca & 3) === (cb & 3) ? 1 : 0;
        overTime.push(now);
    });
    const mean = l => l.reduce((x, y) => x + y, 0) / Math.max(1, l.length), high = l => l.slice().sort((x, y) => x - y)[Math.floor(0.95 * (l.length - 1))], most = l => Math.max(...l);
    return { frames: A.length, shift: at, yaw: best.yaw * deg, moved: 100 * Math.hypot(best.moved[0], best.moved[2]),
        limb: [mean(limb), high(limb), most(limb)], turn: [mean(turnOff), high(turnOff), most(turnOff)], shape: [mean(shape), high(shape), most(shape)], feet: [mean(feet), high(feet), most(feet)], hips: [mean(hipsOff), high(hipsOff), most(hipsOff)],
        touch: agree / A.length, flat: flatAgree / A.length, joints: NAMES.map((name, j) => [name, mean(perJoint[j])]), bones: BONES.map((b, k) => [b[1] === 'chest' ? 'trunk' : b[1] === 'head' ? 'neck' : b[0], mean(perBone[k])]), overTime: overTime.map(t => [mean(t.limb), mean(t.feet)]) };
}

function report(r, say = console.log) {
    const three = l => `${l[0].toFixed(1)} in the mean, ${l[1].toFixed(1)} for 95 of 100, ${l[2].toFixed(1)} at worst`;
    say(`${r.frames} frames compared${r.shift ? `, ${r.shift} frames apart in time` : ''}; laid on each other by a turn of ${r.yaw.toFixed(1)} degrees and ${r.moved.toFixed(1)} cm`);
    say(`  limbs point off by    ${three(r.limb)} degrees`);
    say(`  joints are turned off ${three(r.turn)} degrees (with the twist along the limbs)`);
    say(`  joints are off by     ${three(r.shape)} cm, hips on hips`);
    say(`  hips are off by       ${three(r.hips)} cm`);
    say(`  feet are off by       ${three(r.feet)} cm, as they are`);
    say(`  feet touch the ground when they should in ${Math.round(100 * r.touch)}% of the frames, and stand flat in ${Math.round(100 * r.flat)}%`);
    say('  limbs point off, by limb: ' + r.bones.map(([n, d]) => `${n} ${d.toFixed(0)}`).join(', '));
    say('  joints are turned off, by joint: ' + r.joints.map(([n, d]) => `${n} ${d.toFixed(0)}`).join(', '));
    const step = Math.max(1, Math.round(r.overTime.length / 12)), rows = []; for (let i = 0; i < r.overTime.length; i += step) rows.push(`${(i / RATE).toFixed(1)}s ${r.overTime[i][0].toFixed(0)}°/${r.overTime[i][1].toFixed(0)}cm`);
    say('  over time, limbs/feet: ' + rows.join('  '));
}

if (require.main === module) {
    const args = process.argv.slice(2), opt = {}, rest = [];
    for (const a of args) { const m = /^--([a-z]+)(?:=(.*))?$/.exec(a); if (m) opt[m[1]] = m[2] === undefined ? true : isNaN(+m[2]) ? m[2] : +m[2]; else rest.push(a); }
    try {
        if (opt.self) {
            const { clipOf } = require('./videosolve.cjs'), truth = known(rest[0]), o = { loop: opt.loop ?? truth.loops, fov: opt.fov, name: rest[0], mode: opt.mode, smooth: opt.smooth };
            // A walk on the spot is filmed as a walk: the body goes as fast as the clip says, several rounds of it, and --spot takes that out again
            const walks = Math.hypot(...truth.speed) > 0, rounds = walks ? { ...truth, frames: [].concat(truth.frames, truth.frames, truth.frames) } : truth;
            if (walks) opt.walk = truth.speed, o.mode = 'spot', o.from = truth.frames.length / RATE, o.to = 2 * truth.frames.length / RATE;
            const made = clipOf(pointsOf(rounds, opt), o);
            console.log(`${rest[0]}: ${truth.frames.length} frames, seen from ${opt.view ?? 60} degrees to the side, camera looking down by ${opt.tilt ?? 0}, trembling ${opt.noise || 0} m`);
            console.log(`  found: camera looks down by ${made.facts.tilt.toFixed(1)} degrees and leans ${made.facts.roll.toFixed(1)} (${made.facts.upFrom}), size ${made.facts.scale.toFixed(3)}`);
            for (const n of made.notes) console.log('  ! ' + n);
            report(compare(made.clip, truth, opt.shift));
        } else {
            if (rest.length < 2) throw new Error('node videocheck.cjs <clip.json> <name of the clip it shows>, or node videocheck.cjs --self <name of a clip>');
            report(compare(JSON.parse(fs.readFileSync(rest[0], 'utf8')), known(rest[1]), opt.shift));
        }
    } catch (e) { console.error(e.message), process.exit(1); }
}
module.exports = { readMotions, pointsOf, compare, report, known, HUMAN };
