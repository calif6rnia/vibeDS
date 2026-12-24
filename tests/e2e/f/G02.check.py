# "Between" is measured as motion: the shift from the neighbour before to the middle frame has to be about half of the shift between both neighbours.
import sys,cv2,numpy as np
O=sys.argv[1]; bad=0
def chk(ok,m):
    global bad; print(('ok   ' if ok else 'FAIL ')+m); bad|=not ok
def flow(a,b): return cv2.calcOpticalFlowFarneback(a,b,None,.5,4,25,4,7,1.5,0)
def triple(a,m,b):                                       # difference to both neighbours, share of the motion done at the middle frame
    D=lambda x,y: float(np.abs(x.astype(float)-y).mean()); f=flow(a,b); g=flow(a,m); s=np.hypot(f[...,0],f[...,1]); w=s>max(.6,np.percentile(s,60))
    return D(a,m),D(m,b),D(a,b),float((f[w]*g[w]).sum()/max(1e-6,(f[w]**2).sum())),float(np.median(s[w])) if w.any() else 0
g=lambda i: cv2.cvtColor(i,cv2.COLOR_BGR2GRAY)
V=[g(cv2.imread(O+f'/on{i}.png')[90:560,150:1130]) for i in range(4)]
R=[triple(V[i],V[i+1],V[i+2]) for i in (0,1)]
for i,r in enumerate(R): print(f'     view, frames {30+i} to {32+i}: difference to neighbours {r[0]:.2f} and {r[1]:.2f}, neighbours {r[2]:.2f}, motion {r[4]:.1f} px, done at the middle {r[3]:.2f}')
chk(all(r[0]>.3 and r[1]>.3 and .3<r[3]<.7 for r in R),'view: every single step is a new picture and the middle one lies between its neighbours')
def vid(f):
    c=cv2.VideoCapture(O+'/'+f); r=[]
    while 1:
        k,i=c.read()
        if not k: return r
        r.append(cv2.resize(g(i),(960,540),interpolation=cv2.INTER_AREA))
def stats(f):
    v=vid(f); d=np.array([np.abs(v[i+1].astype(float)-v[i]).mean() for i in range(20,len(v)-6)]); return v,d
v,d=stats('on.mp4'); T=[triple(v[i-1],v[i],v[i+1]) for i in range(24,44)]; sh=np.array([t[3] for t in T]); lo=min(min(t[0],t[1]) for t in T)
chk(lo>.3,f'export, setting on: every frame differs from both neighbours (smallest difference {lo:.2f})'); chk(.4<np.median(sh)<.6 and ((sh>.25)&(sh<.75)).mean()>=.9,f'and lies between them: motion done at the middle frame {np.median(sh):.2f} (from {sh.min():.2f} to {sh.max():.2f}), median movement {np.median([t[4] for t in T]):.1f} px')
_,e=stats('off.mp4'); a,b=float((e<.3).mean()),float((d<.3).mean()); chk(a>=.45 and b==0,f'export, setting off: {a*100:.0f} % of the video frames only repeat the one before; on: {b*100:.0f} %')
sys.exit(bool(bad))
