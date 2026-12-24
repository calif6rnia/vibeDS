"""P14: the upper screen's sky lies in the main scene at the right place, without a seam, and switching off restores the picture."""
import sys, numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0
def im(n): return np.asarray(Image.open(f"{o}/{n}.png").convert("RGB")).astype(int)
def ok(c, t):
    global bad; print(("ok   " if c else "FAIL ") + t); bad += not c
def hide(a): a = a.copy(); a[300:420, 540:740] = 0; a[640:, 540:740] = 0; return a   # "Paused" and state notices of the interface
off, off2, up, full, hor, mp = map(im, ("off", "off2", "upper", "full", "horizon", "map"))
d = np.abs(hide(off) - hide(off2)); ok(d.max() <= 16 and np.count_nonzero(d.max(2) > 2) <= 50, f"off again equals off before: max difference {d.max()}, {np.count_nonzero(d.max(2) > 2)} pixels")
# the upper screen alone is 960x720 at x 160 (3.75 px per DS pixel)
def cells(a, x0, y0, s, cols, rows):   # mean colour of the inner part of each DS pixel
    ys = np.round(y0 + (rows + .5) * s).astype(int); xs = np.round(x0 + (cols + .5) * s).astype(int); return a[np.ix_(ys, xs)]
def bright(a): g = a.sum(2); return g - np.median(g, 1, keepdims=True)
def match(name, a, s, top, row0, rows):
    cols = np.arange(4, 252); r = np.arange(rows[0], rows[1]); ref = cells(up, 160, 0, 3.75, cols, r); best = {}
    for dy in range(-4, 5):
        for dx in range(-4, 5):
            t = cells(a, 640 - 128 * s + dx * s, top + (dy - row0) * s, s, cols, r); u, v = bright(ref).ravel(), bright(t).ravel(); best[dx, dy] = float(np.corrcoef(u, v)[0, 1])
    k = max(best, key=best.get); ok(best[0, 0] > .75 and max(abs(k[0]), abs(k[1])) <= 1 and best[0, 0] >= best[k] - .12, f"{name}: stars and moon at their place, correlation {best[0,0]:.3f}, best {best[k]:.3f} at offset {k}")
    t = cells(a, 640 - 128 * s, top - row0 * s, s, cols, r); m = np.abs(np.median(t, 1) - np.median(ref, 1)).max(); ok(m <= 12, f"{name}: sky colour of each line differs by at most {m:.0f}")
match("full sky", full, 1.875, 0, 0, (4, 150))
s = 720 / 252; match("horizon", hor, s, 0, 132, (135, 150))   # above the roofs and tree crowns
# without joining the same area shows no upper-screen content
r = np.arange(4, 150); c = np.arange(4, 252); a = np.corrcoef(bright(cells(up, 160, 0, 3.75, c, r)).ravel(), bright(cells(off, 400, 0, 1.875, c, r)).ravel())[0, 1]; ok(abs(a) < .3, f"control: switched off the correlation is {a:.3f}")
# no seam: sky colour across the border of the two screens, where nothing stands in front
for n, a, y in (("full sky", full, 360), ("horizon", hor, round(60 * s))):
    q = a[:, 600:735]; j = np.median(np.abs(q[y - 3] - q[y + 3]).max(1)); w = max(np.median(np.abs(up[k - 3, 200:1080] - up[k + 3, 200:1080]).max(1)) for k in range(4, 716)); ok(j <= w, f"{n}: step of the open sky at the border {j:.0f} of 255 (largest between two bands of the original sky {w:.0f})")
# the picture fills the width: the outer columns show the scene, not black bars
for n, a in (("full sky", full), ("horizon", hor)): e = min(a[:, :8].mean(), a[:, -8:].mean()); ok(e > 20, f"{n}: outer columns mean {e:.0f}")
# joined objects reach above the border (tree crowns of the lower scene in the lines above it)
z = full[318:356].reshape(-1, 3); g = np.count_nonzero((z[:, 1] > z[:, 2] + 15)) ; ok(g > 300, f"full sky: {g} pixels of trees and houses above the border")
sys.exit(bad > 0)
