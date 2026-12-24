# Matched close-ups (same frozen frame, only the filter differs). Painted = directional cubic followed by the Kuwahara pass.
# A Kuwahara filter flattens the inside of colour areas AND sharpens their edges; a blur or a sharpen filter can only do one of the two.
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; boxes={'face':(560,392,715,480),'shirt':(600,490,690,545)}; names=('raw','cubic','painted','default')
im={k:Image.open(f'{o}/{k}.png').convert('RGB') for k in names}
def blur(a,s):
    r=int(3*s); k=np.exp(-.5*(np.arange(-r,r+1)/s)**2); k/=k.sum()
    for ax in (0,1): a=np.apply_along_axis(lambda v:np.convolve(np.pad(v,r,'edge'),k,'valid'),ax,a)
    return a
def grads(a): y,x=np.gradient(a); return np.sort(np.hypot(x,y).ravel())
def edge(a): g=grads(a); return g[-len(g)*3//100:].mean() # steepness: mean of the strongest 3% gradients
def tone(a): return np.quantile(grads(a),.75)             # unrest inside the areas and beside the edges
def stairs(a): # share of edge energy that points away from the local edge normal: texel steps raise it
    y,x=np.gradient(blur(a,.6)); E,G,F=blur(x*x,2.5),blur(y*y,2.5),blur(x*y,2.5); d=np.sqrt((E-G)**2+4*F*F); w=E+G; m=w>np.quantile(w,.6); return ((w-d)/2)[m].sum()/w[m].sum()
ok=[]
for b,box in boxes.items():
    L={k:np.asarray(im[k].convert('L').crop(box)).astype(float) for k in names}
    S,U,J=({k:float(f(v)) for k,v in L.items()} for f in (edge,tone,stairs)); r=np.abs(L['painted']-L['default']).mean()
    for n,q in (('steepness',S),('unrest',U),('stairs',J)): print(b,n,{k:round(v,4) for k,v in q.items()})
    print(b,'difference painted to cubic %.2f, to raw %.2f, to the default picture %.4f'%(np.abs(L['painted']-L['cubic']).mean(),np.abs(L['painted']-L['raw']).mean(),r))
    ok+=[(b+': edges at least 15% steeper than Cubic',S['painted']>S['cubic']*1.15),(b+': areas at least 20% calmer than Cubic',U['painted']<U['cubic']*.8),(b+': areas calmer than raw pixels',U['painted']<U['raw']*.85),(b+': under 60% of the steps of raw pixels',J['painted']<J['raw']*.6),(b+': reselecting gives the default picture again',r<.05)]
s=Image.new('RGB',(3*640,748))
for i,k in enumerate(names[:3]): s.paste(im[k].crop((560,392,720,579)).resize((640,748),Image.NEAREST),(i*640,0))
s.save(f'{o}/crops.png')
for n,v in ok: print('PASS' if v else 'FAIL',n)
sys.exit(not all(v for _,v in ok))
