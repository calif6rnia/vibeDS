# Replacement trees against the original trees of the same frozen frame: they must differ in shape but keep the brightness and the snow cover.
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0; seen=0
def load(n):
    a=np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(float).copy(); h,w=a.shape[:2]; a[int(h*.44):int(h*.56),int(w*.42):int(w*.58)]=0; return a   # "Paused" badge
for g in ('w1','w2','town'):
    a,b=load(g+'_on'),load(g+'_off'); m=np.abs(a-b).max(2)>24; f=m.mean()
    if f<.01: print(f'{g}: no trees in view ({f:.3f} changed)'); bad+=g=='town'; continue
    L=lambda x:(x@[.3,.59,.11])[m]; la,lb=L(a).mean(),L(b).mean(); r=la/lb
    # snow under the night light is the bright, strongly blue tone of the same picture
    t=np.percentile(b@[.3,.59,.11],90)*.85; sa,sb=(L(a)>t).mean(),(L(b)>t).mean(); s=sa/max(sb,1e-3); ok=.50<r<.90 if g=='town' else .80<r<1.25 and s>.70   # 'town' is a night scene: there the crowns follow the trailer, which is darker than the original artwork (measured in P16n), so it has its own range
    print(f'{g}: changed {f:.3f}  brightness {la:.0f} / original {lb:.0f} = {r:.2f}  bright cover {sa:.2f} / {sb:.2f} = {s:.2f}  {"ok" if ok else "BAD"}'); bad+=not ok; seen+=g!='town'
if not seen: print('no winter trees seen on the title screen'); bad+=1
# Cherry blossom (6 April) and midsummer trees by day: new shape, same brightness and same leaf colour as the original artwork.
for g in ('spring','summer'):
    n=0
    for i in '1234':
        a,b=load(f'{g}{i}_on'),load(f'{g}{i}_off'); m=np.abs(a-b).max(2)>24; f=m.mean()
        if f<.02: continue
        n+=1; ca,cb=a[m].mean(0),b[m].mean(0); r=ca.sum()/cb.sum(); d=np.abs(ca/ca.sum()-cb/cb.sum()).max()
        pink=lambda x:((x[m][:,0]>x[m][:,1]*1.25)&(x[m][:,2]>x[m][:,1]*1.05)).mean(); pa,pb=pink(a),pink(b); ok=.8<r<1.25 and d<.05 and (g!='spring' or pa>.15)
        print(f'{g}{i}: changed {f:.3f}  brightness ratio {r:.2f}  colour shift {d:.3f}  pink {pa:.2f} / {pb:.2f}  {"ok" if ok else "BAD"}'); bad+=not ok
    if n<2: print(f'{g}: replaced trees seen in only {n} pictures'); bad+=1
sys.exit(bool(bad))
