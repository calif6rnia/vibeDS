# The app must really have run (log says DONE) and the pictures must show both screens side by side.
import sys, os, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
p=f"{o}/D04.log"; t=open(p,errors="replace").read() if os.path.exists(p) else ""
ck("script ran to the end","DONE" in t,len(t))
if not t: sys.exit(1)
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
g=L("g_game_classic")
for n,x in (("left",0),("right",640)):
    c=g[170:630,x+10:x+630]; ck(n+" screen has a picture",c.std()>10,round(float(c.std()),1))
# rows 0..80 hold the app tool bar, which fades by itself
ck("bars above and below are black",g[80:150].max()<12 and g[650:].max()<12,(int(g[80:150].max()),int(g[650:].max())))
ck("the two screens differ",np.abs(g[160:640,:640]-g[160:640,640:]).mean()>10,round(float(np.abs(g[160:640,:640]-g[160:640,640:]).mean()),1))
a,b=L("e_game_wide"),L("f_game_walked"); d=float((np.abs(a-b)[200:600,660:1260].max(2)>24).mean())
ck("touch on the right screen walks",d>.12,round(d,3))
sys.exit(bool(bad))
