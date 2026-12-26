// Makes Assets/Motions/Human.motions from the sources that fetch.cjs has brought: node convert.cjs [folder of the sources]
// The file holds every clip at 30 frames a second, for the 17 joints of the engine's people (Characters/Motions.h reads it).
// Sources and their licenses: README.md beside this file.
const fs = require('fs'), path = require('path'); const { V, Q } = require('./mathkit.cjs'); const { readGlb, readBvh } = require('./readers.cjs'); const { retarget, fk, J, ANKLE } = require('./retarget.cjs');
const SRC = process.argv[2] || path.join(__dirname, 'Sources'), OUT = path.join(__dirname, '../Assets/Motions/Human.motions'), RATE = 30;
const yawQ = a => Q.axis([0, 1, 0], a);

// One clip as it is stored: frames of { hips, q, root: [dx, dz, dyaw], contacts }, relative to the character's place on the ground
function finish(clip, o = {}) {
    let frames = clip.frames.map(f => ({ ...f }));
    const loops = o.loops ?? /_Loop$/.test(clip.name);
    if (loops && frames.length > 2) { // the last frame of a loop is its first again
        const a = frames[0], b = frames[frames.length - 1]; let off = 0; for (let i = 0; i < 17; i++) off = Math.max(off, Q.angle(a.q[i], b.q[i]));
        if (off < 0.08) frames.pop();
    }
    // The lowest of heel and toes carries the foot: where that is, and whether it is on the ground
    const toeRest = clip.toeRest ?? 0;
    const sole = f => [0, 1].map(s => { const heel = f.ankle[s][1] - ANKLE, toe = f.toe[s][1] - toeRest; return { p: toe < heel ? f.toe[s] : f.ankle[s], high: Math.min(heel, toe) }; });
    const feet = f => sole(f).map(x => x.p);
    const stands = f => f.stands ?? sole(f).map(x => x.high < (o.touch ?? 0.03)); // recordings know it from how the feet move over the floor
    // How fast a body would go whose feet do this on the spot: against the way the standing feet move
    let speed = [0, 0], moves = false;
    for (const f of frames) moves = moves || Math.hypot(f.rootPos[0], f.rootPos[2]) > 0.05 || Math.abs(f.rootYaw) > 0.05;
    if (o.speed) speed = o.speed;
    else if (loops && !moves) {
        const xs = [], zs = [], mid = a => { a.sort((p, q) => p - q); return a.length ? a[a.length >> 1] : 0; };
        for (let i = 0; i < frames.length; i++) {
            const a = frames[i], b = frames[(i + 1) % frames.length], sa = sole(a), sb = sole(b);
            // the same point of the foot in both frames
            for (let s = 0; s < 2; s++) if (sa[s].high < 0.03 && sb[s].high < 0.03) { const heel = sa[s].p === a.ankle[s], pa = heel ? a.ankle[s] : a.toe[s], pb = heel ? b.ankle[s] : b.toe[s]; xs.push(-(pb[0] - pa[0]) * RATE), zs.push(-(pb[2] - pa[2]) * RATE); }
        }
        speed = [mid(xs), mid(zs)];
        if (Math.hypot(speed[0], speed[1]) < 0.25) speed = [0, 0];
    }
    if (loops && !moves && !o.cut && Math.hypot(speed[0], speed[1]) > 0) { // every walk begins as the left foot comes down
        let first = -1; for (let i = 0; i < frames.length && first < 0; i++) if (stands(frames[i])[0] && !stands(frames[(i + frames.length - 1) % frames.length])[0]) first = i;
        if (first > 0) frames = frames.slice(first).concat(frames.slice(0, first));
    }
    const out = [];
    for (let i = 0; i < frames.length; i++) {
        const f = frames[i], p = frames[Math.max(0, i - 1)], back = yawQ(-f.rootYaw), s = stands(f);
        const d = Q.rot(yawQ(-p.rootYaw), V.sub(f.rootPos, p.rootPos));
        const q = f.q.slice(); q[0] = Q.norm(Q.mul(back, q[0]));
        // Bits 0 and 1: the left and the right foot stand flat, and can be held there. Bits 2 and 3: they touch the ground at all
        const t = f.touches ?? s;
        out.push({ hips: Q.rot(back, V.sub(f.hips, f.rootPos)), q, root: [d[0], d[2], f.rootYaw - p.rootYaw], contacts: (s[0] ? 1 : 0) | (s[1] ? 2 : 0) | (t[0] ? 4 : 0) | (t[1] ? 8 : 0) });
    }
    return { name: o.name || clip.name, loops, moves, speed, frames: out };
}
// video.cjs borrows the making of a clip and the writing of the file, and makes nothing from the sources
module.exports = { finish, write, RATE };
if (require.main !== module) return;

