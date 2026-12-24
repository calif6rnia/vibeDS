import sys, numpy as np
from PIL import Image
o=sys.argv[1]; bad=0
def L(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
def ck(n,ok,v):
    global bad; print("ok" if ok else "FAIL",n,v); bad|=not ok
W,N,U,u0,u1,n1=(L(n) for n in ("a_16x9","a_4x3","a_21x9","u0","u1","n1"))
h,w,_=W.shape; x=(w-h*4//3)//2
# the paused 16:9 frame contains the 4:3 frame unchanged; its sides hold picture that 4:3 does not have
d=np.abs(W-N).max(2); mid=d[:,x+4:w-x-4]
ck("centre equals the 4:3 picture (share of pixels off by >24)",(mid>24).mean()<.03,round(float((mid>24).mean()),4))
B=N.copy(); B[670:,:110]=B[5,5]   # the Paused label sits here
bars=np.concatenate([B[:,:x-4],N[:,w-x+4:]],1); ck("4:3 has flat dark bars at the sides",bars.max()<16 and bars.reshape(-1,3).std(0).max()<1,(int(bars.max()),round(float(bars.reshape(-1,3).std(0).max()),2)))
for n,s in (("left",W[:,:x-4]),("right",W[:,w-x+4:])):
    ck(f"16:9 {n} side is drawn",(s.max(2)>12).mean()>.97 and s.std()>12,(round(float((s.max(2)>12).mean()),3),round(float(s.std()),1)))
ph=round(w*9/21); y=(h-ph)//2; s=round(w/2-ph*8/9)-4
for n,p in (("left",U[y+4:h-y-4,:s]),("right",U[y+4:h-y-4,w-s:])): ck(f"21:9 {n} side beyond 16:9 is drawn",(p.max(2)>12).mean()>.95 and p.std()>12,round(float(p.std()),1))
# blue-green walls of the building at the left edge, after walking away past the game's old limit
def teal(i): a=i[:h//2,:w//3]; r,g,b=a[...,0],a[...,1],a[...,2]; return int(((g>r+12)&(b>r+12)&(abs(g-b)<40)&(g>50)).sum())
t0,t1,t2=teal(u0),teal(u1),teal(n1)
ck("building stays at the left of the wide picture after the walk",t1>400 and t0>400,(t0,t1))
ck("control: without the patch it is gone",t2<t1*.25,t2)
sys.exit(bad)
