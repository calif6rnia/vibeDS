# The PiP must really be drawn at its place, over an otherwise unchanged main picture, with working opacity.
import sys, os, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
p=f"{o}/D05.log"; t=open(p,errors="replace").read() if os.path.exists(p) else ""
ck("script ran to the end","DONE" in t,len(t))
if not t: sys.exit(1)
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
c,d,e,f=(L(n) for n in ("c_game_pip","d_game_off","e_game_half","f_game_moved"))
D=np.abs(c-d).max(2)
ins=D[20:235,965:1258]; ck("pip drawn upper right",(ins>12).mean()>.5,round(float((ins>12).mean()),3))
out=D[300:760,50:1230]; ck("main picture unchanged around it",(out>12).mean()<.02,round(float((out>12).mean()),4))
a=c[22:232,968:1255]; ck("pip has a picture",a.std()>10,round(float(a.std()),1))
F=np.abs(f-d).max(2)
ck("moved: gone upper right",(F[90:235,965:1258]>12).mean()<.05,round(float((F[90:235,965:1258]>12).mean()),3))
r=(slice(580,750),slice(12,295)); ck("moved: drawn lower left",(F[r]>12).mean()>.5,round(float((F[r]>12).mean()),3))
m=np.abs(e[r]-(f[r]+d[r])/2).mean(); ck("50 % opacity is the blend",m<6,round(float(m),2))
sys.exit(bool(bad))
