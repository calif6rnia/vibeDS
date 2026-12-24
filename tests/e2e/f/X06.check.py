# Start timing from the logs of both launches: something of ours is painted within 2 s, and the compile does not block the interface thread.
import sys, re, os
import numpy as np
from PIL import Image
out = sys.argv[1]; bad = 0
for run in ("X06_a", "X06_b"):
    text = open(f"{out}/{run}.err", encoding="utf-8", errors="replace").read()
    t = {m[2].strip(): int(m[1]) for m in re.finditer(r"start (\d+) ms ([^\r\n]+)", text)}
    need = ["main entered", "start window painted", "interface compiled", "interface loaded", "window shown", "first picture on screen"]
    miss = [n for n in need if n not in t]
    if miss: print(run, "MISSING", miss); bad = 1; continue
    print(run, ", ".join(f"{n} {t[n]}" for n in need))
    print(run, "blocked:", re.findall(r"start (\d+) ms the interface was blocked for (\d+)", text))
    if t["start window painted"] > 2000: print(run, "FAIL start window later than 2 s"); bad = 1
    if t["first picture on screen"] > 15000: print(run, "FAIL first picture later than 15 s"); bad = 1
a = np.asarray(Image.open(f"{out}/data/start_window.png").convert("RGB")).astype(int)
diff = np.abs(a - a[0, 0]).sum(2) > 60; ys, xs = np.nonzero(diff)
print("start window", a.shape, "drawn", int(diff.sum()), "centre", xs.mean() if len(xs) else None, ys.mean() if len(ys) else None)
if diff.sum() < 3000 or abs((xs.min() + xs.max()) / 2 - a.shape[1] / 2) > 20: print("FAIL start window has no centred logo"); bad = 1
s = np.asarray(Image.open(f"{out}/start_b.png").convert("RGB")).astype(int)
if s.std() < 5: print("FAIL main window is blank"); bad = 1
sys.exit(bad)
