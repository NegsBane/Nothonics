"""The sheets of horse, pony and mule show them under saddle, bags and bridle. This takes all of that out of the pictures, before they are laid on the
models: where a strap was, the coat beside it goes on; the trunk under the saddle comes from the sheet of the centaur, whose back is bare.

    import HorseBare; HorseBare.bare('horse')        # from then on BeastRef's views of that kind are the bare animal
    bash bl.sh HorseBare.py show horse out.png       # the views, to look at
    bash bl.sh HorseBare.py horse <folder> out.png … # as SculptView.py, beside the bare views
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *

# Pony and mule are of the horse's kind: the same places of the body, read off each one's own left view. What is known of the horse (its sculpture, the
# places of the bridle, where the straps lie on the sheet) goes over to them by a soft map through these places. Name: (horse, pony, mule).
PLACES = dict(
    ear=((.170, .925), (.195, .930), (.196, .885)), eartip=((.125, 1.0), (.151, .996), (.110, .998)), poll=((.195, .945), (.235, .945), (.228, .884)), eye=((.108, .853), (.135, .808), (.114, .792)), brow=((.077, .845), (.086, .815), (.088, .805)), bridge=((.035, .765), (.045, .735), (.034, .714)),
    nostril=((.0145, .714), (.027, .645), (.0125, .640)), tip=((.004, .700), (.008, .645), (.004, .634)), lip=((.020, .666), (.030, .596), (.028, .588)), chin=((.055, .660), (.075, .585), (.060, .583)), corner=((.078, .710), (.100, .638), (.080, .630)), groove=((.082, .690), (.113, .610), (.093, .614)), jaw=((.135, .725), (.165, .641), (.145, .640)), throat=((.205, .757), (.250, .695), (.215, .683)),
    neck1=((.262, .690), (.305, .625), (.262, .625)), neck2=((.300, .610), (.345, .565), (.308, .570)), breast=((.325, .520), (.385, .490), (.345, .505)), chest=((.360, .420), (.410, .410), (.375, .425)), forearm=((.400, .385), (.465, .365), (.415, .385)), foreA=((.432, .250), (.494, .230), (.438, .250)), foreB=((.443, .150), (.511, .130), (.452, .150)), foreC=((.440, .090), (.512, .085), (.446, .090)), toe=((.393, .0), (.467, .0), (.398, .0)), heel=((.462, .0), (.545, .0), (.472, .0)),
    foreD=((.497, .085), (.582, .070), (.500, .085)), foreE=((.488, .150), (.570, .140), (.498, .150)), foreF=((.500, .250), (.584, .240), (.503, .260)), elbow=((.500, .380), (.588, .360), (.510, .385)), belly=((.620, .385), (.740, .350), (.630, .370)), belly2=((.800, .420), (.920, .378), (.780, .392)), flank=((.920, .458), (1.030, .430), (.900, .436)),
    hindA=((1.0, .350), (1.125, .320), (.975, .330)), hindB=((1.075, .240), (1.200, .225), (1.040, .225)), hindC=((1.093, .150), (1.214, .130), (1.043, .130)), hindD=((1.090, .090), (1.209, .085), (1.037, .090)), toe2=((1.048, .0), (1.180, .0), (.997, .0)), heel2=((1.115, .0), (1.250, .0), (1.070, .0)), hindE=((1.140, .080), (1.276, .078), (1.100, .080)), hindF=((1.138, .170), (1.272, .170), (1.100, .170)), hock=((1.142, .290), (1.275, .300), (1.105, .295)), gaskin=((1.100, .390), (1.230, .385), (1.062, .400)),
    rump=((1.137, .550), (1.268, .550), (1.095, .570)), dock=((1.104, .713), (1.230, .735), (1.085, .675)), croup=((.930, .757), (1.050, .785), (.965, .735)), back=((.680, .737), (.800, .763), (.690, .722)), withers=((.530, .785), (.600, .798), (.510, .763)), crest=((.360, .870), (.420, .880), (.360, .832)), crest2=((.260, .925), (.310, .930), (.280, .868)))
KIN = {'pony': 1, 'mule': 2}
class Bend2:
    """A soft map of the plane through pairs of places (a thin plate)."""
    def __init__(s, A, B): s.A = np.array(A, float); n = len(A); K = s.phi(s.A[:, None] - s.A[None]) + np.eye(n) * 1e-5; Q = np.concatenate([np.ones((n, 1)), s.A], 1); M = np.zeros((n + 3, n + 3)); M[:n, :n] = K; M[:n, n:] = Q; M[n:, :n] = Q.T; s.W = np.linalg.solve(M, np.concatenate([np.array(B, float), np.zeros((3, np.shape(B)[1]))]))
    @staticmethod
    def phi(d): r = (d ** 2).sum(-1); return np.where(r > 1e-12, r * np.log(np.maximum(r, 1e-12)) * .5, 0.)
    def __call__(s, P):
        P = np.atleast_2d(np.asarray(P, float)); out = np.zeros((len(P), s.W.shape[1]))
        for i in range(0, len(P), 20000): q = P[i:i + 20000]; out[i:i + 20000] = np.concatenate([s.phi(q[:, None] - s.A[None]), np.ones((len(q), 1)), q], 1) @ s.W
        return out
def from_horse(kind): i = KIN[kind]; return Bend2([p[0] for p in PLACES.values()], [p[i] for p in PLACES.values()])
VIA = {} # while the views of a pony or a mule are worked on: name of the view: (u, v) there -> as on the horse's sheet
def field(v):
    Y, X = np.mgrid[0:v.h, 0:v.w]; U, W = (X + .5) / v.unit, (v.h - .5 - Y) / v.unit
    if v.name not in VIA: return U, W
    k = (v.name, v.h, v.w)
    if k not in _fields: q = VIA[v.name](np.stack([U.ravel(), W.ravel()], 1)); _fields[k] = (q[:, 0].reshape(U.shape), q[:, 1].reshape(U.shape))
    return _fields[k]
_fields = {}
def inside(v, pts):
    """Which points of a view lie in a polygon of grid places."""
    U, W = field(v); m = np.zeros(U.shape, bool); n = len(pts)
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        if y0 != y1: m ^= ((y0 > W) != (y1 > W)) & (U < (x1 - x0) * (W - y0) / (y1 - y0) + x0)
    return m
def along(v, pts, wide):
    """Which points lie within wide of a line."""
    U, W = field(v); d = np.full(U.shape, 9.)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]) if len(pts) > 1 else [(pts[0], pts[0])]:
        dx, dy = x1 - x0, y1 - y0; t = np.clip(((U - x0) * dx + (W - y0) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1); d = np.minimum(d, np.hypot(U - x0 - t * dx, W - y0 - t * dy))
    return d < wide
def heal(v, m, grain=(.07, .0)):
    """What is under m gets the colors from around it, and the fine hair of the coat a little beside it."""
    ys, xs = np.nonzero(m & v.mask)
    if len(ys) and (np.ptp(ys) + 80 < v.h or np.ptp(xs) + 80 < v.w): # only the part around it: quicker
        a, b, c, d = max(0, ys.min() - 40), ys.max() + 41, max(0, xs.min() - 40), xs.max() + 41; q = R.View('', v.rgb[a:b, c:d], v.mask[a:b, c:d]); q.unit = v.unit; v.rgb = v.rgb.copy(); q2 = m[a:b, c:d]; _heal(q, q2, grain); v.rgb[a:b, c:d] = q.rgb; return
    _heal(v, m, grain)
def _heal(v, m, grain):
    m = m & v.mask; good = v.mask & ~R.grow_mask(m, 1) & (v.rgb.mean(2) < TONE.get('hair', 9.)) # pale hair of a mane is no coat
    if not m.any() or not good.any(): return
    c = np.pad(v.rgb, ((8, 8), (8, 8), (0, 0))).astype(np.float64); k = np.pad(m, 8); ok = np.pad(good, 8); c = R.fill_out(c, ok, 400, 0).astype(np.float64); free = k | (R.grow_mask(k, 1) & np.pad(v.mask, 8)); known = ok | free
    for _ in range(500):
        s = np.zeros_like(c); w = np.zeros(k.shape)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)): q = np.roll(known, (dy, dx), (0, 1)); s += np.roll(c, (dy, dx), (0, 1)) * q[..., None]; w += q
        f = free & (w > 0); c[f] = s[f] / w[f][:, None]
    c = c[8:-8, 8:-8]; soft = v.rgb.copy()
    for _ in range(4): p = np.pad(soft, ((1, 1), (1, 1), (0, 0)), mode='edge'); soft = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:] + soft) / 5
    fine = np.where(good[..., None], v.rgb - soft, 0); dy, dx = int(grain[1] * v.unit), int(grain[0] * v.unit); fine = np.roll(fine, (dy, dx), (0, 1)); v.rgb = v.rgb.copy(); v.rgb[m] = np.clip(c[m] + np.clip(fine[m], -.035, .035) * .8, 0, 1)
def clear(v, m): v.mask = v.mask & ~m
def depth_(m, on):
    d = R.depth(m | ~on, 40); return d
TONE = {} # a pony's trunk is lent the centaur's light and shade, in the pony's own color
def lend(v, w, m, a, b, soft=9):
    """Takes what is under m from another sheet's view w: its place is a * place + b."""
    U, W = field(v); x = np.clip((U[m] * a[0] + b[0]) * w.unit - .5, 0, w.w - 1.01); y = np.clip(w.h - .5 - (W[m] * a[1] + b[1]) * w.unit, 0, w.h - 1.01); src = R.fill_out(w.rgb, w.mask, 60, 1)
    if 'own' in TONE: l = src.mean(2, keepdims=True) / TONE['ref'].mean(); src = TONE['own'] * (1 + (l - 1) * TONE['light'])
    y0, x0 = y.astype(int), x.astype(int); fy, fx = (y - y0)[:, None], (x - x0)[:, None]
    c = (src[y0, x0] * (1 - fx) + src[y0, x0 + 1] * fx) * (1 - fy) + (src[y0 + 1, x0] * (1 - fx) + src[y0 + 1, x0 + 1] * fx) * fy; on = R.grow_mask(w.mask, -1)[np.round(y).astype(int), np.round(x).astype(int)]; v.rgb = v.rgb.copy(); near = np.clip(depth_(m, v.mask) / soft, 0, 1)[m][:, None] # it runs into what is beside it
    v.rgb[m] = np.where(v.mask[m][:, None], v.rgb[m] * (1 - near) + c * near, c); k = v.mask.copy(); k[m] = on; v.mask = k
