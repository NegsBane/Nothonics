"""Builds and shows in one go: bl.sh BeastRun.py AnimalsHorses:Horse_1+Horse_2 show:out.png+turn=-120+Beasts/Horse_*  (module:name+name, or module: for all; show: with + between)"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import importlib, fnmatch, traceback
for a in ARGS:
    m, _, rest = a.partition(':'); L = [q for q in rest.split('+') if q]
    if m == 'show':
        import BeastShow; BeastShow.show(L); continue
    M = importlib.import_module(m)
    for n in M.MAKE:
        if not L or any(fnmatch.fnmatch(n, q) for q in L):
            reset()
            try: M.make(n)
            except Exception: traceback.print_exc(); print('## failed', n)
