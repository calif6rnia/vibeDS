# The kept 2D layers against filtering everything for every picture, see UILAYER.txt
import sys,numpy as np
from PIL import Image
o=sys.argv[1]; bad=0; L=lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int); last={}
for s in ('a','menu','town','join'):
    moved=0
    for k in range(1,5):
        a,b=L(f'{s}{k}_kept'),L(f'{s}{k}_all'); d=np.abs(a-b).max(2); ok=d.max()<=3 and a.std()>8; bad|=not ok
        print(f'{"OK  " if ok else "FAIL"} {s}{k}: mean difference {d.mean():.4f} of 255, largest {d.max()}, contrast {a.std():.0f}')
        if s in last: moved+=np.abs(last[s]-a).max()>40
        last[s]=a
    print(('OK  ' if moved else 'FAIL'),f'{s}: the picture changed between {moved} of 3 moments'); bad|=not moved
sys.exit(bad)