def only(v, half, mid, feet=.0):
    """Of a front or back view only what is within half(v) of the middle."""
    U, W = field(v); clear(v, (np.abs(U - mid) > np.interp(W, *zip(*half))) & (W > feet))
def trim(v):
    """Cut close again, as BeastRef does it; only crumbs may fall away, so that places stay where they are."""
    return v

def horse(V, C):
    v = V['left']; U, W = field(v)
    clear(v, inside(v, [(.09, .700), (.125, .717), (.168, .741), (.205, .752), (.225, .742), (.262, .690), (.298, .620), (.316, .565), (.31, .50), (.05, .50), (.05, .66), (.085, .682)])) # the reins under the head
    clear(v, inside(v, [(.312, .60), (.320, .55), (.326, .505), (.340, .455), (.362, .422), (.398, .386), (.398, .36), (.28, .36), (.28, .60)])) # the strap before the breast
    trunk = inside(v, [(.462, .60), (.475, .70), (.483, .79), (.49, .90), (TONE.get('rear', .985), .90), (TONE.get('rear', .985), .50), (.95, .445), (.90, .37), (.505, .37), (.50, .43), (.480, .50), (.470, .55)])
    lend(v, C['left'], trunk, (.774, .757), (-.212, .0230), 15); clear(v, trunk & (W > np.interp(U, [.47, .53, .58, .66, .75, .85, .945], [.806, .785, .762, .737, .737, .752, .758])))
    skirt = inside(v, [(.462, .60), (.475, .70), (.480, .79), (.49, .83), (.60, .80), (.61, .74), (.590, .70), (.56, .655), (.50, .615)]); v.mask = v.mask | (skirt & (W < np.interp(U, [.46, .53, .58, .66], [.812, .785, .762, .737]))); heal(v, skirt | along(v, [(.475, .79), (.468, .66), (.472, .56), (.50, .47)], .006))
    clear(v, inside(v, [(.84, .435), (.90, .452), (.935, .458), (.955, .43), (.995, .365), (1.048, .287), (1.072, .245), (1.083, .21), (1.085, .13), (1.07, .06), (1.04, .0), (.86, .0)])); heal(v, inside(v, [(.835, .41), (.835, .452), (.862, .474), (.90, .478), (.93, .465), (.945, .45), (.95, .40)])) # the leg behind, and the belly
    clear(v, inside(v, [(1.100, .735), (1.106, .713), (1.122, .680), (1.133, .635), (1.137, .58), (1.134, .53), (1.124, .48), (1.106, .43), (1.100, .39), (1.118, .345), (1.144, .292), (1.146, .16), (1.25, .10), (1.25, .75)])) # the tail
    heal(v, inside(v, [(1.06, .735), (1.085, .695), (1.115, .66), (1.14, .60), (1.15, .60), (1.14, .69), (1.10, .74)]))
    for line, wide in (([(.105, .700), (.20, .640), (.31, .622), (.36, .645), (.42, .690), (.47, .745), (.51, .79)], .013), ([(.315, .560), (.36, .588), (.42, .615), (.49, .655), (.53, .68)], .017), ([(.315, .56), (.322, .53)], .02), ([(.42, .615), (.445, .67), (.475, .73)], .013), ([(.418, .615)], .022),
                       ([(.197, .950), (.189, .90), (.187, .83), (.196, .755)], .011), ([(.190, .885), (.128, .913)], .010), ([(.180, .888), (.152, .84), (.122, .78), (.096, .735)], .011), ([(.097, .745), (.062, .766), (.030, .790)], .0095), ([(.090, .714)], .023), ([(.10, .72), (.13, .70)], .012), ([(.115, .725), (.14, .735)], .01)): heal(v, along(v, line, wide), (.03, .02))
    heal(v, inside(v, [(.075, .97), (.125, .955), (.150, .945), (.155, .925), (.128, .915), (.105, .895), (.082, .865), (.075, .88)]) & (W > .86), (-.02, -.05))
    if FORELOCK: heal(v, inside(v, FORELOCK), (.04, -.05)) # the forelock: the model has its own
    crest = np.interp(U, [.19, .24, .30, .36, .41, .46, .50], [.930, .920, .894, .860, .833, .800, .782]); heal(v, (W > crest) & (U > .185) & (U < .50), (0, -.05)) # and the mane
    r = R.View('right', v.rgb[:, ::-1].copy(), v.mask[:, ::-1].copy()); V['right'] = r
    f = V['front']; U, W = field(f); mid = .2475; only(f, [(0, .12), (.36, .125), (.42, .132), (.47, .138), (.55, .136), (.61, .125), (.66, .105), (.70, .085), (.73, .072), (.76, .066), (.88, .068), (.92, .075), (1.01, .075)], mid); clear(f, (np.abs(U - mid) < np.interp(W, [0, .10, .2, .28, .36], [.047, .047, .046, .050, .044])) & (W < .366))
    for s in (1, -1):
        q = lambda *P: [(mid + s * x, y) for x, y in P]
        for line, wide in ((q((0, .505), (.06, .53), (.10, .575), (.13, .63), (.15, .68)), .020), (q((.055, .74), (.08, .68), (.12, .63)), .012), (q((.055, .73), (.075, .65), (.09, .62), (.11, .61)), .012), (q((.0, .505), (0, .36)), .013), (q((0, .774), (.02, .770), (.034, .755), (.043, .73)), .0085), (q((.043, .74), (.058, .79), (.062, .83)), .009), (q((.036, .905), (.066, .875)), .009), (q((.060, .93), (.066, .84), (.063, .77)), .008)): heal(f, along(f, line, wide), (.0, .03))
    if FORELOCK: heal(f, inside(f, [(mid - .075, .97), (mid + .075, .97), (mid + .070, .885), (mid + .05, .862), (mid + .02, .835), (mid, .812), (mid - .02, .835), (mid - .05, .862), (mid - .070, .885)]) & (np.abs(U - mid) < np.interp(W, [0, .915, .93, 1], [.08, .08, .036, .03])), (0, -.08))
    heal(f, inside(f, [(mid - .045, .97), (mid + .045, .97), (mid + .036, .925), (mid + .022, .902), (mid, .885), (mid - .012, .878), (mid - .024, .905), (mid - .038, .925)]), (0, -.06)); heal(f, inside(f, [(mid - .012, .89), (mid + .010, .89), (mid + .009, .855), (mid - .009, .855)]), (.03, 0)) # forelock and star: the versions have their own
    b = V['back']; U, W = field(b); mid = .2475; only(b, [(0, .12), (.30, .115), (.40, .125), (.47, .148), (.55, .148), (.62, .143), (.68, .122), (.71, .085), (.734, .03), (.74, .0), (1.01, 0)], mid); clear(b, (np.abs(U - mid) < .046) & (W < .36)); w = TONE.get('tail', .050); heal(b, inside(b, [(mid - w + .004, .36), (mid - w, .5), (mid - w, .64), (mid - .03, .72), (mid + .03, .72), (mid + w, .64), (mid + w, .5), (mid + w - .004, .36)]), (.12, 0)); heal(b, along(b, [(mid - .15, .69), (mid - .08, .725), (mid, .738), (mid + .08, .725), (mid + .15, .69)], .012), (0, .05))
    t = V['top']; U, W = field(t); mid = .197; only(t, [(0, .0), (.085, .0), (.12, .06), (.16, .10), (.21, .122), (.30, .122), (.45, .118), (.58, .118), (.65, .112), (.70, .085), (.76, .050), (.84, .046), (.90, .056), (1.0, .05)], mid);
    on = (t.mask & (W > .13) & (W < .24) & (np.abs(U - mid) < .10)); plain = t.rgb[on].mean(0); low = .02 if VIA else .12; m = (W > low) & (W < .94) & (np.abs(U - mid) < np.interp(W, [0, .85, .90, 1], [1, 1, .035, .03])); t.mask = t.mask | (m & (W < .6) & (np.abs(U - mid) < .118)); k = 1 - .16 * np.exp(-((U - mid) / .022) ** 2) # the back is plain, a little darker in the middle: the saddle hides it, and the mane the crest
    t.rgb = t.rgb.copy(); soft = np.clip((W - low) / .06, 0, 1)[m][:, None]; g = np.random.RandomState(4).normal(size=(t.h, t.w)); g = (g + np.roll(g, 1, 0) + np.roll(g, 2, 0) + np.roll(g, 3, 0)) / 4; t.rgb[m] = t.rgb[m] * (1 - soft) + soft * np.clip(plain * (k + .05 * g)[m][:, None], 0, 1)
