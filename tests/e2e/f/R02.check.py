import sys, numpy as np
from PIL import Image
o=sys.argv[1]
def g(n):
    a=np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int); h,w=a.shape[:2]
    return a[int(h*.12):int(h*.70),int(w*.05):int(w*.65)]      # game picture, without the timeline and side panels
s=g("straight"); bad=0
for n in("back","forward"):
    d=np.abs(s-g(n)); print(n,"max diff",d.max(),"differing",round(float((d.max(2)>8).mean())*100,3),"%"); bad|=(d.max(2)>8).mean()>0.001
far=(np.abs(s-g("far")).max(2)>8).mean(); print("other frame differs",round(float(far)*100,1),"%, detail",round(float(s.std()),1)); bad|=far<0.02 or s.std()<10
sys.exit(int(bad))
