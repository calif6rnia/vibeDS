import sys, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
P={n:L(n) for n in ("a_still","b_walk","c_nopip","d_touchwalk","d2_gamemenu","e_resized","f_swapped","g_back")}
for n,i in P.items():
    if n in ("f_swapped","d2_gamemenu"): continue
    h,w,_=i.shape; c=i[h//8:h*7//8, w//40:w*39//40]
    # every part of the window's middle holds real picture (no bars, no blank tiles)
    t=[c[y*c.shape[0]//4:(y+1)*c.shape[0]//4, x*c.shape[1]//6:(x+1)*c.shape[1]//6] for y in range(4) for x in range(6)]
    ck(n+" filled tiles",sum(q.std()>4 and q.mean()>12 for q in t)>=23,sum(q.std()>4 and q.mean()>12 for q in t))
def d(a,b): return float((np.abs(P[a]-P[b])[200:700,:900].max(2)>24).mean())
ck("pad walk moves the picture",d("a_still","b_walk")>.15,d("a_still","b_walk"))
ck("pointer walk moves the picture",d("c_nopip","d_touchwalk")>.15,d("c_nopip","d_touchwalk"))
ck("game's touch button opens its menu",d("d_touchwalk","d2_gamemenu")>.4,d("d_touchwalk","d2_gamemenu"))
sys.exit(bad)