def cropped(v, top):
    """Without what stands higher than top: from here on places are parts of what is left."""
    n = int(round((1 - top) * v.h)); return R.View(v.name, v.rgb[n:].copy(), v.mask[n:].copy())
STAG_TOP = .757 # the tips of its ears: the antlers are a part of their own
def stag(V, C):
    """Without the antlers, and without the leg behind."""
    v = V['left']; clear(v, inside(v, [(.03, .72), (.112, .738), (.134, .729), (.174, .727), (.179, .737), (.205, .756), (.24, .765), (.24, 1.1), (.03, 1.1)]) | inside(v, [(.24, .70), (1, .70), (1, 1.1), (.24, 1.1)])); clear(v, inside(v, [(.700, .345), (.725, .352), (.76, .328), (.80, .283), (.835, .233), (.846, .213), (.860, .17), (.862, .10), (.855, .06), (.836, .024), (.826, .0), (.69, .0), (.69, .32)]))
    V['left'] = v = cropped(v, STAG_TOP); V['right'] = R.View('right', v.rgb[:, ::-1].copy(), v.mask[:, ::-1].copy())
    for n in ('front', 'back'): f = V[n]; U, W = field(f); mid = f.w / f.unit / 2; clear(f, W > np.interp(np.abs(U - mid), [0, .040, .052, .060, .10, .135, .145, .15, .3], [.735, .735, .716, .714, .737, .750, .750, .0, .0]) + 9 * ((np.abs(U - mid) > .145) & (W < .68))); V[n] = cropped(f, STAG_TOP)
    t = V['top']; U, W = field(t); mid = .262; clear(t, (np.abs(U - mid) > np.interp(W, [0, .60, .66, .74, .75, .80, .82, .88, .92, 1], [.2, .13, .085, .07, .125, .075, .05, .055, .04, .035])) & (W > .57))
