"""Living rock, ores, crystal, coal, and bark."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *
from MatStone import face, moss, moss_spots

def granite(U, V, s, cols=('66625C', '837E77', '9F9A92'), meters=2., deep=1., lichen=.3, dark='2A2826', speck=1.):
    a, b = warp(U, V, .03, 5, s, 4); k = facets(a, b, 5, s) * .11 + facets(a, b, 12, s + 1) * .035 + facets(a, b, 31, s + 2) * .010; big = fbm(a, b, 3, 3, 5, s + 3); K = Cells(U, V, 170, 170, s + 4, 1.); g = pick(K.id, s); c = ramp(np.clip(.5 + .5 * big, 0, 1), *cols)
    c = mix(c, rgb('B5ADA2'), .42 * speck * (g > .74)); c = mix(c, rgb(dark), .55 * speck * (g < .17)); c = mix(c, rgb('9A7F6E'), .35 * speck * ((g > .4) & (g < .52))); K2 = Cells(*warp(U, V, .035, 7, s + 5, 5), 3, 4, s + 6, 1.); cr = (1 - smooth(K2.edge, .003, .022)) * smooth(fbm(U, V, 4, 4, 3, s + 7), -.15, .25)
    h = k * deep + .0012 * fbm(U, V, 110, 110, 2, s + 8) + .003 * fbm(U, V, 25, 25, 3, s + 9) - .012 * cr; d = dents(h, 11); c = tone(c, 1 - .26 * np.maximum(d, 0) + .15 * np.maximum(-d, 0)); c = tone(c, 1 - .22 * smooth(fbm(U, V, 7, 2, 5, s + 10), .05, .5)); c = mix(c, rgb(dark), .6 * cr); return moss_spots(c, U, V, s + 11, lichen), h
@material
def RockGranite(): U, V = grid(); c, h = granite(U, V, 3); save('RockGranite', h, c, .87, meters=2, bump=.9)
def cliff(U, V, s, cols=('575047', '7A7163', '9A9080'), rows=9, lichen=.25):
    """Broken beds of stone, one on the other."""
    a, b = warp(U, V, .03, 4, s, 4); t = b * rows + .8 * fbm(U, V, 2, 3, 3, s + 1); j = np.floor(t).astype(int); y = t - j; id = j % rows; K = Cells(a + .37 * pick(id, s), t / rows, 7, rows, s + 2, .9); q = pick(K.id, s + 3); step = (pick(id, s + 4) - .5) * .05 + (q - .5) * .035; e = np.minimum(K.edge * 1.0, .5); gap = .75 * (1 - smooth(e, .004, .045))
    k = facets(a, b, 8, s + 5) * .05 + facets(a, b, 22, s + 6) * .016; h = blur(step, 2.2) + k - .02 * gap + .002 * fbm(U, V, 80, 80, 3, s + 7) + .004 * fbm(a, t / rows, 4, rows * 5, 3, s + 8); d = dents(h, 13); big = fbm(a, b, 3, 3, 5, s + 9)
    c = ramp(np.clip(.5 + .35 * big + .4 * (pick(id, s + 10) - .5) + .25 * (q - .5) + .12 * fbm(U, V, 60, 60, 3, s + 11), 0, 1), *cols); c = mix(c, c * np.array([1.15, .95, .74], F), .7 * smooth(fbm(a, b, 5, 5, 4, s + 12), .0, .5)); c = tone(c, 1 - .32 * np.maximum(d, 0) + .16 * np.maximum(-d, 0) - .28 * gap); c = tone(c, 1 - .22 * smooth(fbm(U, V, 9, 2, 5, s + 13), .05, .5)); return moss_spots(c, U, V, s + 14, lichen), h
@material
def RockCliff(): U, V = grid(); c, h = cliff(U, V, 23); save('RockCliff', h, c, .9, meters=2, bump=.9)
@material
def RockSandstone():
    U, V = grid(); s = 33; a, b = warp(U, V, .02, 3, s, 4); t = b + .05 * fbm(U, V, 2, 2, 3, s + 1); bed = fbm(U * 1, t, 1, 9, 3, s + 2); thin = fbm(a, t, 2, 48, 3, s + 3); K = Cells(*warp(U, V, .03, 9, s + 4), 15, 22, s + 5, 1.); hollow = np.clip(1 - 2.2 * K.d, 0, 1) * (pick(K.id, s) > .72); grain = fbm(U, V, 160, 160, 2, s + 6)
    c = ramp(np.clip(.5 + .6 * bed + .22 * thin + .12 * grain + .15 * fbm(a, b, 4, 4, 4, s + 7), 0, 1), '8A5A38', 'B4814F', 'CDA06C', 'DDBE90'); h = .014 * bed + .006 * thin - .022 * hollow ** .7 + .03 * facets(a, b, 7, s + 8) + .0008 * grain; d = dents(h, 12); c = tone(c, 1 - .22 * np.maximum(d, 0) + .1 * np.maximum(-d, 0)); save('RockSandstone', h, c, .95, meters=2)
@material
def RockDark():
    U, V = grid(); c, h = granite(U, V, 43, ('26262A', '3B3B3F', '555558'), lichen=.12, dark='101012', speck=.35, deep=1.15); save('RockDark', h, c, .74, meters=2, bump=.9)
def ore(name, s, cols, shine, spill, rough=(.25, .5)):
    """Rock with veins of metal in it."""
    U, V = grid(); c, h = granite(U, V, s, ('4C4844', '69645D', '87817A'), lichen=0, speck=.6); a, b = warp(U, V, .06, 5, s + 20, 5); x = np.abs(fbm(a, b, 3, 3, 3, s + 21)); near = np.exp(-x / .09); K = Cells(*warp(U, V, .01, 24, s + 22), 34, 34, s + 23, 1.); lump = np.clip(1 - 1.5 * K.d, 0, 1); on = smooth(lump * (.35 + .65 * pick(K.id, s)) + .95 * near + .12 * fbm(U, V, 50, 50, 3, s + 24), .98, 1.10)
    c = mix(c, rgb(spill), .5 * smooth(near, .2, .8)); k = facets(U, V, 60, s + 25); m = ramp(np.clip(.35 + 1.1 * k + .4 * lump, 0, 1), *cols); save(name, h + on * (.007 * lump + .004 * k + .002) - .004 * smooth(near, .3, .9) * (1 - on), mix(c, m, on), mix(.88, mix(*rough, np.clip(k + .5, 0, 1)), on), on * shine, meters=2, bump=.9)
@material
def OreIron(): ore('OreIron', 53, ('4A3C38', '7E6A62', 'A9968C'), .85, '6E3A22', (.35, .6))
@material
def OreGold(): ore('OreGold', 63, ('A8752A', 'E0AE4C', 'F4D27E'), 1., '6A5B45', (.2, .4))
@material
def OreCopper(): ore('OreCopper', 73, ('8E4A2E', 'C97C58', 'E6A886'), .9, '4C7A68', (.3, .5))
def shard(U, V, f, s, tall=.45):
    """Flat faces that meet in sharp edges, longer along v."""
    a, b = warp(U, V, .012, 5, s); K = Cells(a, b, f, max(1, int(f * tall)), s, 1.); K2 = Cells(a, b, int(f * 2.7), max(1, int(f * 2.7 * tall)), s + 1, 1.); q = lambda k, t: pick(k.id, s + t) - .5; return K, K2, q(K, 2) * K.x + q(K, 3) * K.y * .6 + .25 * (q(K2, 4) * K2.x + q(K2, 5) * K2.y * .6), q(K, 6) + .4 * q(K2, 7)
def crystal(U, V, s, f=7):
    K, K2, lean, tint = shard(U, V, f, s); e = np.exp(-K.edge / .035); e2 = np.exp(-K2.edge / .03); veil = smooth(fbm(*warp(U, V, .08, 4, s + 8, 5), 3, 2, 6, s + 9), -.1, .6); star = cover(fbm(U, V, 70, 70, 3, s + 10), .03, .05); g = np.clip(.80 + .22 * tint + .16 * e + .06 * e2 + .10 * veil + .10 * star + .15 * lean, 0, 1); return g, .05 * lean + .004 * e - .002 * veil, K, e
@material
def CrystalClear():
    U, V = grid(); g, h, K, e = crystal(U, V, 83); c = np.stack([g * .96, g * .985, g], -1); save('CrystalClear', h, c, np.clip(.10 + .22 * (1 - g) + .1 * e, .06, 1), meters=1, tint=.62, sink=.1)
def coals(U, V, s, f=17):
    a, b = warp(U, V, .01, 12, s); K = Cells(a, b, f, f, s, .95); k = facets(a, b, f * 3, s + 1); K.dome = smooth(K.edge, .0, .22); K.k = k; return K, K.dome * (.6 + .5 * pick(K.id, s)) + .8 * k + .35 * ((pick(K.id, s + 2) - .5) * K.x + (pick(K.id, s + 3) - .5) * K.y)
@material
def Coal():
    U, V = grid(512); s = 93; K, h = coals(U, V, s); c = ramp(np.clip(.4 + 1.2 * K.k + .25 * pick(K.id, 1), 0, 1), '141416', '232326', '3A3A3F'); c = tone(c, .4 + .6 * K.dome); save('Coal', h * .02, c, np.clip(.32 + .5 * fbm(U, V, 20, 20, 4, s + 5) + .4 * (1 - K.dome), .2, .95), meters=1)
@material
def Ember():
    U, V = grid(); s = 103; K, h = coals(U, V, s, 15); hot = np.clip(1.15 * (1 - smooth(K.edge, .0, .30)) + .9 * (pick(K.id, 4) - .55) + .55 * fbm(U, V, 14, 14, 4, s + 5) - .25, 0, 1); hot *= .55 + .45 * smooth(fbm(U, V, 4, 4, 4, s + 6), -.4, .3); ash = smooth(fbm(U, V, 30, 30, 4, s + 7) + .5 * K.dome - hot, .25, .7); c = ramp(np.clip(.4 + K.k, 0, 1), '1A1615', '2C2624', '403835'); c = mix(c, rgb('8C857D'), .7 * ash); c = mix(c, rgb('C2451A'), hot * .8)
    fine = hot * (.75 + .5 * smooth(K.k, -.2, .5)); save('Ember', h * .022, c, .9, meters=1, heat=np.stack([np.clip(fine * 1.25, 0, 1), np.clip(fine, 0, 1) ** 2.0 * .85, np.clip(fine, 0, 1) ** 4 * .6], -1), emissive=[1.0, .5, .2])

# ---------------------------------------------------------------- bark: v goes up the trunk
@material
def BarkOak():
    U, V = grid(); s = 113; a, b = warp(U, V, .018, 5, s, 4); K = Cells(a, b, 25, 9, s, .95); K2 = Cells(*warp(a, b, .005, 30, s + 1), 42, 24, s + 1, .9); e = K.edge; ridge = smooth(e + .05 * fbm(a, b, 40, 12, 4, s + 2), .03, .34); plate = smooth(K2.edge, .02, .16); f = fbm(a, b, 70, 14, 4, s + 3, .6)
    h = .013 * ridge * (.75 + .5 * pick(K.id, s)) - .003 * (1 - plate) * ridge + .0024 * f; k = np.clip(ridge * .75 + .25 * f + .12 * plate, 0, 1); c = ramp(k, '3A2F24', '574A39', '716451', '877B68'); c = tone(c, .86 + .28 * pick(K2.id, s)); c = mix(c, rgb('5E6A46'), .32 * smooth(fbm(U, V, 5, 4, 5, s + 4), .05, .5) * ridge); save('BarkOak', h, moss_spots(c, U, V, s + 5, .25), .95, meters=1)
@material
def BarkPine():
    U, V = grid(); s = 123; a, b = warp(U, V, .02, 6, s, 4); K = Cells(a, b, 14, 9, s, .9); K2 = Cells(*warp(a, b, .008, 24, s + 1, 4), 28, 21, s + 1, .95); lay = np.floor(pick(K2.id, s) * 3) / 3; e = K.edge; on = smooth(e, .02, .10); thin = smooth(K2.edge, .0, .06); f = fbm(a, b, 60, 40, 4, s + 2, .6)
    h = on * (.008 + .005 * smooth(e, .05, .35)) + on * .0032 * lay * thin + .0015 * f; c = ramp(np.clip(.1 + .55 * lay + .3 * pick(K2.id, s + 3) + .3 * f, 0, 1), '523A2C', '7A5742', '9C7A60', 'AC9882'); c = tone(c, .72 + .28 * thin); c = mix(rgb('30221A'), c, smooth(e, .0, .10)); c = mix(c, rgb('8E8578'), .45 * smooth(fbm(U, V, 4, 4, 5, s + 4), .0, .5) * on); save('BarkPine', h, c, .93, meters=1)
@material
def BarkBirch():
    U, V = grid(); s = 133; n = 1024; r = rs(s); k = 620; x, y = spread(k, s); q = r.rand(k); L = Strewn(n).lay(x, y, np.pi / 2 + r.normal(0, .05, k), .006 + .035 * q ** 3, r.uniform(.0012, .0032, k), 0, lambda a, b, i: np.clip(1 - a * a - b * b, 0, 1) - .001).H; L = np.clip(L * 1.6, 0, 1); big = fbm(*warp(U, V, .04, 4, s), 3, 5, 5, s + 1); band = fbm(U, V, 3, 40, 4, s + 2)
    k = 9; x, y = spread(k, s + 3); D = Strewn(n).lay(x, y, np.pi / 2, r.uniform(.03, .07, k), r.uniform(.014, .03, k), 0, lambda a, b, i: 1 - np.abs(a) ** 1.3 - np.abs(b)).H; D = smooth(D + .45 * fbm(U, V, 24, 24, 4, s + 4) * (D > 0), .1, .4); P = fbm(*warp(U, V, .03, 8, s + 5), 4, 7, 4, s + 6); peel = cover(P, .08, .015); edge = np.clip(blur(peel, 4) - .1, 0, 1) * (1 - peel)
    c = ramp(np.clip(.6 + .5 * big + .2 * band, 0, 1), 'B5AC9E', 'D3CCC0', 'E3DED4'); c = mix(c, rgb('C4A48A'), .55 * peel); c = mix(c, rgb('F0EBE0'), .5 * edge); c = mix(c, rgb('3A322C'), .85 * L); c = mix(c, ramp(np.clip(.5 + fbm(U, V, 40, 30, 3, s + 7), 0, 1), '1B1715', '40372F'), D); save('BarkBirch', .0010 * band - .002 * peel + .0009 * edge + .0012 * L + D * (.005 + .006 * fbm(U, V, 30, 20, 4, s + 8)) + .003 * big, c, mix(.62, .92, np.maximum(D, L)), meters=1)
@material
def BarkPalm():
    U, V = grid(); s = 143; rows = 12; b = V * rows + .35 * fbm(U, V, 4, 2, 3, s) + .25 * np.abs(perlin(U, V, 16, 4, s + 1)) + .05 * fbm(U, V, 60, 12, 2, s + 2); j = np.floor(b).astype(int) % rows; y = b - np.floor(b); fib = fbm(U + .2 * pick(j, s), V, 140, 9, 3, s + 3, .7); lip = smooth(y, .0, .10); h = .014 * (y ** 1.3) * (1 - smooth(y, .93, 1.)) + .0018 * fib; sp = np.abs(perlin(U + .3 * pick(j, 3), V, 34, 12, s + 4)); crack = (1 - smooth(sp, .01, .05)) * smooth(y, .3, .9)
    c = ramp(np.clip(.25 + .45 * y + .35 * fib + .25 * (pick(j, s) - .5), 0, 1), '5A4A38', '85735B', 'A9987E', 'BDB09A'); c = tone(c, (.45 + .55 * lip) * (1 - .5 * crack)); save('BarkPalm', h - .003 * crack, c, .93, meters=1)
@material
def BarkDead():
    import MatWood
    U, V = grid(); s = 153; c, h, r, w = MatWood.gray_wood(U, V, s, ('5A544B', '8E877B', 'B5AEA1'), rings=40, knots=7, split=150); q = fbm(*warp(U, V, .03, 7, s, 5), 5, 3, 5, s + 30); on = cover(q, .13, .02); f = fbm(U, V, 50, 20, 4, s + 31); b = ramp(np.clip(.45 + .6 * f, 0, 1), '2E261F', '51463A', '756857'); rr = rs(s); k = 26; x, y = rr.rand(k), rr.rand(k); T = Strewn(1024).lay(x, y, rr.rand(k) * 6.3, rr.uniform(.02, .06, k), .0035, 0, lambda a, b, i: 1 - b * b, rr.normal(0, .5, k)).H; T = sample(T, *warp(U, V, .01, 16, s + 32)) * (1 - on)
    c = tone(c, 1 - .45 * T); save('BarkDead', h * 1.3 + on * (.006 + .004 * f) - .002 * T, mix(c, b, on), .92, meters=1, bump=1.2)
@material
def BarkCedar():
    U, V = grid(); s = 163; n = 1024; r = rs(s); k = 900; x, y = spread(k, s); T = Strewn(n).lay(x, y, r.normal(0, .05, k), r.uniform(.05, .18, k), r.uniform(.006, .017, k), r.rand(k) * 1.6, lambda a, b, i: np.where(np.abs(b) < 1 - np.abs(a) ** 5, .7 - .25 * b * b + .25 * a, -1), r.normal(0, .05, k)); i = np.maximum(T.id, 0); a, b = warp(U, V, .005, 30, s); f = fbm(a, b, 130, 6, 3, s + 1, .7); d = dents(T.H, 8); c = ramp(np.clip(.1 + .65 * pick(i, s) + .4 * f + .2 * fbm(U, V, 4, 3, 4, s + 2), 0, 1), '443931', '6C5B4C', '8E7C69', 'A89A87'); c = tone(c, (1 - .5 * np.maximum(d, 0)) * (1 - .3 * smooth(np.abs(T.b), .75, 1))); save('BarkCedar', blur(T.H, .7) * .006 + .0022 * f, c, .94, meters=1)
if __name__ == '__main__': run()
