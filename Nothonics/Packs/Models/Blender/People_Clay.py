"""The clay of heads from several sides, in gray, before anything is made of it: bl.sh People_Clay.py out.png 0.27 0,35,90 HeadOwnHumanF_1 …
(how many meters across; degrees: 0 from the front; a row for each head)"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleOwn import *
from PeopleLooks import HEADS
from PeopleDragon import DRAGONS
HEADS.update(DRAGONS)
out=ARGS[0]; s=float(ARGS[1]); yaws=[float(v) for v in ARGS[2].split(',')]; N=300; rows=[]
for n in ARGS[3:]:
    q=HEADS[n]; F=q['clay'](q) if 'clay' in q else visage(q); row=[]; E=lm(q)
    for yaw in yaws:
        a=math.radians(yaw); f=np.array([math.sin(a),math.cos(a),0]); r=np.array([math.cos(a),-math.sin(a),0]); X,Z=np.meshgrid(np.linspace(-s/2,s/2,N),np.linspace(s/2,-s/2,N)); C=np.array([0,.03,.085]); P=C+X.ravel()[:,None]*-r+Z.ravel()[:,None]*[0,0,1]+f*.25; alive=np.ones(len(P),bool)
        for _ in range(110):
            i=np.nonzero(alive)[0]
            if not len(i): break
            d=F(P[i]+HO); P[i]-=f*np.clip(d,0,.03)[:,None]*.75; alive[i]=(d>8e-5)&(((P[i]-C)@f)>-.2)
        hit=F(P+HO)<1e-3; G=F.grad(P+HO,.0006); L=f*.6+r*-.45+np.array([0,0,.65]); L/=np.linalg.norm(L); c=(.12+.88*np.clip(G@L*.75+.25,0,1)); c[~hit]=.3; row.append(c.reshape(N,N))
    rows.append(np.concatenate(row,1))
A=np.concatenate(rows,0)[::-1]; im=bpy.data.images.new('a',A.shape[1],A.shape[0]); im.pixels.foreach_set(np.stack([A,A,A,np.ones_like(A)],2).astype(np.float32).ravel()); im.filepath_raw=out; im.file_format='PNG'; im.save()