def kin(kind, front, mids, widths, forelock, spots, strokes, light=.8, hair=9., rear=.985, tail=.050, mirrored=False, before=()):
    """Pony or mule. front: heights on the front view that belong together, (horse, here); mids: the middle of front, back and top view; widths: how
    much wider than the horse's these are, for (v, times) of the horse; forelock: more of the brow that is under hair, as places of the horse;
    spots, strokes: where its own coat is seen, and more straps, as places of its own left view; light: how strong light and shade of the lent trunk are."""
    def run(V, C):
        back = Bend2([p[KIN[kind]] for p in PLACES.values()], [p[0] for p in PLACES.values()]); hv, kv = zip(*sorted(front)); wv, wt = zip(*sorted(widths))
        def flat(mid, hmid):
            def f(P): v = np.interp(P[:, 1], kv, hv); return np.stack([hmid + (P[:, 0] - mid) / np.interp(v, wv, wt), v], 1)
            return f
        VIA.update(left=back, front=flat(mids[0], .2475), back=flat(mids[1], .2475), top=lambda P: np.stack([.197 + (P[:, 0] - mids[2][0]) / mids[2][1], P[:, 1]], 1)); via = dict(VIA)
        VIA.clear(); v, c = V['left'], C['left']; U, W = field(v); own = np.mean([v.rgb[v.mask & (np.hypot(U - u, W - w) < .03)].mean(0) for u, w in spots], 0); U, W = field(c); ref = c.rgb[c.mask & (np.hypot(U - .585, W - .49) < .05)].mean(0); TONE.update(own=own, ref=ref, light=light, hair=hair, rear=rear, tail=tail)
        if mirrored: # its mane hangs over one side of the front view: the other side stands for both
            f = V['front']; m = int(round(mids[0] * f.unit)); f.rgb, f.mask = f.rgb.copy(), f.mask.copy(); n = min(m, f.w - m); f.rgb[:, m - n:m] = f.rgb[:, m:m + n][:, ::-1]; f.mask[:, m - n:m] = f.mask[:, m:m + n][:, ::-1]
        VIA.clear()
        for line, wide in strokes: heal(v, along(v, line, wide), (.03, .03))
        for line, wide in before: heal(V['front'], along(V['front'], line, wide) | along(V['front'], [(2 * mids[0] - x, y) for x, y in line], wide), (0, .03))
        VIA.update(via); _fields.clear(); FORELOCK.extend(forelock); horse(V, C); FORELOCK.clear(); VIA.clear(); TONE.clear(); _fields.clear()
    return run