const clips = [], seen = new Set(), add = c => { if (seen.has(c.name)) throw new Error('two clips are called ' + c.name); seen.add(c.name), clips.push(c); };
const glb = (file, rig, skip = /^A_TPose$/) => { for (const c of retarget(readGlb(path.join(SRC, file), RATE), rig)) if (!skip.test(c.name)) add(finish(c)); };
glb('universal_animation_librarystandard/Animation Library[Standard]/Godot/AnimationLibrary_Godot_Standard.glb', 'rigify');
glb('universal_animation_library_2standard/Universal Animation Library 2 [Standard]/Unreal-Godot/UAL2_Standard.glb', 'unreal');
if (fs.existsSync(path.join(__dirname, 'walks.cjs'))) for (const c of require('./walks.cjs')(SRC, { retarget, readBvh, finish, fk, J, RATE })) add(c);

// Clips that video.cjs has made from videos of people, each in a file of its own
const VIDEO = path.join(__dirname, 'Video');
if (fs.existsSync(VIDEO)) for (const f of fs.readdirSync(VIDEO).filter(f => f.endsWith('.json')).sort()) add(JSON.parse(fs.readFileSync(path.join(VIDEO, f), 'utf8')));
write(clips, OUT, path.join(__dirname, 'clips.txt'));

// The file, and the list of what is in it
function write(clips, OUT, listed) {
    clips.sort((a, b) => (a.name < b.name ? -1 : 1));
    const total = clips.reduce((n, c) => n + c.frames.length, 0), HEAD = 24, CLIP = 64, FRAME = 12 + 17 * 8 + 12 + 4, buf = Buffer.alloc(HEAD + clips.length * CLIP + total * FRAME);
    buf.write('NTMO', 0, 'latin1'), buf.writeUInt32LE(1, 4), buf.writeUInt32LE(17, 8), buf.writeUInt32LE(clips.length, 12), buf.writeFloatLE(RATE, 16), buf.writeUInt32LE(total, 20);
    let at = HEAD, first = 0, o = HEAD + clips.length * CLIP;
    for (const c of clips) {
        if (c.name.length > 39) throw new Error('name too long: ' + c.name);
        buf.write(c.name, at, 'latin1'), buf.writeUInt32LE(first, at + 40), buf.writeUInt32LE(c.frames.length, at + 44), buf.writeUInt32LE((c.loops ? 1 : 0) | (c.moves ? 2 : 0), at + 48), buf.writeFloatLE(c.speed[0], at + 52), buf.writeFloatLE(c.speed[1], at + 56);
        at += CLIP, first += c.frames.length;
        let last = null;
        for (const f of c.frames) {
            for (let k = 0; k < 3; k++) buf.writeFloatLE(f.hips[k], o + k * 4);
            for (let j = 0; j < 17; j++) { let q = f.q[j]; if (last && V.dot(q, last[j]) + q[3] * last[j][3] < 0) q = q.map(x => -x), f.q[j] = q; for (let k = 0; k < 4; k++) buf.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(q[k] * 32767))), o + 12 + j * 8 + k * 2); }
            for (let k = 0; k < 3; k++) buf.writeFloatLE(f.root[k], o + 148 + k * 4);
            buf.writeUInt8(f.contacts, o + 160), o += FRAME, last = f.q;
        }
    }
    fs.mkdirSync(path.dirname(OUT), { recursive: true }), fs.writeFileSync(OUT, buf);
    const list = clips.map(c => `${c.name.padEnd(28)} ${String(c.frames.length).padStart(4)} frames ${(c.frames.length / RATE).toFixed(2).padStart(6)} s ${c.loops ? 'loop' : '    '} ${c.moves ? 'moves' : '     '} ${Math.hypot(...c.speed) > 0 ? `${c.speed[0].toFixed(2)}, ${c.speed[1].toFixed(2)} m/s` : ''}`);
    if (listed) fs.writeFileSync(listed, list.join('\n') + '\n');
    console.log(`${clips.length} clips, ${total} frames, ${(buf.length / 1e6).toFixed(2)} MB`);
}
