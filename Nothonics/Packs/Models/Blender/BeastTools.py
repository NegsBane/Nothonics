"""Tools for animals: soft shapes around the bones that the game moves, made into one skin, with fur, eyes, teeth and hooves.

Axes as in the kit (z up), but animals look along +y, so that they fit the bones of the game. x > 0 is their right side.
The bones are the same as those of Breeder::beast in Modules/Characters/Source/CreatureShapes.cpp.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import struct, openvdb, time
from mathutils.kdtree import KDTree

# leg, body, chest, length, neck, rise, skull, muzzle, wide, tip, limb, hoofs, beak
BREEDS = {
    'wolf': (.62, .16, .2, .85, .26, .6, .112, .16, .068, .042, .042, 0, 0), 'bear': (.52, .33, .33, .70, .23, .1, .16, .15, .088, .06, .10, 0, 0), 'boar': (.48, .23, .27, .85, .18, .0, .145, .22, .095, .062, .05, 1, 0),
    'rat': (.27, .15, .14, .62, .13, .15, .095, .13, .055, .022, .028, 0, 0), 'cat': (.64, .15, .185, .95, .24, .5, .11, .065, .062, .045, .046, 0, 0),
    'lion': (.7, .19, .25, .90, .30, .5, .145, .12, .082, .062, .062, 0, 0), 'eagle': (.7, .18, .23, 1.0, .32, .9, .12, .13, .055, .012, .055, 0, 1), 'lizard': (.5, .22, .24, 1.1, .42, .7, .128, .24, .085, .05, .066, 0, 0),
    'toad': (.24, .29, .29, .6, .06, .4, .22, .1, .17, .13, .055, 0, 0), 'bug': (.45, .24, .2, .8, .12, .2, .14, .05, .05, .03, .03, 0, 0), 'centaur': (.98, .21, .23, 1.15, .2, 1.2, .1, .0, .05, .05, .045, 1, 0),
    'horse': (.98, .21, .23, 1.15, .58, .95, .098, .27, .08, .052, .045, 1, 0), 'croc': (.36, .21, .18, .63, .23, .1, .12, .30, .09, .048, .05, 0, 0), 'stag': (.72, .22, .25, .81, .508, .808, .09, .19, .06, .036, .034, 1, 0),
    'elephant': (1.0, .4, .42, 1.2, .16, .35, .26, .05, .16, .14, .13, 1, 0), 'rhino': (.62, .32, .34, 1.2, .2, -.1, .18, .27, .13, .095, .1, 1, 0), 'fox': (.44, .115, .135, .62, .18, .5, .085, .13, .05, .02, .03, 0, 0),
    'ape': (.6, .21, .27, .7, .14, .6, .15, .07, .085, .075, .068, 0, 0), 'tortoise': (.24, .24, .24, .75, .24, .35, .1, .07, .075, .05, .065, 0, 1), 'hare': (.33, .14, .135, .5, .11, .8, .095, .07, .052, .035, .034, 0, 0),
    'seal': (.14, .2, .22, 1.05, .2, .8, .12, .09, .065, .05, .045, 0, 0), 'man': (.7, .19, .25, 1.05, .22, .9, .125, .0, .05, .05, .062, 0, 0)}
# Scaly beasts are built in more ways than their heads say, as Build in CreatureShapes.cpp (the same numbers): a lizard that stands
# up on its legs (not squat: a drake, a dragon, a hydra) has a row of its own, a long tail and wide wings; one that lies low
# sprawls, as a crocodile does. tail: how long a long tail is, in trunks; sprawl: how far the feet stand out beside the hips, m;
# span: of the wings, in trunks; drop, sinks: the line of the tail, if it has one of its own.
UPRIGHT = (.48, .26, .27, .70, .44, 1.1, .128, .24, .085, .05, .07, 0, 0)
def build(head, squat=False, longNeck=False):
    if head == 'croc': return dict(row=BREEDS[head], upright=False, tail=2.37, sprawl=.22, span=1.25, drop=-.6, sinks=-.42)
    if head == 'lizard' and not squat: return dict(row=UPRIGHT, upright=True, tail=1.5, sprawl=0., span=2., drop=-.45, sinks=.058)
    if head == 'lizard' and not longNeck: return dict(row=BREEDS[head], upright=False, tail=1., sprawl=.16, span=1.25)
    return dict(row=BREEDS[head], upright=False, tail=1., sprawl=0., span=1.25)
# Each kind has its own colors, times those of the game (white: as the game says). coat, light, mane …: the end of the material's name.
# A kind that is made after a sheet (BEASTS.md) says its colors itself, as b.hue = dict(coat=…), and is not looked up here.
HUES = {
    'Wolf': dict(coat=(.78, .88, 1.)), 'Wolf_2': dict(coat=(1., .84, .66)), 'Wolf_3': dict(coat=(1., .93, .80)), 'Wolf_4': dict(coat=(.52, .56, .64), light=(.62, .64, .68)), 'DireWolf': dict(coat=(.62, .68, .80), light=(.74, .76, .82), mane=(.7, .7, .8)), 'DireWolf_2': dict(coat=(.86, .74, .62), light=(.9, .82, .72)),
    'HellHound': dict(coat=(1., .66, .54), light=(.42, .22, .17), mane=(.5, .4, .4)), 'Cerberus': dict(coat=(.90, .66, .58), light=(.40, .24, .20), mane=(.5, .4, .4)), 'Dog_1': dict(coat=(1., .80, .58)), 'Dog_2': dict(coat=(1., .74, .46)), 'Dog_3': dict(coat=(.62, .60, .62)),
    'Fox': dict(coat=(1., .54, .27)), 'Fox_2': dict(coat=(1., .60, .34)), 'Fox_3': dict(coat=(.95, .46, .22)), 'Kitsune': dict(coat=(1., .72, .48)), 'Bear': dict(coat=(1., .76, .58), light=(.80, .62, .46)), 'Bear_2': dict(coat=(.58, .46, .40), light=(.62, .46, .34)), 'Bear_3': dict(coat=(1., .84, .62), light=(.86, .70, .52)),
    'Griffin': dict(coat=(1., .82, .54)), 'Lion': dict(coat=(1., .86, .58), light=(1., .92, .76), mane=(.92, .70, .50)), 'Lion_2': dict(coat=(1., .90, .68), light=(1., .94, .80), mane=(1., .78, .56)), 'Lion_3': dict(coat=(1., .80, .52), light=(.95, .84, .66), mane=(.36, .26, .22)),
    'Cat_1': dict(coat=(.62, .66, .74)), 'Cat_2': dict(coat=(.34, .33, .38), light=(.9, .9, .92)), 'Cat_3': dict(coat=(1., .72, .42)), 'Lynx': dict(coat=(1., .84, .62)), 'SabreCat': dict(coat=(1., .80, .54), light=(1., .92, .78)), 'Manticore': dict(coat=(1., .66, .48), light=(1., .84, .68), mane=(.62, .44, .36)), 'Chimera': dict(coat=(1., .82, .56), mane=(.72, .52, .40)),
    'Sphinx': dict(coat=(1., .86, .62)), 'Lamassu': dict(coat=(1., .92, .78)), 'Boar': dict(coat=(.84, .70, .60), spines=(.6, .5, .46)), 'Pig': dict(coat=(1., .74, .66)), 'Cow_1': dict(coat=(1., .66, .42)), 'Cow_2': dict(coat=(1., .58, .30)), 'Cow_3': dict(coat=(.34, .30, .30)), 'Bull_1': dict(coat=(.42, .34, .32), light=(.70, .60, .50)), 'Bull_2': dict(coat=(1., .60, .38)), 'Bull_3': dict(coat=(.62, .56, .54)),
    'Sheep': dict(coat=(.92, .80, .68)), 'Sheep_2': dict(coat=(.32, .29, .28), light=(1., .97, .90)), 'Sheep_3': dict(coat=(.70, .54, .42), light=(.70, .56, .44)), 'Horse_2': dict(coat=(.46, .40, .38)), 'Horse_3': dict(coat=(.90, .92, 1.)), 'Horse_4': dict(coat=(1., .86, .62)), 'Horse_5': dict(coat=(.78, .74, .74)), 'Pony_2': dict(coat=(.62, .52, .48)), 'Pony_3': dict(coat=(1., .86, .66)), 'Mule_1': dict(coat=(.78, .76, .78)), 'Centaur_2': dict(coat=(.56, .48, .46)), 'Centaur_3': dict(coat=(1., .90, .78)), 'Goat_1': dict(coat=(.92, .82, .70)), 'Goat_2': dict(coat=(1., .74, .48)), 'Goat_3': dict(coat=(.46, .42, .42)), 'Stag': dict(coat=(1., .62, .38), light=(1., .93, .82)), 'Stag_2': dict(coat=(.92, .56, .36), light=(1., .9, .78)), 'Stag_3': dict(coat=(1., .72, .46)), 'Peryton': dict(coat=(.92, .96, 1.)),
    'Elephant': dict(coat=(.80, .86, .94)), 'Mammoth': dict(coat=(1., .70, .50)), 'Mammoth_2': dict(coat=(.66, .48, .38)), 'Rhino': dict(coat=(.88, .88, .92)), 'Rat_1': dict(coat=(.84, .78, .74)), 'Rat_2': dict(coat=(.44, .42, .44), light=(.6, .58, .58)), 'Rat_3': dict(coat=(1., .78, .56)), 'Porcupine': dict(coat=(.74, .62, .54), light=(.86, .78, .7)),
    'Hare': dict(coat=(1., .82, .60)), 'Hare_2': dict(coat=(.86, .86, .90)), 'Hare_3': dict(coat=(1., .70, .44)), 'Jackalope': dict(coat=(1., .80, .58)), 'Ape': dict(coat=(1., .74, .54)), 'Ape_2': dict(coat=(.46, .44, .48)), 'Seal': dict(coat=(.70, .76, .84), light=(.86, .88, .9)), 'Seal_1': dict(coat=(.86, .68, .54), light=(.86, .78, .68)),
    'Toad': dict(coat=(.84, 1., .60)), 'Toad_2': dict(coat=(1., .78, .52)), 'Croc': dict(coat=(.78, 1., .66)), 'Croc_3': dict(coat=(.92, .92, .62)), 'Tortoise': dict(coat=(.92, .94, .72)), 'BugBeast': dict(coat=(.70, .84, .76)), 'BugBeast_2': dict(coat=(.62, .70, .92)), 'BugBeast_3': dict(coat=(1., .66, .48)),
    'Lizard_1': dict(coat=(.80, 1., .62)), 'Lizard_2': dict(coat=(1., .82, .50)), 'Lizard_3': dict(coat=(.60, .56, .60)), 'Drake_1': dict(coat=(1., .74, .54)), 'Drake_2': dict(coat=(.72, .92, .70)), 'Drake_3': dict(coat=(.82, .80, .90)), 'Hydra_2': dict(coat=(1., .92, .66)), 'Hydra_3': dict(coat=(.62, .70, .74)), 'LongNeck_1': dict(coat=(.80, .90, 1.)), 'LongNeck_2': dict(coat=(1., .84, .58)), 'LongNeck_3': dict(coat=(.70, .86, .62)),
    'Dragon_1': dict(coat=(1., .72, .60)), 'Dragon_2': dict(coat=(.40, .38, .44), light=(.80, .62, .50), wings=(.55, .50, .55), horn=(.62, .58, .56)), 'Dragon_3': dict(coat=(1., .93, .62), wings=(1., .86, .56)), 'Dragon_4': dict(coat=(.84, .92, .96), light=(.86, .90, .90), wings=(.80, .84, .86)),
}
KEYS = 'leg body chest length neck rise skull muzzle wide tip limb hoofs beak'.split()

def unit(v): v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def spin(turn):
    """Degrees about x, y, z, as a 3 x 3 matrix."""
    return np.array(Euler([math.radians(q) for q in turn]).to_matrix())
def table(t, v, n=120):
    """Soft values between stations, that do not swing over."""
    t = np.asarray(t, float); v = np.asarray(v, float); h = np.diff(t); d = np.diff(v) / h; m = np.zeros(len(t)); m[0], m[-1] = d[0], d[-1]
    for i in range(1, len(t) - 1):
        if d[i - 1] * d[i] > 0: a, b = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]; m[i] = (a + b) / (a / d[i - 1] + b / d[i])
    x = np.linspace(t[0], t[-1], n); i = np.clip(np.searchsorted(t, x, 'right') - 1, 0, len(h) - 1); s = (x - t[i]) / h[i]
    return x, (2 * s ** 3 - 3 * s * s + 1) * v[i] + (s ** 3 - 2 * s * s + s) * h[i] * m[i] + (3 * s * s - 2 * s ** 3) * v[i + 1] + (s ** 3 - s * s) * h[i] * m[i + 1]

class Beast:
    def __init__(s, head='wolf', tail='bushy', squat=False, longNeck=False, heads=1, tails=1, wings=False, tris=9000, vox=None, row=None, own=None):
        # row: how this kind is built, {leg, body, chest, length, neck, rise, skull, muzzle, limb, tail, sprawl, span, drop, sinks, hoofs: …} in meters (CreatureLook::Proportions):
        # what it names is taken instead of the numbers of its head, and goes into the file, so that the engine makes the same bones. All versions of a kind have the same.
        if own and row is None: row = dict(zip('leg body chest length neck rise skull muzzle limb tail sprawl span drop sinks hoofs seat dock hang ahead fan apart lift tiers raised wrist turns out low'.split(), own)) # as a finished file says it
        s.words = {k: v for k, v in dict(plan='beast', head=head, tail=tail, squat=squat, longNeck=longNeck, heads=heads, tails=tails, wings=wings).items() if v is True or v not in (False, 1)}
        u = s.build = build(head, squat, longNeck); b = dict(zip(KEYS, u['row']))
        if squat: b['leg'] *= .62; b['body'] *= 1.1
        if longNeck: b['neck'] = max(b['neck'], .4) * 1.7; b['rise'] = max(b['rise'], .95)
        long_ = .12 / b['length'] if tail == 'stub' else u['tail'] if tail in ('lizard', 'spiked', 'serpent', 'sting') else .6; s.own = row is not None
        if s.own:
            u = s.build = {**dict(drop=0., sinks=0.), **u, 'tail': long_, **{k: float(v) for k, v in row.items() if k not in KEYS}}; b.update({k: v for k, v in row.items() if k in KEYS}); s.words['own'] = [round(float(q), 4) for q in [b[k] for k in 'leg body chest length neck rise skull muzzle limb'.split()] + [u[k] for k in 'tail sprawl span drop sinks'.split()]] + [bool(b['hoofs'])] + ([round(float(u.get(k, dict(wrist=.8, turns=1.15).get(k, 0.))), 4) for k in ('seat', 'dock', 'hang', 'ahead', 'fan', 'apart', 'lift', 'tiers', 'raised', 'wrist', 'turns', 'out', 'low')[:13 if any(u.get(k) for k in ('raised', 'wrist', 'turns', 'out', 'low')) else 8 if any(u.get(k) for k in ('fan', 'apart', 'lift', 'tiers')) else 4 if u.get('hang') or u.get('ahead') else 2]] if any(u.get(k) for k in ('seat', 'dock', 'hang', 'ahead', 'fan', 'apart', 'lift', 'tiers', 'raised', 'wrist', 'turns', 'out', 'low')) else []) # seat: how much higher than usual a rider sits; dock: and the tail begins; hang: folded wings turn that far about their length (radians), ahead: and grow that much further ahead
        s.__dict__.update(b); s.kind = head; s.y = y = s.leg + s.body * .55; s.half = half = s.length / 2; s.at = []; s.parent = []; s.id = {}; man = head == 'centaur'
        s.joint('body', None, (0, 0, y)); s.heads = heads; s.tails = tails; s.wings = wings; s.aside = []
        for i in range(heads):
            o_ = u if s.own else {}; pl = i / (heads - 1) - .5 if heads > 1 else 0.; sp = pl * (o_.get('fan') or min(.55 * heads, 2.2)); up = s.rise + ((.25 + o_.get('lift', 0.)) * (i % 2) if heads > 2 else 0); # fan, apart, lift: how far several heads look apart in all (radians), how much further out the outer necks begin, how much more every second one rises
            n = 3 if s.neck > .4 or man else 2; L = .62 if man else s.neck; s.aside.append(sp)
            way = np.array([0, 0, 1.]) if man else np.array([math.sin(sp) * math.cos(up), math.cos(sp) * math.cos(up), math.sin(up)]); root = np.array([math.sin(sp) * s.chest * .55 + 2 * pl * o_.get('apart', 0.), half + s.chest * .12, y + s.chest * .45]); p = 'body'; s.necks = n
            for k in range(n + 1): q = f'n{i}.{k}' if k < n else f'head{i}'; s.joint(q, p, root + way * L * k / n); p = q
            if head not in ('man', 'centaur', 'bug') and not s.beak: s.joint(f'jaw{i}', p, s.p(p) + (0, .15 * s.skull, -.42 * s.skull))
        for m, c in ((-1, 'l'), (1, 'r')):
            w = s.body * .62 + s.limb * .4; bow = .03 if s.hoofs else .05; f = w + u['sprawl']; o = w + (u['sprawl'] * .8 if u['sprawl'] else .09 if squat or s.leg < .3 else .01) # the hips under the trunk, the feet out beside it if it sprawls
            s.joint(f'F{c}.hip', 'body', (m * w, half - .02, y - s.chest * .15)); s.joint(f'F{c}.knee', f'F{c}.hip', (m * o, half - bow, y * .5 + .02)); s.joint(f'F{c}.foot', f'F{c}.knee', (m * f, half + .02, s.limb * .7))
            s.joint(f'B{c}.hip', 'body', (m * w, -half + .02, y - s.body * .1)); s.joint(f'B{c}.knee', f'B{c}.hip', (m * o, -half + bow * .6 - .05, y * .5 + .03)); s.joint(f'B{c}.foot', f'B{c}.knee', (m * f, -half - .04, s.limb * .7))
        if tail != 'none':
            L = s.length * u['tail'] if s.own else .12 if tail == 'stub' else s.length * (u['tail'] if tail in ('lizard', 'spiked', 'serpent', 'sting') else .6); n = 2 if tail == 'stub' else 5
            for i in range(tails):
                ti = u.get('tiers', 0.) if s.own else 0.; rk = i - tails // 2; aw = min(abs(rk), 4); sp = ((i / (tails - 1) - .5) * 1.9 * (1 - ti) + ti * (0., .6, 1.15, .95, .3)[aw] * (1 if rk > 0 else -1)) if tails > 1 else 0.; way = unit((math.sin(sp), -math.cos(sp), .5 + ti * ((-.55, .95, .35, -.35, .15)[aw] - .5) if tails > 1 else u['drop'] if u.get('drop') else -.15 if head in ('croc', 'lizard') else -.45)); p = 'body'
                for k in range(n): t = k / (n - 1); q = f't{i}.{k}'; s.joint(q, p, np.array([0, -half - s.body * .45, y + s.body * .35 + (u.get('dock', 0.) if s.own else 0.)]) + way * L * t - (0, 0, (u['sinks'] if u.get('drop') else .12 * s.leg if head == 'lizard' else 0) * t * t)); p = q
        if wings:
            sp = s.length * u['span']; s.span = sp; ah, ou, lo = [u.get(k, 0.) if s.own else 0. for k in ('ahead', 'out', 'low')] # raised, wrist, turns: how folded wings are held (Creature.h); out, low: how much further out and lower they grow
            for m, c in ((-1, 'l'), (1, 'r')): s.joint(f'w{c}.in', 'body', (m * (s.body * .5 + ou), half * .45 + ah, y + s.chest * .75 - lo)); s.joint(f'w{c}.out', f'w{c}.in', (m * (s.body * .5 + ou + sp * .42), half * .45 + ah, y + s.chest * .75 - lo + .03))
        s.prims = []; s.bits = []; s.O = np.zeros(3); s.R = np.eye(3); s.S = 1.; s.i = 0; s.tris = tris; s.vox = vox; s.axes = {}; s.eyes = []; s.keep = []; s.tris = int(tris * .57)
    def joint(s, name, parent, at): s.id[name] = len(s.at); s.parent.append(-1 if parent is None else s.id[parent]); s.at.append(np.array(at, float))
    def p(s, name): return s.at[s.id[name]].copy()
    # ------------------------------------------------ where the next shapes go: a head of its own size and direction
    def frame(s, at=(0, 0, 0), yaw=0., pitch=0., scale=1.): s.O = np.array(at, float); s.R = spin((0, 0, -math.degrees(yaw))) @ spin((math.degrees(pitch), 0, 0)); s.S = scale
    def w(s, q): return s.O + (np.asarray(q, float) * s.S) @ s.R.T
    def d(s, q): return np.asarray(q, float) @ s.R.T
    def _add(s, mir, bone, **q):
        s.prims.append(dict(bone=bone, side=1, **q))
        if mir: s.prims.append(dict(bone=bone.replace('r.', 'l.'), side=-1, **q))
    def _q(s, k, op, reg, amp): return dict(k=k * s.S, op=op, reg=reg, amp=amp * s.S, O=s.O, R=s.R, S=s.S)
    def ball(s, bone, c, r, k=.03, turn=(0, 0, 0), mir=False, op='add', reg=None, amp=0.):
        r = np.array((r,) * 3 if isinstance(r, (int, float)) else r, float); s._add(mir, bone, kind=0, c=np.array(c, float), r=r, T=spin(turn) if np.ndim(turn) == 1 else np.array(turn), **s._q(k, op, reg, amp))
    def cone(s, bone, a, ra, b, rb, k=.03, belly=0., flat=None, mir=False, op='add', reg=None, amp=0.):
        """From a to b. belly: thicker in the middle, as muscles are. flat: (direction, thinner)."""
        s._add(mir, bone, kind=1, a=np.array(a, float), b=np.array(b, float), ra=ra, rb=rb, belly=belly, flat=flat and (unit(flat[0]), flat[1]), **s._q(k, op, reg, amp))
    def line(s, bone, pts, r, k=.03, **q):
        """A soft line of cones: tendons, ridges, wrinkles. r: one, or one for each point."""
        r = [r] * len(pts) if isinstance(r, (int, float)) else r
        for i in range(len(pts) - 1): s.cone(bone, pts[i], r[i], pts[i + 1], r[i + 1], k, **q)
    def loft(s, bone, rows, k=.03, op='add', reg=None, bones=None, square=2.):
        """Along y: rows of (y, top, bottom, half width[, where it is widest from the bottom: 0..1]). bones: [(y, bone) …] for the weights."""
        rows = sorted([tuple(r) + ((.5,) if len(r) < 5 else ()) for r in rows]); t = [r[0] for r in rows]; s._add(False, bone, kind=2, t=t, tab=[table(t, [r[i] for r in rows]) for i in (1, 2, 3, 4)], bones=bones, sq=square, **s._q(k, op, reg, 0.))
    # ------------------------------------------------ how far it is to a shape
    @staticmethod
    def dist(q, P):
        L = ((P - q['O']) @ q['R']) / q['S']
        if q['side'] < 0: L = L * (-1, 1, 1)
        if q['kind'] == 0:
            u = (L - q['c']) @ q['T']; k0 = np.sqrt(((u / q['r']) ** 2).sum(1)); k1 = np.sqrt(((u / q['r'] ** 2) ** 2).sum(1)); return q['S'] * np.where(k0 < 1e-6, -q['r'].min(), k0 * (k0 - 1) / np.maximum(k1, 1e-9))
        if q['kind'] == 1:
            a, b = q['a'], q['b']; u = L - a; f = 1.
            if q['flat']: n, f = q['flat']; g = 1 / f - 1; u = u + np.outer(u @ n * g, n); b = b + n * ((b - a) @ n * g)
            e = b - a; t = np.clip(u @ e / max(e @ e, 1e-9), 0, 1); return q['S'] * (np.linalg.norm(u - t[:, None] * e, axis=1) - (q['ra'] + (q['rb'] - q['ra']) * t + q['belly'] * 4 * t * (1 - t))) * (f + 1) / 2
        y = np.clip(L[:, 1], q['t'][0], q['t'][-1]); T, B, W, M = [np.interp(y, *q['tab'][i]) for i in range(4)]; m = B + (T - B) * M; rz = np.maximum(np.where(L[:, 2] > m, T - m, m - B), 1e-3); rx = np.maximum(W, 1e-3); u = np.abs(L[:, 0]) / rx; v = np.abs(L[:, 2] - m) / rz
        k0 = (u ** q['sq'] + v ** q['sq']) ** (1 / q['sq']); k1 = np.sqrt((u / rx) ** 2 + (v / rz) ** 2); d = np.where(k0 < 1e-6, -np.minimum(rx, rz), k0 * (k0 - 1) / np.maximum(k1, 1e-9)); o = L[:, 1] - y; return q['S'] * np.where(o == 0, d, np.sqrt(np.maximum(d, 0) ** 2 + o * o))
    @staticmethod
    def box(q):
        if q['kind'] == 0: c = q['c']; e = np.sqrt(((q['T'] * q['r']) ** 2).sum(1)); lo, hi = c - e, c + e
        elif q['kind'] == 1: r = max(q['ra'], q['rb']) + q['belly']; lo, hi = np.minimum(q['a'], q['b']) - r, np.maximum(q['a'], q['b']) + r
        else: w = max(q['tab'][2][1]); lo = np.array([-w, q['t'][0], min(q['tab'][1][1])]); hi = np.array([w, q['t'][-1], max(q['tab'][0][1])])
        c = np.array([(x, y, z) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])])
        if q['side'] < 0: c = c * (-1, 1, 1)
        c = q['O'] + (c * q['S']) @ q['R'].T; return c.min(0), c.max(0)
    @staticmethod
    def mix(q, f, d):
        k = max(q['k'], 1e-5); o = q['op']
        if o == 'add': h = np.maximum(k - np.abs(f - d), 0) / k; return np.minimum(f, d) - h * h * k / 4
        if o == 'cut': h = np.maximum(k - np.abs(f + d), 0) / k; return np.maximum(f, -d) + h * h * k / 4
        e = np.exp(-(np.maximum(d, 0) / k) ** 2) * q['amp']; return f + e if o == 'groove' else f - e # groove, ridge
    # ------------------------------------------------ the skin
    @staticmethod
    def surface(prims, vox):
        add = [q for q in prims if q['op'] == 'add']; B = [Beast.box(q) for q in add]; lo = np.min([b[0] for b in B], 0); hi = np.max([b[1] for b in B], 0); v = vox or max((hi - lo).max() / 300, .0035); lo = lo - 4 * v; hi = hi + 4 * v; lo[0] = 0
        n = np.ceil((hi - lo) / v).astype(int) + 1; G = np.full(n, 1., np.float32); ax = [lo[i] + v * np.arange(n[i]) for i in range(3)]
        for q in prims:
            a, b = Beast.box(q); m = (q['k'] * (1 if q['op'] in ('add', 'cut') else 2.2)) + 2 * v; i0 = np.clip(np.floor((a - m - lo) / v), 0, n).astype(int); i1 = np.clip(np.ceil((b + m - lo) / v) + 1, 0, n).astype(int)
            if (i1 <= i0).any(): continue
            g = np.meshgrid(*[ax[i][i0[i]:i1[i]] for i in range(3)], indexing='ij'); P = np.stack([x.ravel() for x in g], 1); c = tuple(slice(i0[i], i1[i]) for i in range(3)); G[c] = Beast.mix(q, G[c].ravel(), Beast.dist(q, P)).reshape(G[c].shape)
        G = np.concatenate([G[:0:-1], G]); g = openvdb.FloatGrid(1.); g.copyFromArray(np.clip(G, -4 * v, 4 * v).astype(np.float32)); p, f = g.convertToQuads(0.); p = p * v + (-(n[0] - 1) * v, lo[1], lo[2]); p = p.astype(float); return v, p, f
    def grow(s, rough=None):
        """One skin over all shapes. rough(points, normals): how much each point of the fine one moves out."""
        v, p, f = s.surface(s.prims, s.vox)
        o = new('fine', p[:0], []); me = bpy.data.meshes.new('fine'); me.from_pydata(p, [], f.tolist()); me.update(); o.data = me; N = nrm(o)
        if (N * (p - p.mean(0))).sum() < 0: me.flip_normals(); N = nrm(o)
        o = s.biggest(o); p = co(o); N = nrm(o)
        if rough: put(o, p + N * rough(p, N)[:, None]); p = co(o); N = nrm(o)
        s.cav = None; fine = BVHTree.FromPolygons([Vector(x) for x in p], [tuple(q.vertices) for q in o.data.polygons]); faces = np.array([tuple(q.vertices) for q in o.data.polygons]); s.fine_n = len(p)
        # hollows and ridges, from how the fine skin bends
        E = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 3]], faces[:, [3, 0]]]); s1 = s.blur(p, E, 6); bend = ((s1 - p) * N).sum(1) / v
        low = copy(o); g2 = low.vertex_groups.new(name='w') # heads keep more
        hb = [s.p(f'head{i}') for i in range(s.heads)]; w = np.zeros(len(p))
        for h in hb: w = np.maximum(w, 1 - smooth(np.linalg.norm(p - h, axis=1), *getattr(s, 'head_keep', (1.2 * s.skull, 2.6 * s.skull + s.muzzle)))) # head_keep: (from, to) in meters around the joint of a head, for one whose face lies far before it; add s.keep for the face
        for c, r, x in s.keep: w = np.maximum(w, x * (1 - smooth(np.linalg.norm(p - c, axis=1), r * .7, r)))
        for lv in range(10): 
            idx = np.where((w * 9.99).astype(int) == lv)[0]
            if len(idx): g2.add(idx.tolist(), 1 - .75 * lv / 9., 'REPLACE')
        low.data.calc_loop_triangles(); modify(low, 'DECIMATE', ratio=min(1., s.tris / len(low.data.loop_triangles)), use_collapse_triangulate=True, vertex_group='w', vertex_group_factor=1.)
        s.V = co(low); s.F = np.array([tuple(q.vertices) for q in low.data.polygons]); near = [fine.find_nearest(Vector(x)) for x in s.V]; fi = np.array([q[2] for q in near]); s.V = np.array([q[0] for q in near]); put(low, s.V)
        c4 = p[faces[fi]]; w4 = 1 / (np.linalg.norm(c4 - s.V[:, None], axis=2) + 1e-5); w4 /= w4.sum(1, keepdims=True); s.N = unit(unit((N[faces[fi]] * w4[..., None]).sum(1)) * .75 + nrm(low) * .25); s.bend = (bend[faces[fi]] * w4).sum(1)
        s.low = low; s.fine = o; s.find(); s.weigh(); s.color = np.ones((len(s.V), 3)); s.fmat = np.array(['FurShort@coat'] * len(s.F), dtype=object); return s
    def find(s): s.tree = BVHTree.FromPolygons([Vector(x) for x in s.V], [tuple(t) for t in s.F]); s.kd = KDTree(len(s.V)); [s.kd.insert(Vector(x), i) for i, x in enumerate(s.V)]; s.kd.balance()
    def region(s, f, mat=None, color=None, mix=None):
        """Where f > 0 (one number for each point, or a function of the beast) the skin gets this material and color. New points make the border clean. mix: multiplies instead."""
        f = np.array(f(s) if callable(f) else f, float); f[np.abs(f) < 1e-9] = 1e-9; F = s.F; lim = .16
        for a, b in ((0, 1), (1, 2), (2, 0)): # no slivers: points near the border move onto it
            i, j = F[:, a], F[:, b]; m = f[i] * f[j] < 0; t = np.abs(f[i[m]]) / (np.abs(f[i[m]]) + np.abs(f[j[m]])); near = np.where(t < lim, i[m], np.where(t > 1 - lim, j[m], -1)); near = near[near >= 0]; f[near] = 0
        cut = {}; V, N, W, C, D, B = [list(x) for x in (s.V, s.N, s.W, s.color, s.reg, s.bend)]; out = []; ms = []; hit = np.zeros(len(F), bool); sg = np.sign(f[F]); mixed = (sg.max(1) > 0) & (sg.min(1) < 0); keep = ~mixed; g = list(f)
        def mid(a, b):
            k = (min(a, b), max(a, b))
            if k not in cut:
                t = f[k[0]] / (f[k[0]] - f[k[1]]); cut[k] = len(V); a, b = k; u = 1 - t; V.append(s.V[a] * u + s.V[b] * t); N.append(unit(s.N[a] * u + s.N[b] * t)); W.append(s.W[a] * u + s.W[b] * t); C.append(s.color[a] * u + s.color[b] * t); D.append(s.reg[a if u > .5 else b]); B.append(s.bend[a] * u + s.bend[b] * t); g.append(0.)
            return cut[k]
        for q in np.where(mixed)[0]:
            t = F[q]; P = []; M = []
            for i in range(3):
                a, b = t[i], t[(i + 1) % 3]
                if f[a] >= 0: P.append(a)
                if f[a] <= 0: M.append(a)
                if f[a] * f[b] < 0: k = mid(a, b); P.append(k); M.append(k)
            for L, on_ in ((P, True), (M, False)):
                for i in range(1, len(L) - 1): out.append((L[0], L[i], L[i + 1])); ms.append((q, on_))
        yes = np.concatenate([sg[keep].sum(1) > 0, np.array([m[1] for m in ms], bool)]); fm = np.concatenate([s.fmat[keep], s.fmat[[m[0] for m in ms]] if ms else s.fmat[:0]]); s.F = np.concatenate([F[keep], np.array(out, int).reshape(-1, 3)]); s.fmat = fm; s.V, s.N, s.W, s.color, s.reg, s.bend = np.array(V), np.array(N), np.array(W), np.array(C), np.array(D), np.array(B); g = np.array(g)
        if mat: s.fmat[yes] = mat
        v = np.unique(s.F[yes]) if yes.any() else np.zeros(0, int)
        if color is not None: c = np.array(color(s.V[v], s.N[v]) if callable(color) else color, float); s.color[v] = c if c.ndim != 1 or len(c) == 3 else c[:, None]
        if mix is not None: s.color[g >= 0] *= mix
        s.dirty = True; return v
    def soft(s, times=8):
        """The directions of the skin without its small bumps: for borders between colors."""
        return unit(s.blur(s.N, np.concatenate([s.F[:, [0, 1]], s.F[:, [1, 2]], s.F[:, [2, 0]]]), times))
    @staticmethod
    def blur(x, E, times):
        n = len(x); c = np.bincount(E.ravel(), minlength=n)[:, None]
        for _ in range(times): x = np.stack([np.bincount(E[:, 0], x[E[:, 1], j], n) + np.bincount(E[:, 1], x[E[:, 0], j], n) for j in range(x.shape[1])], 1) / np.maximum(c, 1)
        return x
    @staticmethod
    def biggest(o):
        """Without crumbs that float."""
        bm = bmesh.new(); bm.from_mesh(o.data); seen = set(); parts = []
        for v in bm.verts:
            if v.index in seen: continue
            st = [v]; seen.add(v.index); q = []
            while st:
                a = st.pop(); q.append(a)
                for e in a.link_edges:
                    b = e.other_vert(a)
                    if b.index not in seen: seen.add(b.index); st.append(b)
            parts.append(q)
        parts.sort(key=len); bmesh.ops.delete(bm, geom=[v for q in parts[:-1] for v in q], context='VERTS'); bm.to_mesh(o.data); bm.free(); o.data.update(); return o
    def weigh(s, soft=None, times=5):
        """Each point follows the bones whose shapes are near."""
        n = len(s.at); D = np.full((len(s.V), n), 9.); R = {}; soft = soft or .17 * s.body
        for q in s.prims:
            if q['op'] != 'add': continue
            d = s.dist(q, s.V)
            if q['kind'] == 2 and q.get('bones'):
                y = ((s.V - q['O']) @ q['R'] / q['S'])[:, 1]; ys = [b[0] for b in q['bones']]
                for i, (c, b) in enumerate(q['bones']): j = s.id[b]; tri = np.interp(y, ys, np.eye(len(ys))[i]); D[:, j] = np.minimum(D[:, j], d + 2.5 * soft * (1 - tri) ** 1.0 + (tri <= 0) * 9)
            else: j = s.id[q['bone']]; D[:, j] = np.minimum(D[:, j], d)
            r = q['reg'] or q['bone'].split('.')[0].replace('jaw', 'head'); R[r] = np.minimum(R.get(r, 9.), d)
        s.D = D; W = np.exp(-np.maximum(D - D.min(1, keepdims=True), 0) / soft); W[W < .004] = 0; W /= W.sum(1, keepdims=True); E = np.concatenate([s.F[:, [0, 1]], s.F[:, [1, 2]], s.F[:, [2, 0]]]); W = .35 * W + .65 * s.blur(W, E, times); s.W = W / W.sum(1, keepdims=True); s.regs = list(R); s.reg = np.argmin(np.stack([R[r] for r in s.regs], 1), 1); s.E = E
    # ------------------------------------------------ texture coordinates: around the body, the neck, each leg, with the grain along the hair
    def axis(s, r):
        if r in s.axes: return s.axes[r]
        if r[0] in 'FB' and r[1:] in ('l', 'r'): a = s.p(r + '.foot'); b = s.p(r + '.hip'); return (b - (0, 0, 9), np.array([0, 0, 1.]), unit((1 if r[1] == 'r' else -1, 0, 0)), s.limb * 1.5)
        if r[0] == 'n' and r[1:].isdigit(): i = r[1:]; a, b = s.p(f'n{i}.0'), s.p(f'head{i}'); return (a, unit(b - a), (0, 1., 0) if abs(unit(b - a)[2]) > .9 else None, s.chest * .7)
        if r.startswith('head'): i = int(r[4:]); a = s.p(r); return (a, unit((math.sin(s.aside[i]), math.cos(s.aside[i]), -.6 if s.hoofs and s.kind not in ('boar', 'rhino', 'elephant') else -.1)), None, s.skull * .9)
        if r[0] == 't' and r[1:].isdigit(): a, b = s.p(r + '.0'), s.p(r + ('.1' if s.words.get('tail') == 'stub' else '.4')); return (a, unit(a - b), None, s.body * .3)
        return (s.p('body'), np.array([0, 1., 0]), None, s.body * 1.05)
    def uv(s):
        """For each corner of each face."""
        U = np.zeros((len(s.F), 3, 2)); fr = s.reg[s.F]; f = np.where(fr[:, 1] == fr[:, 2], fr[:, 1], fr[:, 0]); s.freg = f
        for i, r in enumerate(s.regs):
            m = f == i
            if not m.any(): continue
            o, a, up, R = s.axis(r); up = np.array([0, 0, 1.]) if up is None else up; up = unit(up - a * (up @ a)); w = np.cross(a, up); P = s.V[s.F[m]] - o; an = np.arctan2(P @ w, P @ up); an = np.where(an - an[:, :1] > math.pi, an - math.tau, an); an = np.where(an - an[:, :1] < -math.pi, an + math.tau, an); U[m] = np.stack([an * R + i * .37, P @ a], 2)
        return U
    # ------------------------------------------------ things that are not skin
    def bit(s, V, F, mat, bone=None, color=(1, 1, 1), uv=None, normal=None, node='body', weights=None, ao=True, mir=False, smoothly=True):
        """bone: moves with that alone; else as the skin next to it."""
        for m in ((1, -1) if mir else (1,)):
            v = np.array(V, float) * (m, 1, 1); f = np.array(F, int); f = f if m > 0 else f[:, ::-1]; v = s.O + (v * s.S) @ s.R.T if not mir else s.O + (v * s.S) @ s.R.T
            if normal is None: fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]); n = np.stack([np.bincount(f.ravel(), np.repeat(fn[:, j], 3), len(v)) for j in range(3)], 1); n = unit(n)
            else: n = np.array(normal, float) * (m, 1, 1) @ s.R.T
            c = np.array(color, float); c = np.tile(c, (len(v), 1)) if c.ndim == 1 else c; b = bone if m > 0 or bone is None else bone.replace('r.', 'l.')
            s.bits.append(dict(V=v, F=f, N=n, C=c, UV=np.array(uv, float) if uv is not None else v[:, :2] + v[:, 2:], mat=mat, bone=b, node=node, W=weights, ao=ao))
    def thing(s, o, bone=None, node='body', color=(1, 1, 1), ao=True, keep=False):
        """Something made with the kit; it goes where the frame is."""
        me = o.data; me.calc_loop_triangles(); L = me.loop_triangles; uvl = me.uv_layers.active.data if me.uv_layers else None; vi = np.array([l.vertex_index for l in me.loops]); c = co(o); ln = np.array([tuple(q.vector) for q in me.corner_normals]); lu = np.array([tuple(q.uv) for q in uvl]) if uvl else np.zeros((len(vi), 2))
        for mi in range(max(1, len(me.materials))):
            t = np.array([tuple(q.loops) for q in L if q.material_index == mi or len(me.materials) < 2])
            if not len(t): continue
            k = np.round(np.concatenate([vi[t.ravel()][:, None], ln[t.ravel()] * 50, lu[t.ravel()] * 2000], 1)).astype(np.int64); _, a, b = np.unique(k, axis=0, return_index=True, return_inverse=True); q = t.ravel()[a]
            s.bit(c[vi[q]], b.reshape(-1, 3), me.materials[mi].name, bone, color, lu[q], ln[q], node, ao=ao)
        if not keep: bpy.data.objects.remove(o)
    def eye(s, bone, at, r, look=(1, .55, .05), pupil=.42, slit=1., mir=True, mat='Glaze@eyes', rings=(0, .42, .5, .8, .95, 1.2, 1.7), sides=12, rim=.35):
        """An eyeball: the pupil dark, the iris lighter towards its edge. look: where it points; slit: how narrow the pupil is."""
        f = unit(look); up = unit(np.array([0, 0, 1.]) - f * f[2]); rt = np.cross(f, up); V = []; C = []; F = []; at = np.array(at, float)
        for i, a in enumerate(rings):
            for j in range(sides):
                an = j / sides * math.tau; x, z = math.cos(an) * math.sin(a), math.sin(an) * math.sin(a); V.append(at + r * (f * math.cos(a) + rt * x + up * z)); e = math.hypot(x / slit, z) / math.sin(pupil); g = 0. if e < 1 else .45 + .55 * min(1, (e - 1) * 1.4); g *= 1 if a < .9 else rim if a > 1.1 else (1 + rim) / 2; C.append((max(g, .012),) * 3)
        for i in range(len(rings) - 1):
            for j in range(sides): a, b = i * sides + j, i * sides + (j + 1) % sides; F += [(a, b, b + sides), (a, b + sides, a + sides)]
        n = unit(np.array(V) - at); V = np.array(V); f3 = np.array(F); fn = np.cross(V[f3[:, 1]] - V[f3[:, 0]], V[f3[:, 2]] - V[f3[:, 0]]); f3 = f3 if (fn * n[f3[:, 0]]).sum() > 0 else f3[:, ::-1]
        uv = np.stack([.5 + .45 * (n @ rt), .5 + .45 * (n @ up)], 1); s.bit(V, f3, mat, bone, np.array(C), uv, n, ao=False, mir=mir); s.eyes.append(s.w(at))
    def horn(s, bone, pts, radii, mat='Horn@horn', sides=8, steps=3, color=(1, 1, 1), tipdark=0., mir=True, flat=1., ring=0., twist=0., node='body'):
        """Along points: horns, tusks, teeth, claws. ring: ridges around it; tipdark: darker (or lighter, < 0) to the end."""
        P = np.array([tuple(q) for q in curve(pts, steps)]); n = len(P); t = np.linspace(0, 1, n); R = np.interp(t, np.linspace(0, 1, len(radii)), radii); T = unit(np.gradient(P, axis=0)); u = unit(np.cross(T[0], (.31, .2, .93)) if abs(T[0][2]) < .9 else np.cross(T[0], (1, .1, 0))); V = []; C = []; N = []; UV = []; run = 0
        for i in range(n):
            u = unit(u - T[i] * (u @ T[i])); w = np.cross(T[i], u); run += np.linalg.norm(P[i] - P[i - 1]) if i else 0
            for j in range(sides + 1):
                a = j / sides * math.tau + twist * t[i]; q = u * math.cos(a) + w * math.sin(a) * flat; V.append(P[i] + q * R[i] * (1 + ring * (i % 2))); N.append(unit(q)); C.append(np.array(color, float) * (1 - max(tipdark, 0) * t[i] ** 1.5) * (1 if tipdark >= 0 else 1 + tipdark * (1 - t[i]))); UV.append((j / sides * math.tau * max(radii) * s.S, run * s.S))
        F = [q for i in range(n - 1) for j in range(sides) for a in [i * (sides + 1) + j] for q in ((a, a + 1, a + sides + 2), (a, a + sides + 2, a + sides + 1))]; s.bit(V, F, mat, bone, C, UV, N, mir=mir, node=node)
    def carve(s, make, tris, mat, bone=None, node='body', color=(1, 1, 1), vox=.006, angle=50, uv=1., paint=None):
        """A thing of its own from soft shapes: make() adds them. For saddles, shells, plates."""
        was, s.prims = s.prims, []; make(); mine, s.prims = s.prims, was; v, p, f = s.surface(mine, vox); o = new('thing', p[:0], []); me = bpy.data.meshes.new('thing'); me.from_pydata(p.tolist(), [], f.tolist()); me.update(); o.data = me; c = nrm(o)
        if (c * (p - p.mean(0))).sum() < 0: me.flip_normals()
        decimate(o, tris); me = o.data; me.materials.append(globals()['mat'](mat)); smart_uv(o, 60); soften(o, angle)
        P = co(o); N = nrm(o); O, R, S = s.O, s.R, s.S; s.frame(); s.thing(o, bone, node, color); s.O, s.R, s.S = O, R, S
        if paint: q = s.bits[-1]; q['C'] = paint(q['V'], q['N'])
    # ------------------------------------------------ hair
    def spots(s, dens, count, seed=1):
        if getattr(s, 'dirty', False): s.find(); s.dirty = False
        """Points on the skin, more where dens(points, normals) is large. Gives points, normals and which point of the skin is next."""
        q = np.random.RandomState(seed); A = s.V[s.F]; cr = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); ar = np.linalg.norm(cr, axis=1) / 2; m = A.mean(1); w = np.maximum(dens(m, unit(cr)), 0) * ar
        if w.sum() <= 0: return np.zeros((0, 3)), np.zeros((0, 3)), np.zeros(0, int)
        f = np.sort(q.choice(len(w), count, p=w / w.sum())); r = q.uniform(size=(count, 2)); r[r.sum(1) > 1] = 1 - r[r.sum(1) > 1]; b = np.stack([1 - r.sum(1), r[:, 0], r[:, 1]], 1); return (A[f] * b[..., None]).sum(1), unit((s.N[s.F[f]] * b[..., None]).sum(1)), s.F[f][np.arange(count), b.argmax(1)]
    def locks(s, P, N, D, long, wide, mat='Beasts_Fur@coat', segs=2, droop=0., strips=(0, 1, 2, 3), root=.80, tip=1., color=None, keep=.004, bones=None, seed=5, jitter=.2, lift=.0, taper=1., curl=0., fold=0., node='body'):
        """Bands with hair on them, that begin at P and go along D. color: of each one, times root and tip."""
        n = len(P)
        if not n: return
        q = np.random.RandomState(seed); P = np.array(P, float); N = N0 = unit(N); D = np.broadcast_to(np.array(D, float), P.shape); L = np.broadcast_to(long, (n,)) * q.uniform(1 - jitter, 1 + jitter, n); W = np.broadcast_to(wide, (n,)) * q.uniform(1 - jitter, 1 + jitter, n); D = unit(unit(D - N * ((D * N).sum(1, keepdims=True)) * (lift is not None)) + N * (lift or 0) + q.normal(size=(n, 3)) * jitter * .5)
        c = np.ones((n, 3)) if color is None else np.broadcast_to(np.array(color, float), (n, 3)); st = np.array(strips)[q.randint(len(strips), size=n)]; mirror = q.rand(n) < .5; nv = segs + 1; V = np.zeros((n, nv, 2, 3)); NN = np.zeros_like(V); C = np.zeros_like(V); U = np.zeros((n, nv, 2, 2)); p = P - N * keep * .5; dr = np.broadcast_to(droop, (n,))[:, None]; cu = q.uniform(-1, 1, (n, 1)) * curl
        for i in range(nv):
            t = i / segs; side = unit(np.cross(D, N)); w = W * (1 - (1 - taper) * t); V[:, i, 0] = p - side * w[:, None] / 2; V[:, i, 1] = p + side * w[:, None] / 2; NN[:, i, 0] = unit(N0 - side * .15); NN[:, i, 1] = unit(N0 + side * .15)
            if fold: V[:, i] -= (N * (fold * w)[:, None])[:, None]
            C[:, i] = (c * (root + (tip - root) * t))[:, None]; u0 = (st + .02) / 8; u1 = (st + .98) / 8; a = np.where(mirror, u1, u0); b = np.where(mirror, u0, u1); U[:, i, 0] = np.stack([a, np.full(n, 1 - t)], 1); U[:, i, 1] = np.stack([b, np.full(n, 1 - t)], 1)
            if i == segs: break
            D = unit(D + np.array([0, 0, -1.]) * dr / segs + side * cu * math.sin(t * 7)); p = p + D * (L / segs)[:, None]
            for k in range(n): # not into the body
                h = s.tree.find_nearest(Vector(p[k]))
                if h[0] is not None:
                    e = p[k] - np.array(h[0]); f = np.array(h[1]); o = e @ f
                    if o < keep: p[k] += f * (keep - o) * (1 if np.linalg.norm(e) < .3 else 0)
            N = unit(N - D * (N * D).sum(1, keepdims=True))
        if bones is None: near = np.array([s.kd.find(Vector(x))[1] for x in P]); W4 = s.W[near]; W4 = np.repeat(W4, nv * 2, 0)
        else: W4 = np.zeros((n * nv * 2, len(s.at))); W4[:, s.id[bones]] = 1
        b = np.arange(n)[:, None, None] * nv * 2 + np.arange(segs)[None, :, None] * 2; F = np.concatenate([b + (0, 3, 2), b + (0, 1, 3)], 2).reshape(-1, 3); o, s.O, r, s.R, z, s.S = s.O, np.zeros(3), s.R, np.eye(3), s.S, 1.; s.bit(V.reshape(-1, 3), F, mat, None, C.reshape(-1, 3), U.reshape(-1, 2), NN.reshape(-1, 3), node, W4, ao='root'); s.O, s.R, s.S = o, r, z; s.bits[-1]['nv'] = nv * 2
    # ------------------------------------------------ soft shadows, and the file
    def shadow(s, rays=36, reach=None):
        reach = reach or s.body * 2.2; V = [s.V]; F = [s.F]; b = len(s.V); solid = [q for q in s.bits if q['ao'] is True]
        for q in solid: V.append(q['V']); F.append(q['F'] + b); b += len(q['V'])
        g = np.array([(-20, -20, -.01), (20, -20, -.01), (20, 20, -.01), (-20, 20, -.01)]); V.append(g); F.append(np.array([(b, b + 1, b + 2), (b, b + 2, b + 3)])); V = np.concatenate(V); tree = BVHTree.FromPolygons([Vector(x) for x in V], [tuple(t) for t in np.concatenate(F)]); z = 1 - (np.arange(rays) + .5) / rays; a = np.arange(rays) * 2.39996; D = np.stack([np.cos(a) * np.sqrt(1 - z * z), np.sin(a) * np.sqrt(1 - z * z), z], 1)
        def ao(P, N):
            r = np.zeros(len(P))
            for i in range(len(P)):
                n = Vector(N[i]); q = Vector((0, 0, 1)).rotation_difference(n); p = Vector(P[i]) + n * .005; t = 0.
                for d in D: h = tree.ray_cast(p, q @ Vector(d), reach); t += d[2] * (1 if h[0] is None else min(1, h[3] / reach) ** .6)
                r[i] = t / z.sum()
            return .22 + .78 * r
        s.ao = ao(s.V, s.N); s.shade = s.ao * np.clip(1 - .13 * np.maximum(s.bend, 0) + .05 * np.maximum(-s.bend, 0), .5, 1.1)
        for q in s.bits:
            if q['ao'] is True: q['C'] = q['C'] * ao(q['V'], q['N'])[:, None]
            elif q['ao'] == 'root': near = np.array([s.kd.find(Vector(x))[1] for x in q['V'][::q['nv']]]); k = np.repeat(s.ao[near], q['nv'])[:, None]; q['C'] = q['C'] * (.45 + .55 * k)
    def write(s, path, body=True):
        """Assets/Models/<path>.glb: the bones exactly as the game has them, weights and colors as bytes."""
        s.find(); s.shadow(); U = s.own_uv(s.uv()); parts = {}; W0 = s.W; nm = path.split('/')[-1]; hue = getattr(s, 'hue', None) or ({**HUES.get(nm.rsplit('_', 1)[0], {}), **HUES.get(nm, {})} if path.startswith('Beasts/') else {}); of = lambda m: np.array(hue.get(m.split('@')[1] if '@' in m else '', (1., 1., 1.))); s.bits = [q for q in s.bits if body or q['node'] != 'body']
        def add(node, m, V, N, UV, C, W): parts.setdefault(node, {}).setdefault(m, []).append((V, N, UV, C, W))
        for m in sorted(set(s.fmat)) if body else []:
            k = s.fmat == m; i = s.F[k].ravel(); add('body', m, s.V[i], s.N[i], U[k].reshape(-1, 2), (s.color * s.shade[:, None])[i] * of(m), W0[i])
        for q in s.bits:
            i = q['F'].ravel()
            if q['W'] is not None: w = q['W']
            elif q['bone']: w = np.zeros((len(q['V']), len(s.at))); w[:, s.id[q['bone']]] = 1
            else: w = W0[[s.kd.find(Vector(x))[1] for x in q['V']]]
            add(q['node'], q['mat'], q['V'][i], q['N'][i], q['UV'][i], q['C'][i] * of(q['mat']), w[i])
        yup = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1); at = yup(np.array(s.at)); nj = len(at); blob = bytearray(); views = []; acc = []
        def put_(a, comp, kind, target, norm=False, box=False, stride=0):
            while len(blob) % 4: blob.append(0)
            views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': a.nbytes, **({'target': target} if target else {}), **({'byteStride': stride} if stride else {})}); blob.extend(a.tobytes()); d = {'bufferView': len(views) - 1, 'componentType': comp, 'count': len(a) if a.ndim > 1 else a.size, 'type': kind}
            if norm: d['normalized'] = True
            if box: d['min'] = a.min(0).tolist(); d['max'] = a.max(0).tolist()
            acc.append(d); return len(acc) - 1
        names = []; nodes = [{'name': f'j{i:03d}', 'translation': (at[i] - (at[s.parent[i]] if s.parent[i] >= 0 else 0)).tolist()} for i in range(nj)]
        for i in range(nj):
            c = [k for k in range(nj) if s.parent[k] == i]
            if c: nodes[i]['children'] = c
        meshes = []; tri = 0; allv = 0; roots = [0]
        for node, ms in parts.items():
            pr = []
            for m, L in ms.items():
                V, N, UV, C, W = [np.concatenate([l[i] for l in L]) for i in range(5)]
                k = np.round(np.concatenate([V * 2e4, N * 40, UV * 4000, C * 120], 1)).astype(np.int64); _, a, b = np.unique(k, axis=0, return_index=True, return_inverse=True); b = b.ravel(); order = np.argsort(np.unique(b, return_index=True)[1]); rank = np.empty_like(order); rank[order] = np.arange(len(order)); a = a[order]; I = rank[b].reshape(-1, 3); I = I[(I[:, 0] != I[:, 1]) & (I[:, 1] != I[:, 2]) & (I[:, 0] != I[:, 2])]
                V, N, UV, C, W = V[a], N[a], UV[a], C[a], W[a]; j = np.argsort(-W, 1)[:, :4]; w = np.take_along_axis(W, j, 1); w /= w.sum(1, keepdims=True); w = np.round(w * 255).astype(int); w[:, 0] += 255 - w.sum(1); j[w == 0] = 0; big = len(V) > 65535; tri += len(I); allv += len(V)
                if m not in names: names.append(m)
                uv = np.stack([UV[:, 0], 1 - UV[:, 1]], 1); uv = uv - np.floor(uv.min(0) + 1e-6); small = uv.max() <= 1 and uv.min() >= -1e-5 # the pictures repeat, so whole steps change nothing
                at_ = {'POSITION': put_(yup(V).astype(np.float32), 5126, 'VEC3', 34962, box=True), 'NORMAL': put_(np.concatenate([np.round(yup(unit(N)) * 127), np.zeros((len(N), 1))], 1).astype(np.int8), 5120, 'VEC3', 34962, norm=True, stride=4), 'TEXCOORD_0': put_(np.round(np.clip(uv, 0, 1) * 65535).astype(np.uint16), 5123, 'VEC2', 34962, norm=True) if small else put_(uv.astype(np.float32), 5126, 'VEC2', 34962), 'COLOR_0': put_(np.concatenate([np.round(np.clip(C, 0, 1) * 255), np.full((len(C), 1), 255)], 1).astype(np.uint8), 5121, 'VEC4', 34962, norm=True), 'JOINTS_0': put_(j.astype(np.uint8), 5121, 'VEC4', 34962), 'WEIGHTS_0': put_(w.astype(np.uint8), 5121, 'VEC4', 34962, norm=True)}
                pr.append({'attributes': at_, 'indices': put_(I.ravel().astype(np.uint32 if big else np.uint16), 5125 if big else 5123, 'SCALAR', 34963), 'material': names.index(m)})
            meshes.append({'name': node, 'primitives': pr}); nodes.append({'name': node, 'mesh': len(meshes) - 1, 'skin': 0}); roots.append(len(nodes) - 1)
        inv = np.tile(np.eye(4, dtype=np.float32), (nj, 1, 1)); inv[:, 3, :3] = -at; ib = put_(inv.reshape(nj, 16), 5126, 'MAT4', None); info = {}
        ms = []
        for m in names:
            f = os.path.join(ASSETS, 'Materials', m.split('@')[0], 'material.json'); d = json.load(open(f)) if os.path.exists(f) else {}; q = {'name': m, 'pbrMetallicRoughness': {'metallicFactor': 0., 'roughnessFactor': .8}}
            if d.get('doubleSided'): q['doubleSided'] = True
            ms.append(q)
        while len(blob) % 4: blob.append(0)
        j = json.dumps({'asset': {'version': '2.0', 'generator': 'Models'}, 'extras': {'words': s.words}, 'extensionsUsed': ['KHR_mesh_quantization'], 'extensionsRequired': ['KHR_mesh_quantization'], 'scene': 0, 'scenes': [{'nodes': roots}], 'nodes': nodes, 'meshes': meshes, 'materials': ms, 'skins': [{'inverseBindMatrices': ib, 'skeleton': 0, 'joints': list(range(nj))}], 'buffers': [{'byteLength': len(blob)}], 'bufferViews': views, 'accessors': acc}, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4)
        f = os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb'; os.makedirs(os.path.dirname(f), exist_ok=True); open(f, 'wb').write(struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(j) + 8 + len(blob)) + struct.pack('<II', len(j), 0x4E4F534A) + j + struct.pack('<II', len(blob), 0x004E4942) + bytes(blob)); print('##', path, tri, 'triangles,', allv, 'points,', round(os.path.getsize(f) / 1024), 'KB,', ' '.join(names), flush=True)
def own_uv(s, U):
    """Faces of the material named in s.baked lie in a picture of their own (BeastRef.atlas), all others in meters as before."""
    if getattr(s, 'sleek', None): U = U * s.sleek # the hair of the library drawn finer: a sleek coat
    if not getattr(s, 'baked', None): return U
    import BeastRef; A = BeastRef.atlas(s); k = np.array([str(m).split('@')[0] == s.baked for m in s.fmat]); U[k] = A[k]; return U
Beast.own_uv = own_uv
def near_bone(s, at): i = s.kd.find(Vector(at))[1]; return list(s.id)[int(np.argmax(s.W[i]))]
Beast.near_bone = near_bone
def shell(s, field, off, thick, mat, node='body', color=(1, 1, 1), soften_=3, wave=0., level=0., paint=None, bone=None, uvk=1., fine=0):
    """A piece of cloth or plate that lies on the skin where field(points, normals) > level, with a clean edge and the weights of the skin."""
    f = field(s.V, s.N) - level; V = [tuple(x) for x in s.V]; N = list(s.N); W = list(s.W); cut = {}; F = []
    def between(a, c):
        k = (min(a, c), max(a, c))
        if k not in cut: t = f[k[0]] / (f[k[0]] - f[k[1]]); cut[k] = len(V); V.append(tuple(s.V[k[0]] * (1 - t) + s.V[k[1]] * t)); N.append(unit(s.N[k[0]] * (1 - t) + s.N[k[1]] * t)); W.append(s.W[k[0]] * (1 - t) + s.W[k[1]] * t)
        return cut[k]
    for t in s.F:
        q = []
        for i in range(3):
            a, c = t[i], t[(i + 1) % 3]
            if f[a] > 0: q.append(a)
            if (f[a] > 0) != (f[c] > 0): q.append(between(a, c))
        F += [(q[0], q[i], q[i + 1]) for i in range(1, len(q) - 1)]
    if not F: print('## nothing to lay on'); return
    F = np.array(F); u, inv = np.unique(F, return_inverse=True); F = inv.reshape(-1, 3); V = np.array(V)[u]; N = np.array(N)[u]; W = np.array(W)[u]; D = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]); key = {}
    for a, c in D: key[(a, c)] = 1
    rim = [(a, c) for a, c in key if (c, a) not in key]; edge = np.zeros(len(V), bool); edge[np.array(rim).ravel()] = True; E = D
    P = V.copy()
    for _ in range(soften_): Q = s.blur(P, E, 1); P[~edge] = P[~edge] * .4 + Q[~edge] * .6; P += N * np.maximum(0, ((V - P) * N).sum(1) - .001)[:, None] # softer, but never under the skin
    G = P + N * off
    if wave: G = G + N * (wave * (.5 + .5 * noise(P * 11, 3)))[:, None]
    T = G + N * thick; n = len(V); R = [q for a, c in rim for q in ((a, a + n, c + n), (a, c + n, c))]; O = np.concatenate([T, G]); FF = np.concatenate([F, np.array(R).reshape(-1, 3)]); fn = np.cross(T[F[:, 1]] - T[F[:, 0]], T[F[:, 2]] - T[F[:, 0]]); NN = np.stack([np.bincount(F.ravel(), np.repeat(fn[:, j], 3), n) for j in range(3)], 1); NN = unit(unit(NN) + N * .3); a = np.arctan2(P[:, 0], P[:, 2] - 1.05); uv = np.stack([np.arctan2(N[:, 0], N[:, 2]) * .25 + P[:, 0] * .3, P[:, 1] * .8 - P[:, 2] * .35], 1) * uvk; uv = np.concatenate([uv, uv + .01]); C = np.tile(np.array(color, float), (2 * n, 1)); C[n:] *= .7
    if paint: C[:n] = paint(P, N)
    o, r, z = s.O, s.R, s.S; s.frame(); s.bit(O, FF, mat, bone, C, uv, np.concatenate([NN, N * .3 + NN * .1]), node, None if bone else np.concatenate([W, W])); s.O, s.R, s.S = o, r, z
Beast.shell = shell
