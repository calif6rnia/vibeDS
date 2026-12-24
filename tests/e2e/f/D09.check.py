# The walk must move the picture: compare the strip of ground with the pictures before and after the press.
import sys, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
a,b,c=L("a_before"),L("b_a_down"),L("c_walked"); ck("size",a.shape==(900,600,3),a.shape)
p=(slice(100,320),slice(20,580)); f=lambda x,y:float((np.abs(x[p]-y[p]).max(2)>30).mean())
ck("walking moved the scene",f(a,c)>.2,round(f(a,c),3)); ck("without a direction it stayed",f(a,b)<.08,round(f(a,b),3))
k=float(np.abs(a[595:640,530:576]-b[595:640,530:576]).mean()); ck("A drawn as pressed",k>15,round(k,1))
sys.exit(bool(bad))
