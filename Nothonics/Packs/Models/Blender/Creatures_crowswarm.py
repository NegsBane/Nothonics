"""A swarm of crows: the crow of Creatures_crow.py with fewer triangles, nine times, each on a bone of its own and at another point of its wings' beat: bl.sh Creatures_crowswarm.py [CrowSwarm_1 …]
Make them again after the crow: they have its shape (Shapes/crow.npz) and its picture (Creatures_Crow)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_crow import *
import copy as copies
SIZE = .27 # against the crow alone
def light_crow():
    """One crow with spread wings, its feet drawn up out of sight."""
    B = Body('bird', .006, 5, own={i: at(*p) for i, p in enumerate(JOINTS)}, tucks=True); S = Shape(B, 'crow', SCALE, MOVE)
    S.part('skin', 300, None, 0, keep=[(at(0, -290, 890), .11, .8)]); S.part('beak', 40, None, 3); S.part('eyes', 24, None, 3); S.part('tail', 60, None, 10); spread(S, segments=2, arm=(7, 3)); S.reuse(PIC); return S
def swarm(n):
    base = light_crow().P; J = np.array([at(*p) for p in JOINTS]); q = np.random.RandomState(20 + n); B = Body('s_crow', .006, 330 + n); S = Shape(B, 'crow', SCALE, MOVE); S.name = PIC; middle = np.array(at(0, 60, 540))
    level = rot((1, 0, 0), -27) # in the air its body lies flatter than on the ground
    for j in range(1, B.n):
        beat = (j * .382 + .13 * n) % 1; up = 34 * math.cos(beat * math.tau) + 6; late = 30 * math.cos(beat * math.tau - .9); s = SIZE * q.uniform(.90, 1.12) * (1, 1.06, .96)[n - 1]; roll = rot((0, 1, 0), q.uniform(-9, 9)); dive = rot((1, 0, 0), q.uniform(-10, 8)); back = q.uniform(-8, 10) + max(0, -late) * .35
        for name, o in base.items():
            p = copies.copy(o); V, N = o['V'].copy(), o['N'].copy()
            if name.startswith('spread'): # the arm goes, and the hand after it
                m = 1 if name.endswith('spread1') else -1; a, w = J[14 if m > 0 else 12], J[15 if m > 0 else 13]; k = o['W'][:, [13, 15]].sum(1)[:, None]; H = rot((0, 1, 0), -m * late * .8); V = V * (1 - k) + ((V - w) @ H.T + w) * k; N = unit_(N * (1 - k) + (N @ H.T) * k); A_ = rot((0, 0, 1), -m * back) @ rot((0, 1, 0), -m * up) @ rot((1, 0, 0), 27 - 4); V = (V - a) @ A_.T + a; N = N @ A_.T
            M = roll @ dive @ level; p['V'] = (V - middle) @ M.T * s + B.J[j]; p['N'] = N @ M.T; p['W'] = B.weights(V, int(j)); S.P[f'{name} {j}'] = p; S.order.append(f'{name} {j}')
    S.put(); B.finish('Creatures/CrowSwarm_%d' % n, ground=False, reach=.06, floor=.6)
if __name__ == '__main__':
    for n in (1, 2, 3):
        if not ARGS or 'CrowSwarm_%d' % n in ARGS: swarm(n)
