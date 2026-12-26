// Reads motion from glTF binaries and BVH files: for every frame the place and turn of every joint in the world.
//   { names[], parents[], rest: {pos[], rot[]}, clips: [{name, rate, frames: [{pos[], rot[]}]}] }  (pos and rot per joint, world space)
const fs = require('fs'); const { V, Q } = require('./mathkit.cjs');

const world = (parents, local) => {
    const pos = [], rot = [], scale = [];
    for (let i = 0; i < parents.length; i++) {
        const l = local[i], p = parents[i];
        if (p < 0) pos.push(l.t), rot.push(l.r), scale.push(l.s);
        else pos.push(V.add(pos[p], Q.rot(rot[p], V.mul(l.t, scale[p])))), rot.push(Q.norm(Q.mul(rot[p], l.r))), scale.push(scale[p] * l.s);
    }
    return { pos, rot };
};

function readGlb(file, rate = 30) {
    const b = fs.readFileSync(file), L = b.readUInt32LE(12), j = JSON.parse(b.subarray(20, 20 + L)), bin = b.subarray(28 + L);
    const acc = i => {
        const a = j.accessors[i], v = j.bufferViews[a.bufferView], n = { SCALAR: 1, VEC3: 3, VEC4: 4 }[a.type], o = (v.byteOffset || 0) + (a.byteOffset || 0), stride = v.byteStride || n * 4, out = [];
        if (a.componentType !== 5126) throw new Error('only float accessors in animations');
        for (let k = 0; k < a.count; k++) { const e = []; for (let c = 0; c < n; c++) e.push(bin.readFloatLE(o + k * stride + c * 4)); out.push(n === 1 ? e[0] : e); }
        return out;
    };
    // Nodes in an order with parents first
    const parentOf = new Array(j.nodes.length).fill(-1); j.nodes.forEach((n, i) => (n.children || []).forEach(c => parentOf[c] = i));
    const order = [], seen = new Set(); const visit = i => { if (seen.has(i)) return; if (parentOf[i] >= 0) visit(parentOf[i]); seen.add(i), order.push(i); }; j.nodes.forEach((_, i) => visit(i));
    const at = new Map(order.map((n, i) => [n, i])), names = order.map(i => j.nodes[i].name || `node${i}`), parents = order.map(i => parentOf[i] < 0 ? -1 : at.get(parentOf[i]));
    const restLocal = order.map(i => { const n = j.nodes[i]; return { t: n.translation || [0, 0, 0], r: n.rotation || [0, 0, 0, 1], s: (n.scale || [1, 1, 1])[1] }; });
    const clips = [];
    for (const a of j.animations || []) {
        const tracks = a.channels.map(c => { const s = a.samplers[c.sampler]; return { node: at.get(c.target.node), path: c.target.path, times: acc(s.input), values: acc(s.output), cubic: s.interpolation === 'CUBICSPLINE', step: s.interpolation === 'STEP' }; }).filter(t => t.node !== undefined && t.path !== 'weights');
        let end = 0, start = Infinity; for (const t of tracks) end = Math.max(end, t.times[t.times.length - 1]), start = Math.min(start, t.times[0]);
        const count = Math.max(1, Math.round((end - start) * rate) + 1), frames = [];
        for (let f = 0; f < count; f++) {
            const time = Math.min(end, start + f / rate), local = restLocal.map(l => ({ t: l.t, r: l.r, s: l.s }));
            for (const t of tracks) {
                let k = 0; while (k + 1 < t.times.length && t.times[k + 1] <= time) k++;
                const k1 = Math.min(k + 1, t.times.length - 1), span = t.times[k1] - t.times[k], u = t.step || span <= 0 ? 0 : Math.min(1, Math.max(0, (time - t.times[k]) / span));
                const val = i => t.cubic ? t.values[i * 3 + 1] : t.values[i];
                if (t.path === 'rotation') local[t.node].r = Q.slerp(Q.norm(val(k)), Q.norm(val(k1)), u);
                else if (t.path === 'translation') local[t.node].t = V.lerp(val(k), val(k1), u);
                else if (t.path === 'scale') local[t.node].s = val(k)[1] + (val(k1)[1] - val(k)[1]) * u;
            }
            frames.push(world(parents, local));
        }
        clips.push({ name: a.name, rate, frames });
    }
    return { names, parents, rest: world(parents, restLocal), clips };
}

function readBvh(file, rate = 30, from = 0, to = Infinity) { // from, to: frames of the file
    const text = fs.readFileSync(file, 'latin1'), tok = text.split(/\s+/).filter(Boolean); let p = 0;
    const names = [], parents = [], offsets = [], channels = [], stack = [];
    while (tok[p] !== 'MOTION') {
        const w = tok[p++];
        if (w === 'ROOT' || w === 'JOINT') { names.push(tok[p++]), parents.push(stack.length ? stack[stack.length - 1] : -1), channels.push([]); }
        else if (w === 'End') { p++; names.push(names[stack[stack.length - 1]] + '_end'), parents.push(stack[stack.length - 1]), channels.push([]); }
        else if (w === '{') stack.push(names.length - 1);
        else if (w === '}') stack.pop();
        else if (w === 'OFFSET') offsets[names.length - 1] = [+tok[p++], +tok[p++], +tok[p++]];
        else if (w === 'CHANNELS') { const n = +tok[p++]; for (let i = 0; i < n; i++) channels[names.length - 1].push(tok[p++]); }
    }
    p++; if (tok[p] !== 'Frames:') throw new Error('BVH: no frame count'); const count = +tok[p + 1]; p += 2;
    if (tok[p] !== 'Frame' || tok[p + 1] !== 'Time:') throw new Error('BVH: no frame time'); const dt = +tok[p + 2]; p += 3;
    const per = channels.reduce((n, c) => n + c.length, 0), step = Math.max(1, Math.round(1 / (dt * rate))), frames = [];
    const local = f => {
        let q = p + f * per; const out = [];
        for (let i = 0; i < names.length; i++) {
            const t = [...offsets[i]]; let r = [0, 0, 0, 1];
            for (const c of channels[i]) { const v = +tok[q++]; if (c === 'Xposition') t[0] = v; else if (c === 'Yposition') t[1] = v; else if (c === 'Zposition') t[2] = v; else r = Q.mul(r, Q.axis(c[0] === 'X' ? [1, 0, 0] : c[0] === 'Y' ? [0, 1, 0] : [0, 0, 1], v * Math.PI / 180)); }
            out.push({ t, r, s: 1 });
        }
        return out;
    };
    for (let f = Math.max(0, from); f < Math.min(count, to); f += step) frames.push(world(parents, local(f)));
    return { names, parents, rest: world(parents, offsets.map(o => ({ t: o, r: [0, 0, 0, 1], s: 1 }))), clips: [{ name: require('path').basename(file, '.bvh'), rate: 1 / (dt * step), frames }] };
}
module.exports = { readGlb, readBvh };
