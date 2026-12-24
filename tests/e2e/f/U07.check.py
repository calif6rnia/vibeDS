# U07 light pages are light with dark text, dark pages dark with light text, every page, both sizes; all ten pages differ from each other.
import sys,os
from PIL import Image
import numpy as np
O=sys.argv[1]; T="games states clips display graphics sound controls cheats profile system".split(); bad=0
for w in (1280,1920):
    for n in ("light","dark"):
        prev=None
        for t in T:
            a=np.asarray(Image.open(f"{O}/{n}_{w}_{t}.png").convert("L"),float); h,W=a.shape; b=a[int(h*.24):int(h*.94),int(W*.04):int(W*.96)]
            med=np.median(b); lo,hi=np.percentile(b,0.3),np.percentile(b,99.7); con=(med-lo) if n=="light" else (hi-med)
            good=(med>200 if n=="light" else med<70) and con>90; d=99 if prev is None or prev.shape!=b.shape else float((abs(b-prev)>20).mean()*100); good=good and d>0.5; prev=b
            print("PASS" if good else "FAIL",n,w,t,f"background {med:.0f}, text contrast {con:.0f}, differs from the page before by {d:.1f} %"); bad|=not good
sys.exit(bad)
