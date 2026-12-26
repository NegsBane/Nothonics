// Puts motion of any human skeleton onto the people of the engine (Characters/Humanoid.h: 17 joints, facing -z, left at -x,
// arms down at rest). Every joint turns as its partner turns away from the rest pose, measured in the world, so that joints
// which the engine does not have (more of the spine, collar bones) are taken along by the ones it has. Then the legs are
// solved again for the feet to be exactly where the source has them: nothing floats or slides because legs differ in length.
const { V, Q } = require('./mathkit.cjs');

const NAMES = ['hips', 'spine', 'chest', 'neck', 'head', 'shoulder.l', 'elbow.l', 'wrist.l', 'shoulder.r', 'elbow.r', 'wrist.r', 'thigh.l', 'knee.l', 'ankle.l', 'thigh.r', 'knee.r', 'ankle.r'];
const PARENTS = [-1, 0, 1, 2, 3, 2, 5, 6, 2, 8, 9, 0, 11, 12, 0, 14, 15];
const AT = [[0, .96, 0], [0, 1.08, .005], [0, 1.26, .01], [0, 1.49, .015], [0, 1.58, .005], [-.185, 1.425, .01], [-.185, 1.14, .01], [-.185, .885, .01], [.185, 1.425, .01], [.185, 1.14, .01], [.185, .885, .01],
    [-.095, .92, 0], [-.095, .5, 0], [-.095, .085, 0], [.095, .92, 0], [.095, .5, 0], [.095, .085, 0]];
const OFFSET = AT.map((p, i) => PARENTS[i] < 0 ? p : V.sub(p, AT[PARENTS[i]]));
const J = Object.fromEntries(NAMES.map((n, i) => [n, i]));
const ANKLE = 0.085, THIGH = 0.42, SHIN = 0.415, DOWN = [0, -1, 0];

// Skeletons that are known: which of their joints stands for each of ours. `turn` takes their world to ours (they face +z).
const RIGS = {
    rigify: { root: 'root', hips: 'DEF-hips', spine: ['DEF-spine.001', 'DEF-spine.002'], chest: 'DEF-spine.003', neck: 'DEF-neck', head: 'DEF-head',
        shoulder: 'DEF-upper_arm', elbow: 'DEF-forearm', wrist: 'DEF-hand', thigh: 'DEF-thigh', knee: 'DEF-shin', ankle: 'DEF-foot', toe: 'DEF-toe', side: s => (s ? '.R' : '.L'), turn: Math.PI, unit: 1 },
    unreal: { root: 'root', hips: 'pelvis', spine: ['spine_01', 'spine_02'], chest: 'spine_03', neck: 'neck_01', head: 'Head',
        shoulder: 'upperarm', elbow: 'lowerarm', wrist: 'hand', thigh: 'thigh', knee: 'calf', ankle: 'foot', toe: 'ball', side: s => (s ? '_r' : '_l'), turn: Math.PI, unit: 1 },
    cmu: { hips: 'Hips', spine: ['LowerBack', 'Spine'], chest: 'Spine1', neck: 'Neck', head: 'Head', shoulder: 'Arm', elbow: 'ForeArm', wrist: 'Hand', thigh: 'UpLeg', knee: 'Leg', ankle: 'Foot', toe: 'ToeBase',
        side: s => (s ? 'Right' : 'Left'), prefix: true, turn: Math.PI, unit: 0.056444 },
    xsens: { hips: 'Hips', spine: ['Chest', 'Chest2'], chest: 'Chest4', neck: 'Neck', head: 'Head', shoulder: 'Shoulder', elbow: 'Elbow', wrist: 'Wrist', thigh: 'Hip', knee: 'Knee', ankle: 'Ankle', toe: 'Toe',
        side: s => (s ? 'Right' : 'Left'), prefix: true, turn: Math.PI, unit: 0.01 },
    // Motion that is on our own joints already, with toes ('toe.l', 'toe.r'): what videosolve.cjs makes from a video
    ours: { hips: 'hips', spine: ['spine', 'spine'], chest: 'chest', neck: 'neck', head: 'head', shoulder: 'shoulder', elbow: 'elbow', wrist: 'wrist', thigh: 'thigh', knee: 'knee', ankle: 'ankle', toe: 'toe',
        side: s => (s ? '.r' : '.l'), turn: 0, unit: 1 }
};

