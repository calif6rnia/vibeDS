# The 3D scene must be complete with every Edge smoothing value in main view, PiP and settings preview, saved before the start or changed live; more samples must come closer to 8x.
import sys,re,json,numpy as np
from PIL import Image,ImageFilter
o=sys.argv[1]; bad=0
m=re.search(r'= PIP (\[.*\])',open(o+'/X09_b.log',encoding='utf8').read()); x,y,w,h=map(round,json.loads(m[1]))
boxes={'main':(0,0,1280,720),'pip':(x+12,y+12,x+w-12,y+h-12),'menu':(836,232,1216,442)}   # menu: the live preview on the Graphics page
def load(n,v): return Image.open(f'{o}/{n}_{v}.png').convert('RGB').crop(boxes[v])
def arr(i): return np.asarray(i).astype(float)
def soft(i): return arr(i.filter(ImageFilter.BoxBlur(4)))
for v in boxes:
    L={k:load(f'live{k}',v) for k in(0,2,4,8)}; S={k:load(f'start{k}',v) for k in(0,2,4,8)}
    keep=np.ones(L[8].size[::-1],bool)
    if v=='main': keep[320:400,560:720]=False       # the "Paused" badge
    ref=soft(L[8]); near={k:np.abs(arr(L[k])-arr(L[8])).mean(2)[keep].mean() for k in(0,2,4)}
    # a missing 3D layer leaves flat colour or the clear colour: the lower half of the picture (ground, trees) must have detail
    g=arr(L[8].convert('L')); det=lambda i:np.abs(np.diff(arr(i.convert('L'))[len(g)//3:],axis=1)).mean(); d8=det(L[8])
    for n,D in(('live',L),('start',S)):
        for k,i in D.items():
            off=(np.abs(soft(i)-ref).max(2)>24)[keep].mean(); r=det(i)/d8; ok=off<.03 and .6<r<1.8 and d8>1; bad|=not ok
            print('ok  ' if ok else 'BAD ',f'{v} {n} {k}x: {off*100:.2f}% of the picture differs from 8x, detail {r:.2f} of 8x')
    ok=near[0]>near[2]>near[4]>.01; bad|=not ok
    print('ok  ' if ok else 'BAD ',v,'distance to 8x: '+', '.join(f'{k}x {q:.3f}' for k,q in near.items()))
sys.exit(int(bad))
