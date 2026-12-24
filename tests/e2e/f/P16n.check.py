# Crowns in the dark, far fruit and the winter night. The trailer has crown luminance p2/50/98 = 12/52/131, mean 92,51,23; before this check ours had 11/95/199.
# At night the trailer counts: p50 50-58, p90 100-110, p98 135-150, about 10 % above 110; the limits here allow a few steps of noise around that. Fruit in the crown is quieter than the leaves. Daytime crowns: P16.
import sys,colorsys
import numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def crop(n,b): return np.asarray(Image.open(f'{o}/{n}.png').convert('RGB').crop(b)).astype(float)
def say(ok,t):
    global bad; print(('ok  ' if ok else 'BAD ')+t); bad+=not ok
def lum(a): return a@[.2126,.7152,.0722]
for n,b in (('town_walk',(1420,180,1760,440)),('t5',(200,620,560,960))):
    a=crop(n,b); l=lum(a); p=np.percentile(l,[2,50,98,90]); br=(l>110).mean(); s=a.reshape(-1,3); s=s[lum(s)>25][::7]; h=np.array([colorsys.rgb_to_hsv(*(c/255))[0]*360 for c in s]); w=np.percentile(h,[10,90])
    say(p[0]<20 and 48<=p[1]<=60 and 95<=p[3]<=114 and 128<=p[2]<=152 and .04<br<.14 and 18<=a.mean((0,1))[2]<=28 and w[1]-w[0]>20,f'{n}: crown luminance p2/50/90/98 {p[0]:.0f}/{p[1]:.0f}/{p[3]:.0f}/{p[2]:.0f}, bright share {br:.2f}, hue {w[0]:.0f}..{w[1]:.0f} degrees, mean {a.mean((0,1)).round()}')
a=crop('town',(1526,82,1556,112)); r,g,b=a[...,0],a[...,1],a[...,2]; pink=((r>70)&(g<r*.65)&(b>g*.75)).mean(); green=((g>r*1.15)).mean()
say(pink>.5 and green<.10,f'far peach: {pink:.2f} pink-red, {green:.2f} green')
a=lum(crop('town',(1716,540,1826,666))); y,x=np.mgrid[0:126,0:110]; c=a[((x-55)/50)**2+((y-66)/56)**2<1]; li=a[45:75,10:36].mean(); da=a[45:75,98:112].mean(); st=np.abs(np.diff(a[40:80,14:96],axis=1)).max()
say(60<=np.median(c)<=95 and np.percentile(c,98)<=140 and da<li*.75 and st<22,f'near peach: body {np.median(c):.0f}, p98 {np.percentile(c,98):.0f}, lit/dark side {li:.0f}/{da:.0f}, largest step {st:.0f}')
a=crop('winter',(480,150,900,560)); l=lum(a); p=np.percentile(l,[10,50,95]); say(p[0]<45 and p[1]<100 and p[2]>90,f'winter night crown, dark between the caps: p10/50/95 {p[0]:.0f}/{p[1]:.0f}/{p[2]:.0f} (before 33/132/189)')
sys.exit(bool(bad))
