import sys,numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int)
def cmp(a,b,mean,share):
    global bad
    d=np.abs(L(a)-L(b)).max(2); m=d.mean(); s=(d>16).mean(); ok=m<=mean and s<=share; bad|=not ok
    print(f'{"OK  " if ok else "FAIL"} {a} / {b}: mean difference {m:.3f} of 255, {100*s:.3f} % of the pixels differ by more than 16, largest {d.max()}')
    Image.fromarray(np.clip(d*8,0,255).astype('uint8')).save(f'{o}/diff_{a}_{b}.png')
cmp('a_old','a_old2',.6,.004); cmp('a_old','a_new',.6,.004); cmp('b_old','b_new',.3,.002)
sys.exit(bad)