FORELOCK = []
PONY = kin('pony', [(0, 0), (.24, .22), (.36, .33), (.505, .47), (.652, .585), (.704, .645), (.843, .806), (.93, .90), (1, 1)], (.285, .285, (.217, 1.18)), [(0, 1.17), (.40, 1.20), (.6, 1.24), (.7, 1.26), (1, 1.27)], [(.040, .80), (.035, .92), (.07, 1.0), (.12, .985), (.157, .93), (.128, .895), (.105, .872), (.088, .840), (.075, .80)], [(1.17, .60), (.52, .47)], [([(.045, .735), (.08, .715), (.12, .69)], .015), ([(.215, .85), (.19, .795), (.15, .72), (.125, .69)], .014), ([(.155, .892), (.222, .862)], .013), ([(.24, .935), (.228, .87)], .014), ([(.228, .85), (.23, .80), (.247, .71)], .013), ([(.118, .653)], .025), ([(.375, .50), (.42, .56), (.50, .615), (.57, .665), (.60, .69)], .019), ([(.36, .56), (.42, .585), (.50, .65), (.56, .73), (.61, .79)], .014)], hair=.60, tail=.078, mirrored=True, before=[([(.285, .746), (.310, .742), (.340, .718), (.352, .685)], .012), ([(.285, .47), (.33, .485), (.39, .53), (.42, .57)], .022), ([(.285, .47), (.285, .33)], .016)])
MULE = kin('mule', [(0, 0), (.24, .25), (.36, .37), (.505, .505), (.652, .56), (.704, .62), (.843, .783), (.92, .88), (1, 1)], (.2275, .254, (.258, 1.10)), [(0, .90), (.40, .97), (.6, .98), (.7, 1.14), (1, 1.14)], [], [(1.055, .62), (.40, .53), (1.0, .42)], [([(.135, .864), (.165, .845), (.197, .822)], .015), ([(.232, .886), (.215, .855), (.200, .825)], .017), ([(.195, .815), (.165, .77), (.12, .70), (.10, .665)], .016), ([(.197, .81), (.197, .74), (.205, .69)], .013), ([(.028, .712), (.06, .690), (.088, .665)], .019), ([(.093, .660)], .024), ([(.155, .655), (.125, .625), (.10, .65)], .012), ([(.29, .578), (.38, .625), (.44, .70), (.48, .780)], .014), ([(.335, .50), (.37, .555), (.44, .615), (.50, .655), (.55, .68)], .024), ([(1.0, .74), (1.013, .60), (1.02, .52), (1.09, .47)], .020), ([(1.01, .52), (1.045, .50), (1.09, .485)], .02)], light=.45, rear=1.035, before=[([(.2275, .712), (.205, .705), (.188, .675), (.180, .645)], .012), ([(.2275, .510), (.19, .53), (.155, .575), (.14, .62)], .020)])
# The same for the peryton, whose body is a stag's: (stag, peryton)
STAGS = dict(ear=((.184, .690), (.185, .735)), eartip=((.232, .756), (.230, .810)), horn=((.152, .728), (.158, .768)), eye=((.1245, .6745), (.107, .716)), brow=((.105, .695), (.093, .738)), bridge=((.055, .652), (.050, .695)), nose=((.007, .615), (.005, .658)), lip=((.014, .597), (.012, .637)), chin=((.040, .5835), (.038, .620)), corner=((.070, .597), (.065, .641)), jaw=((.100, .585), (.100, .624)), throat=((.145, .565), (.135, .605)),
    neck1=((.140, .520), (.150, .530)), neck2=((.170, .460), (.178, .465)), neck3=((.200, .430), (.210, .420)), breast=((.260, .390), (.245, .375)), chest=((.300, .335), (.270, .345)), chest2=((.345, .310), (.302, .332)), nape=((.225, .695), (.222, .737)), crest=((.250, .665), (.250, .680)), crest2=((.280, .630), (.280, .630)), crest3=((.300, .615), (.305, .617)), withers=((.420, .605), (.380, .632)), back=((.550, .584), (.550, .592)), croup=((.740, .597), (.700, .604)), croup2=((.800, .580), (.780, .585)), dock=((.860, .555), (.830, .562)),
    rump=((.875, .500), (.853, .500)), rump2=((.870, .450), (.850, .450)), rump3=((.855, .400), (.835, .400)), gaskin=((.845, .340), (.822, .345)), hock=((.900, .250), (.886, .255)), hindA=((.902, .200), (.880, .200)), hindB=((.900, .100), (.870, .100)), hindC=((.905, .050), (.872, .040)), hindD=((.760, .325), (.755, .290)), hindE=((.835, .235), (.815, .225)), hindF=((.862, .140), (.830, .140)), hindG=((.866, .070), (.823, .060)), toe2=((.830, .0), (.777, .0)), heel2=((.885, .0), (.848, .0)),
    foreA=((.350, .310), (.302, .325)), foreB=((.357, .250), (.313, .250)), foreC=((.365, .190), (.318, .200)), foreD=((.370, .130), (.327, .130)), foreE=((.368, .060), (.318, .060)), toe=((.330, .0), (.277, .0)), heel=((.385, .0), (.338, .0)), foreF=((.405, .045), (.360, .050)), foreG=((.402, .120), (.353, .120)), foreH=((.408, .190), (.366, .200)), foreI=((.420, .250), (.370, .250)), foreJ=((.430, .320), (.380, .330)), belly=((.500, .310), (.470, .326)), belly2=((.640, .310), (.620, .333)))
