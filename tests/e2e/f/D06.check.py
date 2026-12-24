# The enlarged screen must really be drawn in the middle, and be gone after the second press.
import sys, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
a,b,c=L("a_inset"),L("b_enlarged"),L("c_inset_again")
mid=(slice(110,610),slice(300,980)); d=lambda x,y:float((np.abs(x[mid]-y[mid]).max(2)>24).mean())
ck("middle changed by L3",d(a,b)>.5,round(d(a,b),3))
ck("middle back after second L3",d(a,c)<.25,round(d(a,c),3))
# the enlarged picture is the inset, only larger
ins=np.asarray(Image.fromarray(a[10:240,15:322].astype("uint8")).resize((180,136),Image.BOX)).astype(float); big=np.asarray(Image.fromarray(b[87:633,275:1004].astype("uint8")).resize((180,136),Image.BOX)).astype(float)
r=float(np.corrcoef(ins.ravel(),big.ravel())[0,1]); ck("same picture as the inset",r>.6,round(r,3))
sys.exit(bool(bad))
