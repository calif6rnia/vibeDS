# Matched close-ups (same frozen frame, only the filter differs): cubic must follow edges instead of drawing texel steps.
# The reference (1:27) shows soft edges with smooth contours, so steepness only has a floor: at most 10% softer than Soft (measured: 3 to 5% softer).
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; boxes={'face':(560,392,715,480),'shirt':(600,490,690,545)}; names=('raw','soft','cubic','painted','cubic_b')
im={k:Image.open(f'{o}/{k}.png').convert('RGB') for k in names}
def blur(a,s):
    r=int(3*s); k=np.exp(-.5*(np.arange(-r,r+1)/s)**2); k/=k.sum()
    for ax in (0,1): a=np.apply_along_axis(lambda v:np.convolve(np.pad(v,r,'edge'),k,'valid'),ax,a)
    return a
def grad(a): return np.gradient(blur(a,.6))
def steep(a): # mean of the strongest 3% gradients
    y,x=np.gradient(a); g=np.sort(np.hypot(x,y).ravel()); return g[-len(g)*3//100:].mean()
def stairs(a): # share of edge energy that points away from the local edge normal: texel steps raise it, a clean contour lowers it
    y,x=grad(a); E,G,F=blur(x*x,2.5),blur(y*y,2.5),blur(x*y,2.5); d=np.sqrt((E-G)**2+4*F*F); w=E+G; m=w>np.quantile(w,.6); return ((E+G-d)/2)[m].sum()/w[m].sum()
ok=[]; tot={}
for b,box in boxes.items():
    L={k:np.asarray(im[k].convert('L').crop(box)).astype(float) for k in names}
    S={k:steep(v) for k,v in L.items()}; J={k:stairs(v) for k,v in L.items()}; d=lambda p,q:np.abs(L[p]-L[q]).mean()
    print(b,'steepness',{k:round(float(v),1) for k,v in S.items()}); print(b,'stairs   ',{k:round(float(v),4) for k,v in J.items()})
    print(b,'difference cubic to raw %.2f soft %.2f painted %.2f restored %.4f'%(d('cubic','raw'),d('cubic','soft'),d('cubic','painted'),d('cubic','cubic_b')))
    ok+=[(b+': at most 10% softer than Soft',S['cubic']>S['soft']*.9),(b+': under 60% of the steps of raw pixels',J['cubic']<J['raw']*.6),(b+': at least 10% fewer steps than Soft',J['cubic']<J['soft']*.9),(b+': differs from every other filter',min(d('cubic',k) for k in ('raw','soft','painted'))>.2),(b+': reselecting restores the picture',d('cubic','cubic_b')<.05)]
s=Image.new('RGB',(4*480,560))
for i,k in enumerate(names[:4]): s.paste(im[k].crop((560,392,720,579)).resize((480,560),Image.NEAREST),(i*480,0))
s.save(f'{o}/crops.png')
for n,v in ok: print('PASS' if v else 'FAIL',n)
sys.exit(not all(v for _,v in ok))