PERYTON_TOP = .814
def peryton(V, C):
    """Without antlers, wings and the plume of its tail; the flank under the wing is lent by the stag."""
    v = V['left']; U, W = field(v); clear(v, inside(v, [(.05, .80), (.135, .775), (.146, .766), (.172, .762), (.180, .785), (.205, .810), (.232, .817), (.245, .815), (.30, .78), (.30, 1.1), (.05, 1.1)]) | (W > .82) | ((U > .838) & (W > .47) & (W > .47 + (U - .853) * 9))); clear(v, inside(v, [(.80, .60), (.832, .568), (.846, .545), (.853, .50), (1.1, .45), (1.1, .75), (.80, .75)])); clear(v, inside(v, [(.44, .336), (.55, .322), (.64, .335), (.69, .345), (.715, .325), (.76, .284), (.80, .245), (.80, .18), (.44, .18)]))
    w = R.views('stag')['left']; top = STAG_TOP if 'stag' in _done else 1.; m = inside(v, [(.292, .60), (.33, .618), (.40, .634), (.50, .615), (.55, .597), (.66, .60), (.725, .56), (.725, .45), (.735, .38), (.77, .275), (.745, .19), (.44, .19), (.385, .335), (.330, .40), (.280, .46), (.275, .55)]) & (W < np.interp(U, [.29, .33, .38, .45, .55, .70, .78], [.615, .622, .632, .614, .591, .604, .585])) & (W > np.interp(U, [.30, .38, .47, .55, .62, .69, .72, .76, .80], [.32, .33, .327, .325, .333, .345, .322, .284, .24]))
    own = np.mean([v.rgb[v.mask & (np.hypot(U - a, W - b) < .03)].mean(0) for a, b in ((.79, .48), (.29, .41))], 0); y = int(w.h * (1 - .46 / top)); x = int(.55 / top * w.unit); VIA['left'] = Bend2([p[1] for p in STAGS.values()], [p[0] for p in STAGS.values()]); _fields.clear(); TONE.update(own=own, ref=w.rgb[y - 12:y + 12, x - 12:x + 12].mean((0, 1)), light=.75); lend(v, w, m, (1 / top, 1 / top), (0, 0), 10); VIA.clear(); TONE.clear(); _fields.clear()
    V['left'] = v = cropped(v, PERYTON_TOP); V['right'] = R.View('right', v.rgb[:, ::-1].copy(), v.mask[:, ::-1].copy())
    for n in ('front', 'back'):
        f = V[n]; U, W = field(f); mid = f.w / f.unit / 2; clear(f, np.abs(U - mid) > np.interp(W, [0, .30, .40, .45, .50, .55, .60, .63, .742, .752, .815, .82], [.098, .100, .116, .118, .112, .098, .078, .068, .068, .15, .15, .15])); clear(f, W > np.interp(np.abs(U - mid), [0, .034, .050, .060, .10, .14, .16], [.792, .792, .775, .775, .800, .812, .812])); V[n] = cropped(f, PERYTON_TOP)
    f = V['back']; U, W = field(f); mid = f.w / f.unit / 2; heal(f, (np.abs(U - mid) < .035) & (W > .48 / PERYTON_TOP) & (W < .66 / PERYTON_TOP), (.08, 0))
    t = V['top']; U, W = field(t); mid = t.w / t.unit / 2; on = (np.abs(U - mid) < .04) & (W > .2) & (W < .5); plain = t.rgb[on].mean(0); clear(t, np.abs(U - mid) > np.interp(W, [0, .1, .16, .60, .70, .80, .82, .90, 1], [.03, .06, .10, .10, .07, .06, .11, .05, .035])); m = t.mask & (W > .10) & (W < .93); t.rgb = t.rgb.copy(); g = np.random.RandomState(4).normal(size=(t.h, t.w)); g = (g + np.roll(g, 1, 0) + np.roll(g, 2, 0) + np.roll(g, 3, 0)) / 4; t.rgb[m] = np.clip(plain * (1 - .14 * np.exp(-((U - mid) / .02) ** 2) + .05 * g)[m][:, None], 0, 1)
