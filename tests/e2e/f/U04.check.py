# Measures the films of U04 (one picture per drawn frame): the moving part must be SEEN at many places between start and end, pass its target or settle on it, and stop.
import sys, glob
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
edge={}
def place(name,im):      # x of the moving part, measured in the picture
    a=np.asarray(im.convert('RGBA')).astype(float); al=a[...,3:]/255; rgb=a[...,:3]*al; r,g,b=rgb[...,0],rgb[...,1],rgb[...,2]
    if name=='switch': m=(r>225)&(g>225)&(b>225)&(al[...,0]>.9)
    else: m=(g-r>60)&(g<150)&(al[...,0]>.9)      # accent colour: marker, filled part of the slider
    xs=np.nonzero(m.sum(0)>=(4 if name=='slider' else im.height*.35))[0]
    if len(xs)==0: return None
    edge.setdefault(name,[]).append(min(xs.min(),im.width-1-xs.max()))
    return float(xs.max()) if name=='slider' else float(xs.min()+xs.max())/2
for name,least in (('switch',10),('segments',60),('slider',50),('tabs',300)):
    p=[place(name,Image.open(f)) for f in sorted(glob.glob(f'{o}/film_{name}_*.png'))]; p=[x for x in p if x is not None]
    if len(p)<12: print('FAIL',name,len(p),'usable pictures'); bad=1; continue
    s,e=p[0],p[-1]; d=e-s; q=[(x-s)/d if d else 0 for x in p]
    between=len({round(x) for x,t in zip(p,q) if .03<t<.97}); biggest=max((abs(y-x) for x,y in zip(q,q[1:])),default=1); rest=max(abs(t-1) for t in q[-4:])
    if name in('segments','tabs') and min(edge[name])<1: print('FAIL',name,'the marker runs over the edge of its strip'); bad=1
    ok=abs(d)>=least and between>=4 and biggest<.6 and rest<.02; bad|=not ok
    print('PASS' if ok else 'FAIL',name,f'{len(p)} pictures, x {s:.0f} -> {e:.0f}, {between} different places in between, largest step {biggest*100:.0f} %, furthest {max(q)*100:.1f} %, at rest within {rest*100:.1f} %')
sys.exit(int(bad))
