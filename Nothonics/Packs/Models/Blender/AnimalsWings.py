"""Wings of skin after the sheet's view from above, on the bones w?.in and w?.out. They lie spread out; the game folds them back (about 78 degrees), so what is behind the arm follows the
body too, and the skin closes like a fan instead of cutting through the back. The picture of the skin is the sheet's own (web), seen from above."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

def web(kind, name, box, size=(512, 384), high=.80, top=2.2, q=82):
    """The picture of a right wing: the part box = (u0, v0, u1, v1) of the sheet's view from above, its paper filled with skin."""
    v = R.view(kind, 'top'); u0, v0, u1, v1 = box; W, H = size; x = (u0 + (np.arange(W) + .5) / W * (u1 - u0)) * v.unit; y = v.h - 1 - (v1 - (np.arange(H) + .5) / H * (v1 - v0)) * v.unit; p = 60; m = np.pad(v.mask, p); a = R.linear(R.fill_out(np.pad(v.rgb, ((p, p), (p, p), (0, 0))), m, 200, 2)); s = R.Fit.__new__(R.Fit); s.rgb = a; crisp(s, .5); a = s.rgb
    X, Y = np.meshgrid(np.clip(x + p, 0, a.shape[1] - 2), np.clip(y + p, 0, a.shape[0] - 2)); xi, yi = X.astype(int), Y.astype(int); fx, fy = (X - xi)[..., None], (Y - yi)[..., None]; C = (a[yi, xi] * (1 - fx) + a[yi, xi + 1] * fx) * (1 - fy) + (a[yi + 1, xi] * (1 - fx) + a[yi + 1, xi + 1] * fx) * fy; on = m[yi, xi]
    ref = np.percentile(C[on], 75, 0); C = pale(C.reshape(-1, 3), ref, high, top).reshape(H, W, 3); d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); img = R.srgb(C); kb = R.save_picture(d, 'Color', img, q=q); g = img.mean(2); gy, gx = np.gradient(g); n = np.stack([-gx * 5, gy * 5, np.ones_like(gx)], 2); n = n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5; kb += R.save_picture(d, 'Normal', R.resize(n.astype(np.float32), H // 2, W // 2), True, 76)
    json.dump({'meters': 1, 'tintable': True, 'doubleSided': True}, open(os.path.join(d, 'material.json'), 'w'), indent=1); print(f'## {name}: {W} x {H}, {kb} KB; as a tint #' + ''.join('%02x' % int(min(1, x) * 255) for x in R.srgb(ref / high)))
def soft_line(P, n):
    c = np.array([tuple(q) for q in curve(P, 6)]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1))]); return np.stack([np.interp(np.linspace(0, s[-1], n), s, c[:, j]) for j in range(3)], 1)
