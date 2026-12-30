// The toad after toad.webp. H = 660 mm: a place (u, v) of the side view is y = (.75 - u) * H, z = v * H; x in parts of H too
const S = require('./scaled.cjs'), { ball, limb, cut, plate, floor, foot, lips, P } = S;
const OUT = require('./scaled.cjs').out('toad');
const H = 660, at = (x, u, v) => [x * H, (.75 - u) * H, v * H], mm = q => q.map(a => Array.isArray(a) ? a.map(b => b * H) : [a * H, a * H, a * H]);
const mix = (a, b, t) => a + (b - a) * t;
const loft = (r, q, end = 40, mid = 110) => limb(r.map(([u, t, b]) => at(0, u, (t + b) / 2)), r.map(([, t, b, w], i) => [w * 2 * H, i && i < r.length - 1 ? mid : end, (t - b) * H]), q);
// ---- the trunk: u, upper line, lower line, half width
const body = [[.12, .52, .32, .05], [.20, .585, .20, .17], [.33, .665, .13, .29], [.50, .79, .10, .40], [.66, .85, .07, .46], [.825, .88, .075, .50], [.99, .91, .135, .465], [1.12, .93, .26, .41], [1.24, .925, .36, .345]];
const row = u => { let i = 1; while (i < body.length - 1 && body[i][0] < u) ++i; const a = body[i - 1], b = body[i], t = (u - a[0]) / (b[0] - a[0]); return [1, 2, 3].map(k => mix(a[k], b[k], t)); };
const skull = [[1.08, .92, .46, .33], [1.20, .935, .48, .365], [1.31, .93, .505, .36], [1.40, .925, .54, .325], [1.485, .905, .60, .25], [1.565, .87, .648, .16], [1.612, .825, .68, .09], [1.64, .78, .715, .035]];
const trunk = [loft(body, { blend: 30 }), loft(skull, { blend: 40 }, 30, 60), ball(at(0, 1.22, .50), [.52 * H, .30 * H, .26 * H], { blend: 40 }), // throat
    limb([at(0, .14, .50), at(0, .35, .665), at(0, .55, .81)], mm([[.09, .1, .06], [.10, .1, .06], [.10, .1, .05]]), { blend: 24 }), // the ridge of the rump
    ball(at(.17, .52, .765), [.16 * H, .20 * H, .09 * H], { pair: true, blend: 26 })]; // hips under the skin
// ---- legs
const arm = [limb([at(.24, 1.17, .46), at(.43, 1.08, .43), at(.56, 1.015, .345), at(.55, 1.10, .20), at(.525, 1.22, .085)], mm([[.26, .24, .26], [.21, .22, .22], [.185, .20, .20], [.165, .165, .17], [.125, .11, .09]]), { pair: true, blend: 24 }),
    ball(at(.565, 1.055, .27), [.18 * H, .17 * H, .20 * H], { pair: true, blend: 26 })];
const leg = [limb([at(.17, .33, .36), at(.40, .40, .36), at(.575, .475, .305)], mm([[.30, .30, .34], [.27, .27, .30], [.23, .22, .27]]), { pair: true, blend: 20 }),
    limb([at(.60, .45, .25), at(.50, .25, .24), at(.33, .10, .25)], mm([[.17, .2, .2], [.21, .25, .27], [.19, .17, .24]]), { pair: true, blend: 8 }),
    limb([at(.33, .085, .20), at(.37, .12, .10), at(.49, .27, .070), at(.585, .37, .050)], mm([[.13, .12, .13], [.14, .13, .14], [.14, .12, .13], [.13, .13, .085]]), { pair: true, blend: 9 })];
