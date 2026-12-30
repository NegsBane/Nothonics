// lag.cjs: hares. A spec of rows in thousandths of the sheet (see canine.cjs)
module.exports = (kind, mid, q, only) => {
    const C = require('./canine.cjs'), H = C(mid), { S, L, B, pair, paw } = H, leaf = C.leaf(H), fp = paw(q.fp), hp = paw(q.hp);
    const skin = [L(q.trunk, { blend: 45 }), ...q.chest.map(b => B(...b, { blend: 45 })), L(q.neck, { blend: 40 }), L(q.tail, { blend: 14 }), L(q.fore, pair(26)), L(q.hind, pair(26)), ...fp.skin, ...hp.skin,
        ...q.head.map((b, i) => B(...b, { blend: i < 2 ? 32 : 20 })), ...(q.chin ? [L(q.chin, { blend: 12 })] : []), ...q.cheek.map(([u, v, x, d]) => B(u, v, x, d, pair(20))), S.cut(B(q.eye[0], q.eye[1], q.eye[2] + 14, [36, q.eye[3] * 2.15, q.eye[3] * 1.95], { pair: true }), { blend: 6 }), leaf(q.ear), S.floor()];
    const [nu, nv] = q.nose, nose = [L([[nu - 14, nv + 6, 0, 40, 20, 26], [nu - 3, nv, 0, 32, 14, 24]], { blend: 5 }), S.cut(L([[nu + 6, nv - 2, 14, 16, 16, 8], [nu - 8, nv + 5, 24, 10, 14, 7]], { pair: true }), { blend: 3 })];
    const parts = { skin: { shapes: skin, detail: 4.6, triangles: 40000 }, claws: { shapes: [...fp.claws, ...hp.claws], detail: 1.7, triangles: 500 }, nose: { shapes: nose, detail: 2, triangles: 200 } };
    if (q.antlers) parts.antlers = { shapes: q.antlers.map(r => L(r, pair(8))), detail: 2.6, triangles: 800 };
    S.build(H.out(kind), parts, { mouths: [{ line: q.lip.map(([u, v]) => [mid - u, v]), thick: 2.6 }], only });
};
