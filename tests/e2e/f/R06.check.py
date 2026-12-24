# The camera every shown frame was drawn with, against an independent evaluation of the keyed path. The replay time is recovered from the yaw alone, so the other values are real checks.
import sys,re,json
import numpy as np
from PIL import Image
O=sys.argv[1]; t=open(O+'/R06.log',encoding='utf8').read(); bad=0
def chk(ok,m):
    global bad; print(('ok   ' if ok else 'FAIL ')+m); bad|=not ok
K=json.loads(re.search(r'gameInfo\.keysOut = (\[.*\])',t)[1]); S=np.array(json.loads(re.search(r'gameInfo\.trace = (\[.*\])',t)[1]),float)
x=[k['frame'] for k in K]
def path(n,log=False):                                 # flat at both ends, monotone in between
    y=np.array([k[n] for k in K],float); y=np.log(y) if log else y; h=np.diff(x); d=np.diff(y)/h
    m=np.zeros(3); m[1]=0 if d[0]*d[1]<=0 else (3*(h[0]+h[1]))/((2*h[1]+h[0])/d[0]+(h[1]+2*h[0])/d[1])
    def f(q):
        q=np.clip(q,x[0],x[-1]); i=np.clip(np.searchsorted(x,q,'right')-1,0,1); H=h[i]; s=(q-np.array(x)[i])/H
        r=(2*s**3-3*s**2+1)*y[i]+(s**3-2*s**2+s)*H*m[i]+(3*s**2-2*s**3)*y[i+1]+(s**3-s**2)*H*m[i+1]; return np.exp(r) if log else r
    return f
P={n:path(n,n=='zoom') for n in ('yaw','pitch','zoom','panX')}; col={'yaw':3,'pitch':4,'zoom':5,'panX':6}
ms=S[:,0]-S[0,0]; g=np.linspace(0,x[-1]+5,60000); Y=np.stack([P[n](g) for n in col],1); w=np.array([1,3,30,20.])
idx=[]; res=[]
for r in S:
    e=np.abs((Y-r[[col[n] for n in col]])*w).max(1); i=int(e.argmin()); idx.append(g[i]); res.append(e[i])
T=np.array(idx); mv=(T>x[0]+1)&(T<x[-1]-1)&(np.abs(T-x[1])>1.5); n=int(mv.sum()); E=np.array(res)
chk(n>=10 and np.unique(np.round(S[mv,3],4)).size>=10,f'{n} frames shown while the camera moves during playback, {np.unique(np.round(S[mv,3],4)).size} different angles (of {len(S)} traced)')
chk(E.max()<.03,f'yaw, pitch, zoom and pan of every shown frame lie on the keyed path at one common time: worst error {E.max():.4f} degrees')
a,b=np.polyfit(ms[mv],T[mv],1); off=T[mv]-(a*ms[mv]+b)
chk(np.diff(T[mv]).min()>-.05,f'time never runs backwards: smallest step {np.diff(T[mv]).min():.3f} frames')
print(f'     path time runs at {a*1000:.2f} frames per second (59.83 = real time), deviation from a straight line: median {np.median(np.abs(off)):.2f}, worst {np.abs(off).max():.2f} frames; shown {1000*n/(ms[mv][-1]-ms[mv][0]):.0f} fps')
st=np.diff(S[mv,3]); dt=np.diff(T[mv]); vmax=max(np.abs(np.gradient(P['yaw'](g),g))); chk(np.abs(st).max()<=vmax*max(1,dt.max())+.05,f'no jump: largest yaw step {np.abs(st).max():.2f} degrees for {dt.max():.2f} frames (path speed at most {vmax:.2f} degrees per frame)')
im=lambda f: np.asarray(Image.open(O+'/'+f).convert('RGB').resize((320,200),Image.BOX)).astype(float)[20:120]
d=np.abs(im('play1.png')-im('start.png')).mean(); chk(d>8,f'picture during playback differs from the start: mean {d:.1f}')
d=np.abs(im('play1.png')-im('key2.png')).mean(); e=np.abs(im('start.png')-im('key2.png')).mean(); chk(d<e,f'shot near key 2 during playback is nearer to the paused key 2 ({d:.1f}) than the start is ({e:.1f})')
sys.exit(bool(bad))