class Wing:
    """at(u, v, z): a place of the sheet's top view and a height, in meters. arm: (u, v, z, r) from the shoulder to the wrist; fingers: lists of the same, from the wrist to the tip, the first is the foremost;
    side: along the body, from the shoulder backwards; box: as for web. skin: the material of the arm and places (U) for it, or None for that of the web."""
    def __init__(s, b, at, box, mat, bone_mat, bone_uv, back=.55, reach=1.25, node='Wings'):
        s.b, s.at, s.box, s.mat, s.bone_mat, s.bone_uv, s.back, s.reach, s.node = b, at, box, mat, bone_mat, bone_uv, back, reach, node
    def uv(s, V):
        o = s.at(0, 0, 0); ex, ey = s.at(1, 0, 0) - o, s.at(0, 1, 0) - o; u = (V[:, 0] - o[0]) / ex[0]; v = (V[:, 1] - o[1]) / ey[1]; u0, v0, u1, v1 = s.box; return np.stack([np.clip((u - u0) / (u1 - u0), .004, .996), np.clip((v - v0) / (v1 - v0), .004, .996)], 1)
    def weights(s, V):
        b = s.b; x = np.abs(V[:, 0]); a, o = b.p('wr.in'), b.p('wr.out'); t = smooth(x, o[0] - .12, o[0] + .12); lead = np.interp(x, s.lead[:, 0], s.lead[:, 1]); far = np.maximum(lead - V[:, 1], 0); k = s.back * smooth(far, .02, s.reach) * (1 - .8 * smooth(x, o[0] + .1, s.lead[-1, 0])); k = np.maximum(k, 1 - smooth(x, a[0] - .02, a[0] + .20)); w = np.zeros((len(V), len(b.at))); return w, t, k
    def put(s, V, F, mat, uv, N=None, color=(1, 1, 1), ao=False):
        V = np.array(V, float); F = np.array(F); w, t, k = s.weights(V)
        for c, m in (('r', 1), ('l', -1)):
            W = w.copy(); W[:, s.b.id[f'w{c}.out']] = t * (1 - k); W[:, s.b.id[f'w{c}.in']] = (1 - t) * (1 - k); W[:, 0] += k; s.b.bit(V * (m, 1, 1), F if m > 0 else F[:, ::-1], mat, None, color, uv, None if N is None else np.array(N) * (m, 1, 1), s.node, W, ao=ao)
    def tube(s, P, r, sides, mat, uv=None):
        P = np.concatenate([[P[0] - unit(P[1] - P[0]) * r[0] * .5], P, [P[-1] + unit(P[-1] - P[-2]) * r[-1] * .7]]); r = np.concatenate([[r[0] * .1], r, [r[-1] * .1]]) # closed at both ends
        T = unit(np.gradient(P, axis=0)); V = []; N = []; UV = []; run = 0.; up = np.array((0, 0, 1.))
        for i in range(len(P)):
            u = unit(np.cross(T[i], up)); w = np.cross(u, T[i]); run += np.linalg.norm(P[i] - P[i - 1]) if i else 0
            for j in range(sides + 1): a = j / sides * math.tau; q = u * math.cos(a) + w * math.sin(a); V.append(P[i] + q * r[i]); N.append(q); UV.append((j / sides, run))
        k = sides + 1; F = [q for i in range(len(P) - 1) for j in range(sides) for a in [i * k + j] for q in ((a, a + k + 1, a + 1), (a, a + k, a + k + 1))]; V = np.array(V); s.put(V, F, mat, s.uv(V) if uv is None else uv(np.array(UV), run), N, (1,) * 3, True)
    def skin(s, G):
        """A net of points G (rows x columns x 3)."""
        n, m = G.shape[:2]; V = G.reshape(-1, 3); F = np.array([q for i in range(n - 1) for j in range(m - 1) for a in [i * m + j] for q in ((a, a + m, a + m + 1), (a, a + m + 1, a + 1))]); c = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
        if c[:, 2].sum() < 0: F = F[:, ::-1]; c = -c
        N = unit(np.stack([np.bincount(F.ravel(), np.repeat(c[:, j], 3), len(V)) for j in range(3)], 1) + (0, 0, 1e-6)); s.put(V, F, s.mat, s.uv(V), N)
    def make(s, arm, fingers, side, front, claws=(), scallop=.22, first=.55, sag=.03, trail=None):
        A = np.array([(*s.at(u, v, z), r) for u, v, z, r in arm]); Fs = [np.array([(*s.at(u, v, z), r) for u, v, z, r in f]) for f in fingers]; f0 = Fs[0]; s.lead = np.concatenate([A[:, :3], f0[1:, :3]]); s.lead = s.lead[np.argsort(s.lead[:, 0])]; wrist = A[-1, :3]
        a = soft_line(A[:, :3], 9); s.tube(a, np.interp(np.linspace(0, 1, 9), np.linspace(0, 1, len(A)), A[:, 3]), 8, s.bone_mat, s.bone_uv); L = [soft_line(np.concatenate([[wrist], f[:, :3]]), 9) for f in Fs]
        for f, l in zip(Fs, L):
            r = np.interp(np.linspace(0, 1, 9), np.linspace(0, 1, len(f) + 1), [f[0, 3] * 1.15, *f[:, 3]]); s.tube(l + (0, 0, .004), r, 6, s.mat); d = unit(l[-1] - l[-2]); s.claw(l[-1] - d * .02, d, r[-1] * 1.25, .11)
        for p, d, r, l in claws: s.claw(s.at(*p), unit(np.array(d, float)), r, l)
        for i in range(len(L) - 1): # between two fingers
            P, Q = L[i], L[i + 1]; q = first if i == 0 else 1.; ns, nt = 7, 7; G = np.zeros((ns, nt, 3)); tP = np.linspace(0, 1, 9)
            for a_ in range(ns):
                v = a_ / (ns - 1); bow = 4 * v * (1 - v)
                for c in range(nt): t = c / (nt - 1) * (1 - scallop * bow ** .8) * .97; p = np.array([np.interp(t, tP, P[:, j]) for j in range(3)]); e = np.array([np.interp(t * q, tP, Q[:, j]) for j in range(3)]); G[a_, c] = p * (1 - v) + e * v - np.array((0, 0, sag * bow * t))
            s.skin(G)
        # from the last finger to the body: between the arm, the finger, the body and a hanging edge
        n, m = 9, 7; u_ = np.linspace(0, 1, n)[:, None]; lead = soft_line(A[::-1, :3], n); fin = soft_line(L[-1][:8], m); S = np.array([s.at(*p) for p in side]); body = soft_line(S, m); edge = soft_line(np.array([L[-1][7], *[s.at(*p) for p in trail], S[-1]]), n); G = np.zeros((n, m, 3))
        for i in range(n):
            u = i / (n - 1)
            for k in range(m): v = k / (m - 1); G[i, k] = lead[i] * (1 - v) + edge[i] * v + fin[k] * (1 - u) + body[k] * u - (lead[0] * (1 - u) * (1 - v) + lead[-1] * u * (1 - v) + edge[0] * (1 - u) * v + edge[-1] * u * v)
        s.skin(G); lead = soft_line(A[:, :3], 8); fr = soft_line(np.array([s.at(*p) for p in front]), 8); s.skin(np.stack([lead * (1 - t) + fr * t for t in np.linspace(0, 1, 4)], 1))
    def claw(s, p, d, r, l):
        P = np.array([p, p + d * l * .5 + (0, 0, -.004), p + d * l * .85 - (0, 0, l * .16), p + d * l - (0, 0, l * .32)]); n = 5; T = unit(np.gradient(P, axis=0)); V = []; N = []; UV = []
        for i, k in enumerate((1., .8, .5, .06)):
            u = unit(np.cross(T[i], (0, 0, 1.))); w = np.cross(u, T[i])
            for j in range(n + 1): a = j / n * math.tau; q = u * math.cos(a) + w * math.sin(a); V.append(P[i] + q * r * k); N.append(q); UV.append((j / n * r * k * 6.3, i * l / 3))
        F = [q for i in range(3) for j in range(n) for a in [i * (n + 1) + j] for q in ((a, a + n + 2, a + 1), (a, a + n + 1, a + n + 2))]; s.put(V, F, 'Horn', np.array(UV), N, (.42, .34, .27), True)
