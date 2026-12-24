# Palms, cedars and fruit trees (put on the tree tiles of the test town by a cheat code) with replacement models on and off in the same frozen frame:
# colour shift below .05, brightness of palms and cedars within 25 %. The fruit trees are broadleaf crowns in a night scene: they follow the trailer like P16's 'town' (.50 to .90).
# Fruit: at the place of five fruits of the original picture ours shows the same colour (within 20 degrees of hue), quieter than the original, never washed out.
import sys,colorsys
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def load(n):
    a=np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(float).copy(); h,w=a.shape[:2]; a[int(h*.44):int(h*.56),int(w*.42):int(w*.58)]=0; return a   # "Paused" badge
for g in ('palm','cedar','fruit'):
    a,b=load(g+'_on'),load(g+'_off'); m=np.abs(a-b).max(2)>24; f=m.mean()
    if f<.02: print(f'{g}: no replaced trees in view ({f:.3f} changed)'); bad+=1; continue
    ca,cb=a[m].mean(0),b[m].mean(0); r=ca.sum()/cb.sum(); d=np.abs(ca/ca.sum()-cb/cb.sum()).max(); ok=(.5<r<.9 if g=='fruit' else .8<r<1.25) and d<.05; t=''
    if g=='fruit':
        for x,y in ((774,166),(868,243),(706,292),(1160,420),(1106,575)):
            u,v=[q[y-6:y+7,x-6:x+7].mean((0,1)) for q in (a,b)]; hu,hv=[colorsys.rgb_to_hsv(*(c/255))[0]*360 for c in (u,v)]; dh=abs((hu-hv+180)%360-180); q=u.max()/v.max(); f1=dh<20 and .45<q<1.2 and u.max()>70 and u.min()<.5*u.max(); ok&=f1; t+=f'  fruit {u.round()} / {v.round()} hue {dh:.0f}{"" if f1 else " BAD"}'
    print(f'{g}: changed {f:.3f}  brightness ratio {r:.2f}  colour shift {d:.3f}{t}  {"ok" if ok else "BAD"}'); bad+=not ok
sys.exit(bool(bad))
