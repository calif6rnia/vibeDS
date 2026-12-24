# Remaster against Standard at the same paused moment: same layout (nothing missing), and pictures that are not all black.
import sys,os
import numpy as np
from PIL import Image
D=sys.argv[1]; bad=0
def pic(n):
    a=np.asarray(Image.open(os.path.join(D,n)).convert('RGB').resize((160,120),Image.BOX)).astype(float)
    return np.concatenate([a[1:55,42:118],a[66:119,42:118]])        # the two screens, without the "Paused" label
for g in ('aai','gk2','scr','toon'):
    lit=0; kinds=set()
    for i in '1234':
        r,s=pic(f'{g}_{i}_rem.png'),pic(f'{g}_{i}_std.png'); d=np.abs(r-s).max(axis=2)
        far=float((d>70).mean()*100); m=float(d.mean()); lit+=s.max()>60; kinds.add(s.round(-1).astype(int).tobytes())
        ok=far<2 and m<14; bad+=not ok
        print('ok  ' if ok else 'FAIL',g,i,f'mean difference {m:.1f}, far off {far:.2f} % of cells, brightest {s.max():.0f}')
    ok=lit>=3 and (g not in('aai','gk2') or len(kinds)>=3); bad+=not ok
    print('ok  ' if ok else 'FAIL',g,f'{lit} of 4 moments show a picture, {len(kinds)} different')
sys.exit(bad>0)