function fk(hips, local) { // world places and turns of our joints
    const pos = [], rot = [];
    for (let i = 0; i < 17; i++) {
        const p = PARENTS[i];
        if (p < 0) pos.push(hips), rot.push(local[i]); else pos.push(V.add(pos[p], Q.rot(rot[p], OFFSET[i]))), rot.push(Q.norm(Q.mul(rot[p], local[i])));
    }
    return { pos, rot };
}

// source: from readers.cjs. Returns one clip per source clip: frames of { hips, q[17] (local), ankle[2] (world), rootPos, rootYaw }, all in our world.
function retarget(source, rigName, options = {}) {
    const rig = RIGS[rigName], F = Q.axis([0, 1, 0], rig.turn), find = n => { const i = source.names.indexOf(n); if (i < 0) throw new Error(`${rigName}: no joint ${n}`); return i; };
    const sided = (part, s) => find(rig.prefix ? rig.side(s) + rig[part] : rig[part] + rig.side(s));
    const toOurs = p => V.mul(Q.rot(F, p), rig.unit), turned = r => Q.norm(Q.mul(Q.mul(F, r), Q.inv(F)));
    const S = { hips: find(rig.hips), spine: rig.spine.map(find), chest: find(rig.chest), neck: find(rig.neck), head: find(rig.head), root: rig.root ? find(rig.root) : -1 };
    for (const part of ['shoulder', 'elbow', 'wrist', 'thigh', 'knee', 'ankle', 'toe']) S[part] = [sided(part, 0), sided(part, 1)];
    const restPos = source.rest.pos.map(toOurs), restRot = source.rest.rot.map(turned);
    // How long their legs are, and how high their ankles stand
    const leg = s => V.len(V.sub(restPos[S.knee[s]], restPos[S.thigh[s]])) + V.len(V.sub(restPos[S.ankle[s]], restPos[S.knee[s]]));
    // Their ground: below the feet of the rest pose, and in a recording where the floor of the room was (options.floor)
    const restFloor = Math.min(restPos[S.toe[0]][1], restPos[S.toe[1]][1], restPos[S.ankle[0]][1]), floor = options.floor ?? restFloor;
    const scale = (THIGH + SHIN) / (0.5 * (leg(0) + leg(1))), ankleRest = 0.5 * (restPos[S.ankle[0]][1] + restPos[S.ankle[1]][1]) - restFloor, lift = ANKLE - ankleRest * scale;
    // The rest pose of theirs with arms and legs hanging straight down, as ours do: what each joint has turned by since then
    const straight = (from, to) => Q.fromTo(V.sub(restPos[to], restPos[from]), DOWN);
    const base = new Array(17).fill(null).map(() => ({ s: -1, fix: [0, 0, 0, 1] }));
    base[J.hips].s = S.hips, base[J.chest].s = S.chest, base[J.neck].s = S.neck, base[J.head].s = S.head, base[J.spine].s = S.spine[0], base[J.spine].s2 = S.spine[S.spine.length - 1];
    for (let s = 0; s < 2; s++) {
        const o = s ? 3 : 0, upper = straight(S.shoulder[s], S.elbow[s]), fore = straight(S.elbow[s], S.wrist[s]);
        base[J['shoulder.l'] + o] = { s: S.shoulder[s], fix: upper }, base[J['elbow.l'] + o] = { s: S.elbow[s], fix: fore }, base[J['wrist.l'] + o] = { s: S.wrist[s], fix: fore };
        base[J['thigh.l'] + o] = { s: S.thigh[s], fix: straight(S.thigh[s], S.knee[s]) }, base[J['knee.l'] + o] = { s: S.knee[s], fix: straight(S.knee[s], S.ankle[s]) }, base[J['ankle.l'] + o] = { s: S.ankle[s], fix: [0, 0, 0, 1] };
    }
    const undo = base.map(b => Q.mul(Q.inv(restRot[b.s]), Q.inv(b.fix))), undo2 = base[J.spine].s2 >= 0 ? Q.inv(restRot[base[J.spine].s2]) : null;
    const out = [];
    for (const clip of source.clips) {
        const frames = [];
        for (const f of clip.frames) {
            const rot = i => turned(f.rot[i]), pos = i => toOurs(f.pos[i]);
            const W = base.map((b, i) => Q.norm(Q.mul(rot(b.s), undo[i])));
            if (undo2) W[J.spine] = Q.slerp(W[J.spine], Q.norm(Q.mul(rot(base[J.spine].s2), undo2)), 0.5);
            // The hips go where the tops of their legs are, scaled to our size
            const mid = V.mul(V.add(pos(S.thigh[0]), pos(S.thigh[1])), 0.5), grounded = p => [p[0] * scale, (p[1] - floor) * scale + lift, p[2] * scale];
            const hips = V.sub(grounded(mid), Q.rot(W[J.hips], [0, -0.04, 0])), ankles = [];
            for (let s = 0; s < 2; s++) { // each leg again, for the ankle to be where theirs is
                const o = s ? 3 : 0, top = V.add(hips, Q.rot(W[J.hips], OFFSET[J['thigh.l'] + o]));
                let goal = grounded(pos(S.ankle[s])), way = V.sub(goal, top), far = V.len(way); const most = (THIGH + SHIN) * 0.999;
                if (far > most) goal = V.add(top, V.mul(way, most / far)), way = V.sub(goal, top), far = most;
                const along = V.mul(way, 1 / far), a = (THIGH * THIGH - SHIN * SHIN + far * far) / (2 * far), h = Math.sqrt(Math.max(0, THIGH * THIGH - a * a));
                const kneeNow = V.add(top, Q.rot(W[J['thigh.l'] + o], [0, -THIGH, 0])); let bend = V.sub(V.sub(kneeNow, top), V.mul(along, V.dot(V.sub(kneeNow, top), along)));
                if (V.len(bend) < 1e-4) bend = Q.rot(W[J.hips], [0, 0, -1]); // straight: knees bend forward
                const knee = V.add(V.add(top, V.mul(along, a)), V.mul(V.norm(bend), h));
                W[J['thigh.l'] + o] = Q.norm(Q.mul(Q.fromTo(Q.rot(W[J['thigh.l'] + o], DOWN), V.sub(knee, top)), W[J['thigh.l'] + o]));
                W[J['knee.l'] + o] = Q.norm(Q.mul(Q.fromTo(Q.rot(W[J['knee.l'] + o], DOWN), V.sub(goal, knee)), W[J['knee.l'] + o]));
                ankles.push(goal);
            }
            const q = W.map((w, i) => PARENTS[i] < 0 ? w : Q.norm(Q.mul(Q.inv(W[PARENTS[i]]), w)));
            const rootPos = S.root >= 0 ? V.mul(pos(S.root), scale) : [0, 0, 0], rootYaw = S.root >= 0 ? Q.yaw(Q.mul(rot(S.root), Q.inv(restRot[S.root]))) : 0;
            frames.push({ hips, q, world: W, ankle: ankles, rootPos: [rootPos[0], 0, rootPos[2]], rootYaw, toe: [0, 1].map(s => grounded(pos(S.toe[s]))) });
        }
        out.push({ name: clip.name, rate: clip.rate, frames, toeRest: (0.5 * (restPos[S.toe[0]][1] + restPos[S.toe[1]][1]) - restFloor) * scale + lift });
    }
    return out;
}
module.exports = { retarget, fk, NAMES, PARENTS, OFFSET, J, ANKLE };
