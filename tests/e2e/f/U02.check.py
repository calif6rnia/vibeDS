# Measures the side panel over the game: blur, refraction (image displaced at the rim, only with Glass > 0), highlights, reflection of a red card beside the panel.
import sys
import numpy as np
from PIL import Image, ImageFilter
o=sys.argv[1]; bad=0
I=lambda n: Image.open(f'{o}/{n}.png').convert('RGB')
A=lambda im: np.asarray(im).astype(float)
L=lambda a: a@np.array([.2126,.7152,.0722])
def ck(name,ok,txt):
    global bad; bad|=not ok; print('PASS' if ok else 'FAIL',name,txt)
g=I('game'); G=L(A(g)); X0,X1,Y1=839,1257,697      # panel edges at 1280x720
wide=L(A(g.filter(ImageFilter.GaussianBlur(40))))
for n in('side_light','side_dark'):
    a=A(I(n)); l=L(a); box=(slice(385,680),slice(1060,1235))
    fine=np.abs(np.diff(l[box],axis=1)).mean()/np.abs(np.diff(G[box],axis=1)).mean()
    corr=np.corrcoef(l[box].ravel(),wide[box].ravel())[0,1]
    ck(n+' blur',fine<.12 and corr>.5,f'detail left {fine:.3f} of the game picture, follows the blurred game r={corr:.2f}')
def shift(n):       # where does the row 3 px inside the lower edge come from?
    hp=lambda v: v-np.convolve(np.pad(v,20,'edge'),np.ones(41)/41,'valid')
    row=hp(L(A(I(n)))[Y1-4,880:1220]); c=[np.corrcoef(row,hp(np.roll(G,0)[Y1-4-k-1:Y1-4-k+2,880:1220].mean(0)))[0,1] for k in range(50)]
    k=int(np.argmax(c)); return k,c[k]
for n,on in(('side_light',1),('side_dark',1),('flat_light',0)):
    k,r=shift(n); ck(n+' refraction',(8<=k<=40 and r>.6) if on else (k<=4 or r<.6),f'rim shows the game from {k} px further in, r={r:.2f}')
for n in('side_light','side_dark'):
    l=L(A(I(n))); xs=slice(900,1180); top=l[139:144,xs].mean(1).max()-l[150,xs].mean(); bot=l[694:700,xs].mean(1).max()-l[686:690,xs].mean()
    ck(n+' highlight',top>12 and bot>6,f'top rim +{top:.0f}, lower rim +{bot:.0f}')
for n,b in(('card_light','side_light'),('card_dark','side_dark')):
    d=A(I(n))-A(I(b)); r=d[...,0]-d[...,1]; rim=r[380:560,X0+1:X0+4].mean(); inn=r[380:560,X0+12:X0+16].mean()
    ck(n+' reflection',rim>12 and rim>2*abs(inn),f'red on the rim +{rim:.0f}, 13 px further in +{inn:.0f}')
sys.exit(int(bad))
