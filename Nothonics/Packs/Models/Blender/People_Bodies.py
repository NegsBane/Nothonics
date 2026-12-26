"""People: bodies in smallclothes, cut into BodyTorso, BodyArms, BodyLegs and BodyFeet, and hands. bl.sh People_Bodies.py [M] [F] [hands]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleBody import *

def cut_body(sex):
    reset(); F = sex == 'F'; c = body(sex); lo, hi = (-.72, -.22, -.01), (.72, .26, 1.62)
    high = surface(c, (-.72, -.20, -.02), (.72, .24, 1.62), .0075, fine=0); high.name = 'high'
    o = low(high, 7200, sym=True); bpy.data.objects.remove(high); V, T = arrays(o); W = relax(o, weigh(V), 8); N = np.concatenate([c.grad(V, .003), W], 1); bpy.data.objects.remove(o)
    # The lines where the parts meet
    arm = lambda P: np.maximum(*[-into(s, P)[:, 2] - .035 + .0 * P[:, 0] - 10 * ((np.sign(x) * P[:, 0] < .1) | (P[:, 2] < .95)) for s, x in (('shoulder.l', -1), ('shoulder.r', 1))])
    wrist = lambda P: np.maximum(*[-into(s, P)[:, 2] + .018 - 10 * (np.sign(x) * P[:, 0] < .3) for s, x in (('wrist.l', -1), ('wrist.r', 1))])
    leg = lambda P: np.maximum(*[-into(s, P)[:, 2] - .115 - 10 * (np.sign(x) * P[:, 0] < -.002) for s, x in (('thigh.l', -1), ('thigh.r', 1))])
    ankle = lambda P: np.maximum(*[-into(s, P)[:, 2] + .035 for s in ('ankle.l', 'ankle.r')]) - 10 * (P[:, 2] > .3)
    P = V; parts = {}
    def off(V, T, N, f): V, T, fv, up, N = split(V, T, f(V), N); a = tidy(V, T[up], N); b = tidy(V, T[~up], N); return a, b
    armP, rest = off(V, T, N, arm); hand_, armP = off(*armP, wrist); legP, torso = off(*rest, leg); footP, legP = off(*legP, ankle); torso = off(*torso, lambda P: -neck_line(P, -.012))[0]
    objs = []; weights = {}
    for n, (v, t, nn) in (('BodyTorso', torso), ('BodyArms', armP), ('BodyLegs', legP), ('BodyFeet', footP)):
        q = build(n, v, t, 'Skin@skin'); g = nn[:, :3] / np.linalg.norm(nn[:, :3], axis=1, keepdims=True); tuck = np.maximum(2.6 * smooth(neck_line(v), -.025, -.012), smooth(-into('wrist.r', np.stack([np.abs(v[:, 0]), v[:, 1], v[:, 2]], 1))[:, 2], -.030, -.021) * (np.abs(v[:, 0]) > .5)); put(q, v - g * (.0012 * tuck)[:, None]); set_normals(q, g); wrap_uv(q); weights[n] = nn[:, 3:]; objs.append(q)
    # Smallclothes: a second skin with folds and a hem
    def cloth(name, keep, off_, thick=.004, folds=lambda P: 0):
        cc = body(sex); f = lambda P: cc(P) - off_ - folds(P); h = surface(f, (-.30, -.20, .70), (.30, .22, 1.50), .006); h = trim_to(h, *keep); l = low(h, 800, name=name); bpy.data.objects.remove(h); l = rim(l, thick, .02); l.data.materials.append(mat('Linen')); return wrap_uv(l)
    gather = lambda P: .0016 * np.sin(np.arctan2(P[:, 0], P[:, 1]) * 26 + 2 * noise(P * 14, 3)) * smooth(np.abs(P[:, 2] - .99), .05, .0) + .002 * fbm(P * 22, 2, 5)
    hem = lambda P: np.minimum(*[into(s, P)[:, 2] + .150 + .004 * noise(P * 20, 2) + 10 * (np.sign(x) * P[:, 0] < 0) for s, x in (('thigh.l', -1), ('thigh.r', 1))])
    small = [cloth('Trunks', [lambda P: 1.012 - P[:, 2] + .006 * np.cos(P[:, 0] * 9), hem], .0035, folds=gather)]
    if F: small.append(cloth('Band', [lambda P: 1.392 - P[:, 2] - .25 * np.abs(P[:, 0]) * 0, lambda P: P[:, 2] - 1.235, lambda P: .172 - np.abs(P[:, 0])], .0035, folds=lambda P: .0012 * np.sin(P[:, 2] * 420 + 5 * noise(P * 9, 4)) + .0015 * fbm(P * 20, 2, 5)))
    seat = objs[0]; skin(seat, W=weights['BodyTorso'], soften_=0); [skin(q, soften_=5) for q in small]; cover = join([seat, *small], 'BodyTorso'); objs[0] = cover
    for o in objs[1:]: skin(o, W=weights[o.name], soften_=0)
    ship(f'Body{sex}_1', objs, floor=.55)
def hands(sex, pose_):
    reset(); F = sex == 'F'; c = hand(pose_, F); o_, r = FRAME['wrist.r']; L = lambda P: c(o_ + P @ r.T)
    h = surface(L, (-.09, -.07, -.21), (.05, .10, .065), .0022); put(h, at('wrist.r', co(h))); h = trim_to(h, lambda P: .030 - into('wrist.r', P)[:, 2])
    l = low(h, 1350, name='HandR'); bpy.data.objects.remove(h); set_normals(l, c.grad(co(l), .0012)); W = into('wrist.r', co(l))
    bend = relax(l, np.clip(nrm(l) @ np.array([0, 0, 0.]) + 0, 0, 1), 1); paint(l, np.stack([np.ones(len(W)), 1 - .10 * smooth(-W[:, 2], .07, .10), 1 - .12 * smooth(-W[:, 2], .07, .10)], 1))
    l.data.materials.append(mat('Skin@skin')); wrap_uv(l); m = copy(l); c2 = co(m); c2[:, 0] *= -1; put(m, c2); m.data.flip_normals(); m.name = 'HandL'; p = c.grad(co(l), .0012); set_normals(m, p * [-1, 1, 1])
    for o in (l, m): skin(o)
    ship(f'Hands{pose_}{sex}_1', [join([l, m], 'BodyHands')], floor=.4, reach=.05)
if __name__ == '__main__':
    for a in ARGS or ['M', 'F', 'hands']:
        if a == 'hands': [hands(s, p) for s in 'MF' for p in ('Fist', 'Open')]
        else: cut_body(a)
