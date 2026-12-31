"""Pictures of the suits in their colors: bl.sh ArmorShots.py out.png [turns=] [px=] [z=] ScaleMailM FullPlateF … """
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleShots import *
import Armor_Suits as A
opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = [a for a in ARGS[1:] if '=' not in a]; there = [n for n in names if os.path.exists(os.path.join(ASSETS, 'Models', 'People', n + '_1.glb'))]; print('missing', set(names) - set(there))
def who(n): x = n[-1]; long = n[:-1] in ('WardedRobes', 'CeremonialRobes'); return f'Body{x}_1+Head{x}_2+EarsRound_1+HairShort_1+{n}_1+HandsOpen{x}_1+' + ('Slippers_1' if long else f'Trousers{x}_1+Boots_1')
px = tuple(int(q) for q in opt.get('px', '300,560').split(',')); turns = [float(q) for q in opt.get('turns', '150').split(',')]
t = tiles([who(n) for n in there], px, turns, opt.get('pose', 'rest').split(','), tuple(float(q) for q in opt.get('z', '0,1.86').split(',')), samples=10, tints=[A.tints(n[:-1]) for n in there]); sheet(t, px, min(len(t), int(opt.get('cols', 8))), ARGS[0]); print('##', len(t), 'pictures')
