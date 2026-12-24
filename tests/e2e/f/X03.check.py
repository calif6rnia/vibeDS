# The timing only counts when the town was really drawn: not black, not one flat colour.
import sys
import numpy as np
from PIL import Image
bad=0
for n in ("town","after_walk"):
    a=np.asarray(Image.open(f"{sys.argv[1]}/{n}.png").convert("RGB")).astype(int); h,w,_=a.shape
    m=a[h//4:h*3//4,w//4:w*3//4]; dark=(m.max(2)<12).mean(); detail=np.abs(np.diff(m.sum(2),axis=1)).mean()
    ok=w==1920 and h==1080 and dark<.3 and detail>2; bad|=not ok
    print(f"{n}: {w}x{h} dark share {dark:.3f} detail {detail:.2f} {'ok' if ok else 'BAD'}")
sys.exit(bad)
