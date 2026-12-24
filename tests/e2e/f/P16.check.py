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
    t=np.percentile(b@[.3,.59,.11],90)*.85; sa,sb=(L(a)>t).mean(),(L(b)>t).mean(); s=sa/max(sb,1e-3); ok=.80<r<1.25 and (g=='town' or s>.70)
    print(f'{g}: changed {f:.3f}  brightness {la:.0f} / original {lb:.0f} = {r:.2f}  bright cover {sa:.2f} / {sb:.2f} = {s:.2f}  {"ok" if ok else "BAD"}'); bad+=not ok; seen+=g!='town'
if not seen: print('no winter trees seen on the title screen'); bad+=1
sys.exit(bool(bad))
