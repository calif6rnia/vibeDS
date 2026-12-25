# every look differs clearly from every other one; Remaster comes back as it was
import sys, itertools
import numpy as np
from PIL import Image
o = sys.argv[1]
P = {n: np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)[60:-60] for n in ("remaster", "diorama", "painted", "moonlight", "pixels", "remaster_again")}
d = lambda a, b: float(np.abs(P[a] - P[b]).mean())
bad = 0
for a, b in itertools.combinations(("remaster", "diorama", "painted", "moonlight", "pixels"), 2):
    ok = d(a, b) > 2.5; bad += not ok; print("PASS" if ok else "FAIL", a, b, round(d(a, b), 2))
ok = d("remaster", "remaster_again") < 1.5; bad += not ok; print("PASS" if ok else "FAIL", "remaster back", round(d("remaster", "remaster_again"), 2))
sys.exit(bad > 0)
