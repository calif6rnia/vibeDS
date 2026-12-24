# Matched close-ups of the player's face (eyes, nose, mouth): only the texture scale differs. Edge transitions must get steeper with the scale.
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; box=(560,392,715,480)
L={k:np.asarray(Image.open(f'{o}/{k}.png').convert('L').crop(box)).astype(float) for k in ('raw','x1','x2','x4','x4b')}
def sharp(a): # mean of the strongest 3% gradients, grey levels per screen pixel
    g=np.hypot(a[1:-1,2:]-a[1:-1,:-2],a[2:,1:-1]-a[:-2,1:-1])/2; g=np.sort(g.ravel()); return g[-len(g)*3//100:].mean()
s={k:sharp(v) for k,v in L.items()}; d=lambda a,b: np.abs(L[a]-L[b]).mean()
print('edge steepness', {k:round(v,1) for k,v in s.items()})
print('mean difference x1/x2 %.2f x2/x4 %.2f x1/x4 %.2f raw/x4 %.2f, x4 restored %.4f'%(d('x1','x2'),d('x2','x4'),d('x1','x4'),d('raw','x4'),d('x4','x4b')))
ok=[('2x sharper than 1x',s['x2']>s['x1']*1.15),('4x sharper than 1x',s['x4']>s['x1']*1.3),('4x at least as sharp as 2x',s['x4']>s['x2']*1.02),('4x differs from 2x',d('x2','x4')>.3),('raw pixels differ from 4x',d('raw','x4')>1.5),('switching back restores the picture',d('x4','x4b')<.05)]
for n,v in ok: print('PASS' if v else 'FAIL',n)
sys.exit(not all(v for _,v in ok))