// ---- feet: four fingers in front, five long toes with webs behind
const fy = (.75 - 1.285) * H, F = foot(.525 * H, fy, [[-14, 98, 30], [32, 94, 30], [-64, 76, 28], [-118, 40, 28]], { palm: 40, h: 30, blend: 8 });
const bx = .60 * H, by = (.75 - .38) * H, toes = [[74, 138, 32], [37, 218, 33], [7, 150, 31], [-24, 92, 29], [-58, 46, 27]], B = foot(bx, by, toes, { palm: 38, h: 26, blend: 7 });
const on = (a, r) => [bx + Math.sin(a * Math.PI / 180) * r, by - Math.cos(a * Math.PI / 180) * r], web = [on(110, 34)];
toes.forEach(([a, l], i) => { web.push(on(a, 38 + l * .80)); if (toes[i + 1]) web.push(on((a + toes[i + 1][0]) / 2, [146, 148, 98, 60][i])); }); web.push(on(-120, 30));
const feet = [ball([.525 * H, fy + 6, 27], [92, 104, 50], { pair: true, blend: 24 }), ball([bx, by, 22], [84, 92, 42], { pair: true, blend: 14 }), ...F.skin, ...B.skin, plate(web, 9, 'xy', { at: [0, 0, 11], pair: true, blend: 6 })];
// ---- the head
const line = [[1.245, .642], [1.275, .631], [1.32, .637], [1.40, .661], [1.50, .694], [1.60, .717], [1.68, .725]].map(([u, v]) => [(.75 - u) * H, v * H]);
const head = [ball(at(.185, 1.365, .895), [.21 * H, .25 * H, .185 * H], { pair: true, blend: 14 }), // the eyes stand up
    ball(at(.205, 1.415, .87), [.185 * H, .165 * H, .185 * H], { pair: true, blend: 8 }),
    cut(ball(at(.262, 1.42, .872), [.10 * H, .125 * H, .125 * H], P), { blend: 5 }),
    limb([at(.23, 1.335, .875), at(.268, 1.36, .93), at(.268, 1.425, .945), at(.225, 1.485, .915)], mm([.028, .034, .034, .024]), { pair: true, blend: 6 }), // lids
    limb([at(.25, 1.335, .855), at(.29, 1.37, .805), at(.275, 1.44, .80), at(.225, 1.487, .845)], mm([.022, .026, .026, .02]), { pair: true, blend: 6 }),
    limb([at(.215, 1.215, .885), at(.255, 1.10, .865), at(.32, .985, .785)], mm([[.10, .10, .085], [.13, .13, .10], [.13, .11, .11]]), { pair: true, blend: 7 }), // the glands behind them
    ball(at(.338, 1.243, .785), [.05 * H, .115 * H, .12 * H], { pair: true, blend: 3 }), // the ear
    limb([at(.36, 1.24, .655), at(.335, 1.34, .672), at(.255, 1.46, .705), at(.13, 1.575, .738), at(0, 1.632, .748)], mm([.045, .05, .045, .04, .035]), { pair: true, blend: 12 }), // the upper lip
    limb([at(.355, 1.24, .612), at(.325, 1.34, .617), at(.24, 1.46, .655), at(.12, 1.56, .688), at(0, 1.61, .70)], mm([.05, .045, .04, .035, .03]), { pair: true, blend: 14 }),
    cut(limb([at(.375, 1.225, .67), at(.375, 1.238, .62), at(.34, 1.27, .575)], mm([.018, .024, .014]), P), { blend: 5 }),
    cut(ball(at(.088, 1.565, .853), [.034 * H, .03 * H, .026 * H], P), { blend: 4 })];
// ---- warts: seen from the side (u, v) or from above (x, u), laid on the trunk
const warts = [], side = (u, v, r) => { const [t, b, w] = row(u), m = (t + b) / 2, h = (t - b) / 2, k = Math.min(Math.abs(v - m) / h, .98); warts.push([w * Math.sqrt(1 - k * k), u, v, r]); }, top = (x, u, r) => { const [t, b, w] = row(u); warts.push([x, u, (t + b) / 2 + (t - b) / 2 * Math.sqrt(1 - (x / w) ** 2), r]); };
for (const q of [[.645, .475, .032], [.70, .50, .024], [.76, .54, .028], [.82, .59, .034], [.89, .64, .034], [.97, .69, .03], [.865, .80, .036], [.79, .72, .032], [.68, .73, .028], [.56, .70, .026], [.44, .63, .026], [.58, .62, .026], [.65, .635, .026], [.73, .65, .026], [.55, .55, .026], [.61, .555, .024], [.57, .44, .024], [.66, .28, .026], [.74, .30, .024], [.70, .20, .024], [.37, .55, .022], [1.05, .64, .036], [1.06, .56, .028], [1.155, .615, .040], [.99, .56, .022], [.88, .50, .022], [.92, .40, .022], [.80, .42, .02]]) side(...q);
for (const q of [[.085, .83, .034], [.08, .735, .032], [.085, .635, .034], [.09, .535, .028], [.075, 1.09, .026], [.075, 1.165, .022], [.15, 1.17, .022], [.20, .70, .026], [.26, .78, .026], [.30, .66, .024], [.21, .86, .024], [.09, .42, .024], [.10, .34, .02]]) top(...q);
const mm1 = (v, m) => m + (v - m) * .95;
const lumps = warts.filter(w => w[3] >= .027).map(([x, u, v, r]) => (([t, b, w], m) => ball(at(x * .97, u, mm1(v, (t + b) / 2)), [3.1 * r * H, 3.1 * r * H, 2.9 * r * H], { pair: true, blend: 14 }))(row(u)));
lumps.push(limb([at(.075, 1.0, .905), at(.11, .95, .895), at(.19, .88, .855)], mm([.05, .055, .05]), { pair: true, blend: 14 }), ball(at(0, .145, .47), [.07 * H, .06 * H, .07 * H], { blend: 5 }), ball(at(.045, .15, .45), [.05 * H, .05 * H, .05 * H], { pair: true, blend: 5 }));
S.build(OUT, { skin: { shapes: [...trunk, ...leg, ...arm, ...feet, ...head, ...lumps, lips(line), floor()], detail: 4, triangles: 42000 } }, { mouths: [{ line, wide: 640, thick: 3.6 }], only: process.argv[2] && process.argv[2].split(',') });
