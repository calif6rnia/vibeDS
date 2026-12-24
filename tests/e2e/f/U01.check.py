# Red | blue card behind the window: each half of the screen picture must take the colour of its side, only while the backdrop is on and no game is shown.
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def shift(n,box):    # (red-blue) of the left minus the same of the mirrored right half
    a=np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(float); h,w,_=a.shape; x0,x1,y0,y1=[int(v*s) for v,s in zip(box,(w,w,h,h))]
    d=a[...,0]-a[...,2]; return np.median(d[y0:y1,x0:x1])-np.median(d[y0:y1,w-x1:w-x0]), a
# The drawn background has its own small left-right gradient (about 4 levels), hence the limit of 8 when off.
M=(.004,.022,.35,.75); P=(.05,.20,.88,.94)      # bare margin; empty foot of the page panel
for n,on in (('light_active',1),('dark_active',1),('dark_library',1),('dark_off',0),('game',0)):
    m,a=shift(n,M); p,_=shift(n,P) if n not in('game','dark_library') else (0,0); g=n in('game','dark_library')
    ok=(m>50 and (g or p>6)) if on else (abs(m)<8 and abs(p)<4); bad|=not ok
    print(('PASS' if ok else 'FAIL'),n,f'margin {m:.1f}',('' if g else f'panel {p:.1f}'))
sys.exit(int(bad))
