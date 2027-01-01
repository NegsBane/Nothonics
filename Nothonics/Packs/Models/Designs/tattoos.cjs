// Designs that are pictures of something
const { add, sub, mul, len, polar, RAD, line, poly, curve, oval, arc, star, shape, join, put, both, round, points, brush, leaf, spiral, Design } = require('./draw.cjs');
const D = module.exports = {};

{ // A rose, half open, on a stem with two leaves
    const d = D.rose = new Design();
    d.line(curve([[2, 14], [5, 28], [0, 40], [-5, 49]]), 2.6); d.line(line([4.5, 25], [10, 22]), 1.8); d.line(line([1, 38], [-5, 35]), 1.8);
    for (const [x, y, l, r] of [[3, 33, 27, -28], [1, 37, 26, 205]]) { d.solid(leaf(x, y, l, r, .34), 1.6, 1); d.line(put(line([0, 0], [l * .82, 0]), { r, x, y }), 1.1); for (let i = 1; i < 5; i++) d.line(put(join(line([l * i * .17, 0], [l * i * .17 + 4, -4.6]), line([l * i * .17, 0], [l * i * .17 + 4, 4.2])), { r, x, y }), .8); }
    const petal = p => curve(p, true);
    d.solid(petal([[-6, 14], [-24, 12], [-33, -3], [-29, -19], [-15, -20], [-8, -4]]), 1.7, 1); d.solid(petal([[8, 14], [25, 11], [33, -5], [28, -20], [14, -20], [8, -4]]), 1.7, 1);
    d.solid(petal([[-20, -14], [-22, -30], [-7, -43], [10, -43], [23, -31], [21, -14], [0, -6]]), 1.7);
    d.solid(petal([[-16, -8], [-15, -26], [-2, -35], [13, -29], [16, -12], [6, 0]]), 1.6, 1); d.solid(petal([[-11, -10], [-9, -24], [2, -29], [10, -21], [9, -10], [0, -4]]), 1.5);
    d.line(curve(spiral(0, -17, 7.5, 1.7, 200)), 1.4);
    d.solid(petal([[-27, -9], [-19, -3], [-2, -8], [2, 4], [0, 16], [-15, 16], [-26, 5]]), 1.7); d.solid(petal([[27, -10], [18, -4], [3, -3], [-3, 6], [2, 17], [16, 16], [27, 5]]), 1.7, 1);
    d.line(curve([[21, -4], [11, 1], [6, 9]]), 1.1); d.line(curve([[-21, -3], [-11, 1], [-5, 9]]), 1.1);
    d.all(both(brush([[2, 15], [8, 20], [15, 20]], [3.2, 2, 0])));
}
{ // Two thorny vines around the limb
    const d = D.thorns = new Design(), wave = (k, x) => k * 9 * Math.sin(x * Math.PI / 25);
    for (const k of [1, -1]) {
        const p = Array.from({ length: 17 }, (_, i) => [-50 + i * 6.25, wave(k, -50 + i * 6.25)]);
        if (k < 0) d.clear(curve(p), 7.5); d.line(curve(p), 3.2);
        for (let i = 0; i < 8; i++) { const x = -46.9 + i * 12.5, y = wave(k, x), up = (i % 2 ? 1 : -1) * k; d.all(poly([x - 2.6, y], [x + 1.5, y + up * 8.5], [x + 2.4, y])); }
    }
    for (const [x, r] of [[-37.5, -60], [12.5, -60], [-12.5, 120], [37.5, 120]]) { const y = x == -37.5 || x == 12.5 ? -11 : 11; d.solid(leaf(x, y, 13, r, .4), 1.2, 1); d.line(put(line([0, 0], [10, 0]), { r, x, y }), .9); }
}
{ // An anchor with a rope around it
    const d = D.anchor = new Design();
    d.line(oval(0, -39, 6.5), 3.4); d.all(poly([-3, -33], [3, -33], [4, 34], [-4, 34])); d.all(poly([-19, -25], [19, -25], [19, -19], [-19, -19])); d.all(join(oval(-20, -22, 4.2), oval(20, -22, 4.2)));
    d.all(brush([[-33, 13], [-24, 33], [0, 42], [24, 33], [33, 13]], [3, 7, 10, 7, 3], 16)); d.all(both(poly([32, 3], [41, 20], [24, 18]))); d.all(poly([-5, 38], [0, 49], [5, 38]));
    const rope = [[-9, -39], [-17, -30], [-4, -12], [12, 2], [2, 16], [-15, 24], [-13, 36], [6, 40], [24, 45]];
    d.clear(curve(rope), 7.5); d.line(curve(rope), 5, 2); const p = points(rope, 27); for (let i = 1; i < 26; i++) { const t = sub(p[i + 1], p[i - 1]), l = len(t), n = [-t[1] / l, t[0] / l]; d.line(line(add(p[i], add(mul(n, 2.5), mul(t, -.18))), add(p[i], add(mul(n, -2.5), mul(t, .18)))), 1); }
    for (const s of [1, -1]) d.line(curve(points(rope, 24).map((q, i, a) => { const t = sub(a[Math.min(i + 1, 23)], a[Math.max(i - 1, 0)]), l = len(t); return add(q, [-t[1] / l * 2.6 * s, t[0] / l * 2.6 * s]); })), 1.1);
}
{ // A skull from the front
    const d = D.skull = new Design(), head = curve([[0, -45], [21, -41], [34, -25], [35, -7], [29, 6], [26, 16], [17, 19], [16, 33], [0, 36], [-16, 33], [-17, 19], [-26, 16], [-29, 6], [-35, -7], [-34, -25], [-21, -41]], true, .9);
    d.solid(head, 2.2); d.all(both(curve([[7, -3], [12, -11], [23, -11], [27, -2], [22, 8], [11, 8]], true))); d.all(both(brush([[1.2, 6], [4.5, 13], [2.5, 16]], [2, 5, 1.5])));
    d.all(both(brush([[30, -27], [32, -12], [27, 2]], [0, 4, 0])), 2); d.all(both(brush([[8, -38], [19, -35], [27, -26]], [0, 3.4, 0])), 2); d.line(both(curve([[29, 8], [21, 11], [17, 18]])), 1.4);
    d.line(line([-15, 25.5], [15, 25.5]), 1.4); for (const x of [-12, -7.5, -2.6, 2.6, 7.5, 12]) d.line(curve([[x, 18.5], [x * 1.02, 26], [x * .98, 34]]), 1.3); d.line(curve([[0, -45], [2, -36], [-1.5, -30], [1, -24]]), 1);
    d.line(curve([[-13, 38], [-9, 47], [0, 49], [9, 47], [13, 38]]), 1.8); d.line(line([-6, 41], [-5, 47]), 1.1); d.line(line([6, 41], [5, 47]), 1.1); d.line(line([0, 40], [0, 48]), 1.1);
}
{ // A dagger, point down
    const d = D.dagger = new Design();
    d.solid(poly([-7, -13], [7, -13], [6, 30], [0, 47], [-6, 30]), 1.8); d.all(poly([0, -13], [7, -13], [6, 30], [0, 47]), 2); d.line(line([0, -10], [0, 40]), 1.2);
    d.solid(curve([[-22, -17], [-15, -20], [0, -17], [15, -20], [22, -17], [18, -12], [0, -11], [-18, -12]], true), 1.8, 1); d.all(join(oval(-23, -16, 3.4), oval(23, -16, 3.4)));
    d.solid(poly([-4.5, -18], [4.5, -18], [3.8, -38], [-3.8, -38]), 1.8); for (let i = 0; i < 5; i++) d.line(line([-4.3, -20 - i * 3.8], [4.3, -22.5 - i * 3.8]), 1.3); d.solid(oval(0, -42.5, 5.2), 1.8, 1); d.all(oval(0, -42.5, 2));
}
{ // A heart with a ribbon
    const d = D.heart = new Design(), heart = [{ from: [0, 36], to: [[[-10, 24], [-39, 8], [-39, -15]], [[-39, -33], [-12, -39], [0, -17]], [[12, -39], [39, -33], [39, -15]], [[39, 8], [10, 24], [0, 36]]], closed: true }];
    d.solid(heart, 2.4, 1); d.clear(brush([[-29, -11], [-26, -23], [-15, -26]], [1, 5, 1])); d.all(brush([[34, -14], [30, 3], [12, 22]], [0, 6, 0]));
    const band = [{ from: [-44, 2], to: [[[-25, -8], [22, 12], [44, 2]], [[44, 15]], [[22, 25], [-25, 5], [-44, 15]]], closed: true }]; d.solid(poly([-44, 4], [-49, -4], [-49, 10], [-44, 15]), 1.5, 1); d.solid(poly([44, 4], [49, 12], [49, 25], [44, 15]), 1.5, 1); d.solid(band, 1.9);
    for (let i = 0; i < 9; i++) d.line(line([-31 + i * 7.6, 5.4 + 1.4 * Math.sin(i * .8 - 1)], [-27.5 + i * 7.6, 9.8 + 1.4 * Math.sin(i * .8 - 1)]), 1.3);
}
{ // A swallow that dives
    const d = D.swallow = new Design();
    d.all(brush([[1, 7], [-11, 17], [-22, 31], [-28, 49]], [13, 14, 9, 0])); d.all(brush([[7, 0], [20, -9], [35, -18], [49, -21]], [13, 14, 9, 0]));
    for (let i = 0; i < 5; i++) { d.clear(line([-7 - i * 4.4, 12 + i * 6], [-16 - i * 3, 14 + i * 6.4]), 1.1); d.clear(line([13 + i * 6.4, -5 - i * 3.4], [14 + i * 6.6, -14 - i * 2.2]), 1.1); }
    d.all(join(brush([[-3, -3], [-17, -20], [-23, -48]], [9, 5, 0]), brush([[-5, -1], [-23, -15], [-48, -22]], [9, 5, 0])));
    d.solid(curve([[27, 27], [20, 25], [11, 14], [1, 2], [-7, -7], [-8, 1], [2, 17], [14, 28], [24, 31]], true), 1.7); d.all(curve([[27, 27], [20, 25], [11, 13], [0, 0], [-7, -7], [0, 5], [10, 17], [19, 26]], true)); d.all(poly([26, 26], [37, 33], [24, 31.5])); d.clear(oval(21.5, 26, 1.3));
}
{ // A snake in three bends
    const d = D.snake = new Design(), way = [[17, -30], [2, -36], [-17, -29], [-15, -13], [6, -7], [20, 4], [14, 18], [-7, 22], [-22, 29], [-15, 41], [6, 42], [22, 36], [31, 28]], w = [8, 9.5, 10, 10, 9, 7, 4, 0];
    d.solid(brush(way, w, 34), 1.8); const p = points(way, 46);
    for (let i = 3; i < 43; i++) { const t = sub(p[i + 1], p[i - 1]), l = len(t), n = [-t[1] / l, t[0] / l], g = w[Math.min(w.length - 1, Math.floor(i / 45 * 7))] * .5 * (1 - Math.max(0, i - 36) / 11); d.all(poly(add(p[i], mul(n, g * .75)), add(p[i], mul(t, .36)), add(p[i], mul(n, -g * .75)), add(p[i], mul(t, -.36))), i % 2 ? 1 : 2); }
    d.solid(curve([[13, -31], [19, -37], [29, -36], [36, -30], [34, -25], [25, -23], [16, -25]], true), 1.8); d.all(oval(27, -31.5, 1.7)); d.line(join(line([35, -27], [42, -25], [47, -28]), line([42, -25], [46, -21])), 1.3); d.line(curve([[34, -28], [27, -26.5], [21, -28]]), 1);
}
{ // The head of a wolf, in facets
    const d = D.wolf = new Design(), h = [[0, -24], [10, -27], [23, -47], [30, -24], [37, -6], [29, 6], [31, 17], [19, 20], [11, 36], [5, 45], [0, 46]], all = poly(...h, ...h.slice(1, -1).reverse().map(([x, y]) => [-x, y]));
    d.solid(all, 2); d.all(both(poly([13, -27], [22, -40], [26, -23])), 1); d.all(both(poly([30, -22], [37, -6], [29, 6], [21, -4])), 2); d.all(both(poly([29, 6], [31, 17], [19, 20], [14, 10])), 1); d.all(both(poly([0, -24], [10, -27], [14, -14], [5, -4], [0, -8])), 2);
    d.all(both(poly([8, 1], [20, -6], [23, -2], [14, 4]))); d.clear(both(oval(16, -1.2, 1.4))); d.all(both(poly([4, 6], [9, 12], [8, 26], [3, 24])), 2); d.all(poly([-7, 26], [7, 26], [3, 33], [0, 35], [-3, 33])); d.line(join(line([0, 35], [0, 40]), both(curve([[0, 40], [5, 41], [10, 36]]))), 1.6);
    d.line(both(line([10, -27], [14, -14], [23, -2])), 1.1); d.line(both(line([14, 10], [8, 1])), 1.1); d.line(both(line([14, 10], [11, 36])), 1.1);
}
{ // A raven on a branch
    const d = D.raven = new Design();
    d.all(brush([[-24, -28], [-11, -31], [4, -14], [15, 9], [22, 30]], [5, 16, 25, 21, 3], 18)); d.all(oval(-15, -28, 9.5, 8.5)); d.all(poly([-22, -33], [-41, -26], [-23, -23])); d.all(join(brush([[13, 8], [24, 27], [31, 47]], [13, 8, 1]), brush([[10, 12], [18, 30], [22, 46]], [10, 6, 1])));
    d.clear(line([-39, -26.4], [-24, -27]), .9); d.clear(oval(-18, -30, 1.7)); for (let i = 0; i < 4; i++) d.clear(brush([[-2 + i * 1.5, -16 + i * 5], [9 + i * 2.4, -2 + i * 6.5], [15 + i * 2, 13 + i * 6]], [0, 1.5, 0])); for (let i = 0; i < 3; i++) d.clear(brush([[-9 + i * 5, -17 + i * 2], [-8 + i * 5, -10 + i * 3], [-5 + i * 5, -5 + i * 3]], [0, 1.2, 0]));
    d.line(join(line([-1, 20], [-3, 32]), line([6, 22], [5, 33])), 2); d.all(brush([[-47, 36], [-20, 33], [6, 36], [30, 31], [48, 34]], [1, 5, 4, 4, 1])); d.line(join(line([-29, 34], [-38, 25]), line([20, 33], [40, 42])), 2); d.solid(leaf(-38, 25, 10, -120, .35), 1, 1); d.solid(leaf(40, 42, 9, 30, .35), 1, 1);
}
{ // A dragon that winds upwards
    const d = D.dragon = new Design(), way = [[8, -29], [-3, -19], [-12, -6], [-4, 7], [12, 13], [15, 26], [1, 34], [-17, 32], [-29, 40], [-42, 37]];
    const wing = p => { d.solid(join([{ from: p[0], to: [[p[1]], [add(p[1], [-3, 9]), add(p[2], [6, -5]), p[2]], [add(p[2], [7, -1]), add(p[3], [3, -6]), p[3]], [add(p[3], [6, 0]), add(p[4], [2, -5]), p[4]], [p[0]]], closed: true }]), 1.7, 1); for (const k of [2, 3]) d.line(line(p[1], p[k]), 1.2); d.line(line(p[0], p[1]), 2.4); };
    wing([[-6, -8], [-30, -42], [-46, -14], [-34, -2], [-20, 4]]); wing([[-2, -4], [32, -46], [47, -8], [33, 2], [17, 6]]);
    d.solid(brush(way, [8, 11, 14, 13, 10, 7, 4, 0], 26), 1.7); d.all(brush(way.map(([x, y]) => [x + 1.6, y + 1.5]), [0, 3, 5, 4, 3, 2, 1, 0], 22), 2);
    const p = points(way, 24); for (let i = 3; i < 21; i++) { const t = sub(p[i + 1], p[i - 1]), l = len(t), n = [t[1] / l, -t[0] / l], w = 6.4 - i * .22; d.all(poly(add(p[i], add(mul(n, w), mul(t, -.22))), add(p[i], mul(n, w + 3.6)), add(p[i], add(mul(n, w), mul(t, .22))))); }
    d.solid(curve([[3, -25], [5, -34], [14, -38], [24, -33], [32, -29], [30, -24], [20, -23], [12, -21]], true), 1.7); d.all(join(brush([[9, -36], [2, -42], [-5, -44]], [4, 2.5, 0]), brush([[13, -37], [9, -44], [3, -48]], [3.5, 2, 0]))); d.all(poly([15, -32], [21, -31], [17, -29])); d.line(curve([[30, -26], [23, -27], [17, -26]]), 1.1); d.all(poly([-42, 37], [-49, 31], [-47, 38], [-49, 45]));
    d.line(brush([[-9, 8], [-17, 15], [-15, 22]], [5, 3, 2]), 1.5); d.line(join(line([-15, 22], [-20, 25]), line([-15, 22], [-14, 27]), line([-15, 22], [-9, 25])), 1.3);
}
{ // A moon with a face, and stars
    const d = D.moon = new Design(), m = [{ from: [10, -44], to: [[[-22, -44], [-39, -22], [-39, 0]], [[-39, 22], [-22, 44], [10, 44]], [[-7, 36], [-13, 27], [-13, 18]], [[-9, 17], [-5, 13], [-9, 9]], [[-6, 7], [-8, 5], [-10, 4]], [[-5, 2], [1, -1], [-1, -4]], [[-5, -8], [-12, -13], [-13, -19]], [[-13, -30], [-5, -38], [10, -44]]], closed: true }];
    d.solid(m, 2); d.all(brush([[-2, -42], [-28, -26], [-35, 0], [-28, 26], [-2, 42]], [0, 7, 9, 7, 0], 18), 2); d.line(curve([[-22, -11], [-17, -8], [-13, -11]]), 1.7); d.line(curve([[-23, -16], [-17, -18], [-13, -16]]), 1.2); d.line(curve([[-19, 10], [-13, 11], [-9.5, 9.5]]), 1.4); d.line(curve([[-22, 5], [-20, 8], [-21, 11]]), 1);
    for (const [x, y, r] of [[21, -20, 10], [33, 8, 6.5], [16, 21, 8], [35, -37, 5], [37, 31, 4]]) d.all(star(4, r, r * .24, -90, x, y)); for (const [x, y] of [[9, -4], [24, 37], [42, -14]]) d.all(oval(x, y, 1.4));
}
{ // A sun with straight and flaming rays
    const d = D.sun = new Design();
    d.all(round(poly([19, -4.4], [48, 0], [19, 4.4]), 8)); d.all(round(brush([[19, 0], [28, -3.5], [35, 3], [43, -1]], [8, 6, 4, 0]), 8, 22.5), 2); d.line(round(brush([[19, 0], [28, -3.5], [35, 3], [43, -1]], [8, 6, 4, 0]), 8, 22.5), 1);
    d.clear(oval(0, 0, 20)); d.line(oval(0, 0, 18.5), 2.6); d.line(oval(0, 0, 14), 1); d.all(brush([[10, -9], [13, 2], [5, 12]], [0, 3.4, 0]), 2); d.line(both(curve([[3.5, -4], [6.5, -5.6], [9.5, -4]])), 1.4); d.line(curve([[0, -4], [-1.6, 2], [1, 2.6]]), 1.2); d.line(curve([[-5, 6.5], [0, 9], [5, 6.5]]), 1.5);
}
{ // A sailor's star
    const d = D.star = new Design(); d.line(star(5, 46, 18.5), 2.2);
    for (let i = 0; i < 5; i++) { const a = (-90 + i * 72) * RAD; d.all(poly([0, 0], polar(45, a), polar(18.2, a + 36 * RAD))); d.all(poly([0, 0], polar(45, a), polar(18.2, a - 36 * RAD)), 2); } d.line(oval(0, 0, 49), 1.2);
}
{ // A compass rose
    const d = D.compass = new Design(); d.line(oval(0, 3, 33), 2); d.line(oval(0, 3, 29), 1); for (let i = 0; i < 32; i++) d.line(line(polar(29, i * 11.25 * RAD, [0, 3]), polar(i % 4 ? 31 : 33, i * 11.25 * RAD, [0, 3])), 1);
    for (const [n, r, w, t] of [[4, 27, 7, -45], [4, 44, 8.5, -90]]) for (let i = 0; i < n; i++) { const a = (t + i * 90) * RAD, p = polar(r, a, [0, 3]), l = polar(w, a + 45 * RAD, [0, 3]), k = polar(w, a - 45 * RAD, [0, 3]); d.clear(poly([0, 3], k, p, l)); d.all(poly([0, 3], p, l)); d.line(poly([0, 3], k, p, l), 1.3); }
    d.clear(oval(0, 3, 3)); d.line(oval(0, 3, 2.5), 1.2); d.line(line([-3, -44], [-3, -49.5], [3, -44], [3, -49.5]), 1.6);
}
{ // A wave that breaks
    const d = D.wave = new Design(), w = [{ from: [-49, 30], to: [[[-30, 30], [-31, -6], [-14, -24]], [[2, -40], [31, -38], [38, -15]], [[31, -23], [25, -23], [20, -19]], [[27, -15], [28, -8], [25, -3]], [[19, -14], [6, -16], [1, -4]], [[-5, 11], [10, 28], [49, 28]], [[49, 38]], [[-49, 38]]], closed: true }];
    d.solid(w, 2); d.all(brush([[-40, 31], [-25, 11], [-13, -13], [6, -27], [24, -27]], [0, 6, 6, 4, 0], 16), 2); d.line(join(curve([[-30, 34], [-15, 16], [-8, -3], [4, -17]]), curve([[-14, 34], [-6, 20], [-4, 9]])), 1.5);
    for (const [x, y, r] of [[36, -22, 4.2], [42, -13, 3.2], [35, -8, 2.6], [29, 1, 2.4], [44, -24, 2.2], [27, -35, 3.2], [40, -4, 1.7]]) d.line(oval(x, y, r), 1.4); d.line(curve([[-46, 44], [-32, 41], [-18, 45], [-4, 41], [10, 45], [24, 41], [38, 45], [47, 43]]), 1.8); d.line(curve([[22, 20], [31, 17], [40, 21], [48, 18]]), 1.4);
}
{ // A feather
    const d = D.feather = new Design(), rib = [[-29, 45], [-17, 23], [-3, 0], [13, -23], [30, -44]], p = points(rib, 40);
    const edge = s => p.map((q, i) => { const t = sub(p[Math.min(i + 1, 39)], p[Math.max(i - 1, 0)]), l = len(t), k = i / 39, w = k < .2 ? 0 : 13 * Math.sin(Math.PI * Math.pow((k - .2) / .8, .75)) + .3; return add(q, mul([-t[1] / l, t[0] / l], s * w)); }).slice(7);
    const e1 = edge(1), e2 = edge(-1), v = curve([...e1.filter((_, i) => i % 3 == 0), p[39], ...e2.filter((_, i) => i % 3 == 0).reverse()], true, .9); d.solid(v, 1.7); d.all(curve([...e1.filter((_, i) => i % 3 == 0), ...p.slice(7).filter((_, i) => i % 3 == 0).reverse()], true, .8), 2);
    for (let i = 2; i < 31; i += 2) { d.line(line(p[i + 5], e1[i]), 1); d.line(line(p[i + 5], e2[i]), 1); } for (const [i, e] of [[8, e1], [19, e1], [13, e2], [24, e2]]) d.clear(poly(add(p[i + 5], [0, 0]), add(e[i], mul(sub(e[i], p[i + 7]), .2)), add(e[i + 2], mul(sub(e[i + 2], p[i + 8]), .2)))); d.line(curve(rib), 2.2);
}
{ // An eye with rays
    const d = D.eye = new Design(), lid = [{ from: [-44, 2], to: [[[-24, -24], [24, -24], [44, 2]], [[24, 23], [-24, 23], [-44, 2]]], closed: true }]; d.solid(lid, 2.6); d.all(oval(0, 0, 15.5), 2); d.line(oval(0, 0, 15.5), 2); d.line(round(line([8, 0], [14, 0]), 24), .9); d.all(oval(0, 0, 7.2)); d.clear(oval(-4.5, -5, 2.6));
    d.all(brush([[-44, 1], [-22, -17], [0, -21], [22, -17], [44, 1]], [2, 4.5, 5.5, 4.5, 2], 16)); d.line(curve([[-37, -14], [-18, -28], [0, -31], [18, -28], [37, -14]]), 1.5); for (let i = -4; i <= 4; i++) d.all(brush([polar(35, (-90 + i * 14) * RAD, [0, 2]), polar(i % 2 ? 43 : 49, (-90 + i * 14) * RAD, [0, 2])], [3, 0])); for (let i = -3; i <= 3; i++) d.all(brush([polar(25 + Math.abs(i), (90 + i * 17) * RAD, [0, -2]), polar(33 + Math.abs(i) * 1.6, (90 + i * 17) * RAD, [0, -2])], [2.4, 0]));
}
{ // A spider on its thread
    const d = D.spider = new Design(); d.line(line([0, -50], [0, -14]), 1.2); d.all(oval(0, 13, 12, 15)); d.all(oval(0, -6, 7.5, 7)); d.clear(join(poly([-4, 7], [4, 7], [0, 13]), poly([-4, 19], [4, 19], [0, 13])));
    for (const p of [[[5, -9], [17, -24], [27, -22], [30, -42]], [[6, -7], [22, -14], [34, -8], [43, -22]], [[6, -4], [22, 3], [33, 12], [42, 32]], [[5, -2], [15, 14], [22, 26], [24, 47]]]) d.line(both(line(...p)), 2.3), d.all(both(join(oval(p[1][0], p[1][1], 1.9), oval(p[2][0], p[2][1], 1.7)))); d.line(both(curve([[3, -12], [5, -17], [2, -20]])), 1.7);
}
{ // A flame of tongues
    const d = D.flame = new Design(); d.all([{ from: [2, 47], to: [[[-28, 46], [-37, 20], [-25, 0]], [[-24, 9], [-20, 14], [-14, 15]], [[-23, -8], [-10, -26], [4, -48]], [[3, -30], [18, -20], [18, -3]], [[24, -6], [26, -13], [24, -21]], [[42, 0], [37, 46], [2, 47]]], closed: true }]);
    d.clear([{ from: [2, 40], to: [[[-17, 39], [-19, 24], [-11, 14]], [[-9, 20], [-6, 22], [-2, 21]], [[-6, 6], [2, -4], [6, -14]], [[7, -3], [17, 5], [15, 17]], [[19, 16], [21, 12], [22, 8]], [[29, 24], [20, 40], [2, 40]]], closed: true }]); d.all([{ from: [3, 36], to: [[[-9, 35], [-8, 27], [-3, 24]], [[2, 26], [3, 18], [5, 11]], [[13, 18], [18, 35], [3, 36]]], closed: true }], 2);
    d.all(join(brush([[-32, -4], [-36, -16], [-30, -26]], [3.5, 4.5, 0]), brush([[30, -24], [33, -33], [28, -41]], [3, 4, 0])));
}
{ // A tree with its roots
    const d = D.tree = new Design(); const grow = (p, a, l, w, n) => { const q = polar(l, a * RAD, p), m = add(mul(add(p, q), .5), polar(l * .09, (a + 90) * RAD)); d.all(brush([p, m, q], [w, w * .82, w * .66])); if (!n) return tips.push([q, a]); grow(q, a - 21 - n * 2, l * .77, w * .64, n - 1); grow(q, a + 24 - n, l * .74, w * .62, n - 1); if (n == 3) grow(q, a + 2, l * .7, w * .5, n - 2); }; const tips = [];
    grow([0, 22], -90, 21, 8.5, 4); for (const [q, a] of tips) d.all(leaf(q[0], q[1], 5.4, a - 28, .42), 2), d.all(leaf(q[0], q[1], 5.4, a + 30, .42)); for (const p of [[[-2, 20], [-6, 32], [-20, 36], [-34, 45]], [[2, 20], [7, 32], [22, 35], [36, 44]], [[-1, 22], [-3, 36], [-11, 48]], [[1, 22], [4, 36], [12, 48]]]) d.all(brush(p, [6, 4.5, 3, 0]));
}
{ // An arrow
    const d = D.arrow = new Design(), at = { r: -45 }, a = p => put(p, at); d.line(a(line([-46, 0], [44, 0])), 2.4); d.all(a(poly([64, 0], [44, -8], [48.5, 0], [44, 8]))); for (const s of [1, -1]) { d.solid(a(poly([-61, s * 2], [-55, s * 11], [-31, s * 11], [-37, s * 1])), 1.5, s > 0 ? 1 : 0); for (let i = 0; i < 4; i++) d.line(a(line([-41 - i * 5, s * 1.4], [-36 - i * 5, s * 10.5])), 1.1); }
    d.line(a(line([-60, 0], [-40, 0])), 2.4); for (const x of [30, 26, 22, -23, -19]) d.line(a(line([x, -2.8], [x + 1.4, 2.8])), 1.5);
}
