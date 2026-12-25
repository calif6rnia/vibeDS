# finding letters changes the text only, comes back exactly, and off is the same as without sharp letters
import sys
import numpy as np
from PIL import Image
o = sys.argv[1]; P = {n: np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int) for n in ("on", "off", "plain", "again")}
d = lambda a, b: np.abs(P[a] - P[b]).max(2)
n = int((d("on", "off") > 40).sum()); share = n / d("on", "off").size; bad = 0
for ok, t in ((n > 1500 and share < .05, f"letters redrawn: {n} pixels, {share:.2%} of the picture"), (d("off", "plain").max() <= 1, f"off against no sharp letters: largest {d('off', 'plain').max()}"), (d("on", "again").max() <= 1, f"on again: largest {d('on', 'again').max()}")):
    print("PASS" if ok else "FAIL", t); bad += not ok
sys.exit(bad > 0)
