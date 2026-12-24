"""The test ROM draws a red ball where the console says the pen is: its centre must be under the pointer in every layout."""
import sys
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def load(n): return np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int)
for n,x,y in [('single',200,100),('pip',1035,126),('enlarged',438,248),('stacked',440,450),('side',800,280),('touch_first',160,280),
              ('rot90',490,200),('rot180',200,100),('rot270',490,200),('tap',400,300),('resized',700,500)]:
    a=load(n); m=(a[...,0]>110)&(a[...,0]-a[...,1]>50)&(a[...,0]-a[...,2]>50); m[:66,a.shape[1]//2-170:a.shape[1]//2+170]=False; ys,xs=np.nonzero(m)  # the toolbar has a small red record dot: keep what lies around the median
    if len(xs): k=(abs(xs-np.median(xs))<110)&(abs(ys-np.median(ys))<110); xs,ys=xs[k],ys[k]
    if len(xs)<60: print(n,'NO BALL',len(xs)); bad=1; continue
    cx,cy=(xs.min()+xs.max())/2,(ys.min()+ys.max())/2; ok=abs(cx-x)<=7 and abs(cy-y)<=7; bad|=not ok
    print(f'{n}: pointer {x},{y} ball {cx:.0f},{cy:.0f}','ok' if ok else 'BAD')
b,c,d=load('ww_before'),load('ww_notouch'),load('ww_tap')
s=lambda p,q:float((abs(p-q).max(2)>40).mean()*100)
print(f'wild world changed pixels: idle {s(b,c):.2f}% after tap {s(c,d):.2f}%'); bad|=not(s(c,d)>25 and s(b,c)<10)
def name(n): # dark letters of the typed name: right end and pixel count
    a=load(n)[262:298,872:1100]; ys,xs=np.nonzero(a.max(2)<70); return xs.max()+872,len(xs)
r=[tuple(map(int,name(n))) for n in ['ww_tap']+[f'ww_k{k}' for k in range(1,7)]]; ink=[v[1] for v in r]
# the first tap only puts the game's hand cursor away; then each backspace removes one letter and d, w add one each
ok=ink[1]>ink[2]+30>ink[3]+60>ink[4]+90 and ink[5]>ink[4]+30 and ink[6]>ink[5]+30 and r[6][0]>r[5][0]>r[4][0]; bad|=not ok
print('name (right edge, ink) after each tap:',r,'ok' if ok else 'BAD')
sys.exit(int(bad))