KINDS = dict(horse=horse, stag=stag, pony=PONY, mule=MULE, peryton=peryton)
_done = set()
def bare(kind):
    if kind in _done: return R.views(kind)
    import tempfile; _done.add(kind); V = R.views(kind); f = os.path.join(tempfile.gettempdir(), f'nt_bare_{kind}_{int(os.path.getmtime(os.path.abspath(__file__)))}.npz') # it takes half a minute: kept until this file changes
    if os.path.exists(f):
        d = np.load(f)
        for n in V: V[n] = R.View(n, d[n + '_c'], d[n + '_m'])
    else:
        KINDS[kind](V, R.views('centaur'))
        for v in V.values(): v.mask = R.grow_mask(R.grow_mask(v.mask, -2), 1) # without crumbs and pale rims
        np.savez(f, **{n + '_c': v.rgb for n, v in V.items()}, **{n + '_m': v.mask for n, v in V.items()})
    return V

if __name__ == '__main__' and ARGS:
    if ARGS[0] == 'show':
        V = bare(ARGS[1]); h = 620; tiles = [np.pad(R.resize(np.where(V[n].mask[..., None], V[n].rgb, (.8, .9, 1.)).astype(np.float32), h, max(1, int(V[n].w * h / V[n].h))), ((0, 0), (0, 12), (0, 0)), constant_values=1) for n in ('left', 'front', 'back', 'top')]; R.write_image(ARGS[2], np.concatenate(tiles, 1))
    else: bare(ARGS[0]); import runpy; runpy.run_path(os.path.join(HERE, 'SculptView.py'), run_name='__main__')
