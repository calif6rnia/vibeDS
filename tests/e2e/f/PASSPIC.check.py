import sys,numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int)
for n in ('day','night','town'):
    for k in ('','_flat'):
        a,b=L(f'{n}{k}_old'),L(f'{n}{k}_new'); d=np.abs(a-b).max(2); m=d.mean(); s=(d>16).mean(); ok=m<.5 and s<=.002 and a.std()>8; bad|=not ok
        print(f'{"OK  " if ok else "FAIL"} {n}{k}: mean difference {m:.4f} of 255, {100*s:.4f} % of the pixels differ by more than 16, largest {d.max()}, contrast of the picture {a.std():.0f}')
        Image.fromarray(np.clip(d*16,0,255).astype('uint8')).save(f'{o}/diff_{n}{k}.png')
sys.exit(bad)
