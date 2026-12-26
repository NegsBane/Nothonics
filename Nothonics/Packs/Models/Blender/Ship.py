"""The sailing ship in three versions (1 merchant, 2 of the fleet, 3 old and mended): bl.sh Ship.py [1 2 3]
Shapes and numbers are in ShipHull.py, ropes, yards and carving in ShipRig.py. All files of one number belong together."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ShipRig import *

def everything(n):
    """All objects by file, in the space of the ship, except what turns: that is around its own origin and comes with its place."""
    y = build(n); out = {f: [y.parts[i].make() for i in numbers(f) if i in y.parts] for f in FILES}; out['Extras'] = extras(n); more, places = interior(n); [out[f].extend(q) for f, q in more.items()]; turning = {}
    out['Rigging'] = [rigging(n, m) for m in range(3)]; Y = [yard(n, i) for i in range(4)] + [spars(n)]; Bs = [bundle(n, i) for i in range(4)]; r = rudder(n); w = wheel(n)
    turning['Yards'] = Y + Bs; turning['Door'] = [door(n, 0), door(n, 1)]; turning['Rudder'] = [r]; turning['Wheel'] = [(w, V3(0, QUARTER + .98, 5.5))]; return out, turning, places
def finish(out, turning, rays=20):
    shaded([o for f, q in out.items() if f != 'Rigging' for o in q], rays); [shaded([o], 14, .3, .4) for o in out['Rigging']]
    for f, q in turning.items(): [shaded([o], rays, .3, .35) for o, _ in q]
if __name__ == '__main__':
    for n in [int(a) for a in ARGS] or (1, 2, 3):
        reset(n); out, turning, places = everything(n); finish(out, turning)
        for f, q in out.items(): save(f'Ship/{f}_{n}', q + [spot(k, v) for k, v in places.get(f, {}).items()])
        for f, q in turning.items(): save(f'Ship/{f}_{n}', [o for o, _ in q])
