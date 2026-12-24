# The colours of the motion view are decoded to vectors and compared with block matching between the plain pictures before and after the same step.
import sys, numpy as np
from PIL import Image
out = sys.argv[1]; bad = 0; S = 720 / 192
im = lambda n: np.asarray(Image.open(f'{out}/{n}.png').convert('RGB')).astype(np.float32)
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
def decode(a):  # -> dx, dy in window pixels, y down
    a = a / 255; mx, mn = a.max(2), a.min(2); k = np.clip(mx - mn, 0, .98); r, g, b = a[..., 0], a[..., 1], a[..., 2]; d = np.maximum(mx - mn, 1e-6)
    h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * np.pi / 3
    l = k / (1 - k) * S; l[k < .012] = 0; return l * np.cos(h), -l * np.sin(h)
def flow(p0, p1, x, y, B=44, R=34):  # block of p1 -> where it was in p0
    b = p1[y:y+B, x:x+B]
    if b.std() < 7: return None
    win = p0[y-R:y+B+R, x-R:x+B+R]; v = np.lib.stride_tricks.sliding_window_view(win, (B, B)); e = np.abs(v[:, :, ::2, ::2] - b[::2, ::2]).mean((2, 3))
    j, i = np.unravel_index(e.argmin(), e.shape); near = e.copy(); near[max(0, j-4):j+5, max(0, i-4):i+5] = 1e9
    if e[j, i] > 7 or near.min() < e[j, i] * 1.5 + 1: return None  # only unmistakable matches
    return R - i, R - j
meds = {}
for d in ('left', 'down', 'right'):
    p0, p1 = im(d+'_p0').mean(2), im(d+'_p1').mean(2); dx, dy = decode(im(d+'_m')); hx, hy = decode(im(d+'_hold')); M, F = [], []
    for y in range(160, 620, 34):
        for x in range(60, 1180, 40):
            if x < 160 and y > 560 or 540 < x + 22 < 740 and 290 < y + 22 < 430: continue  # colour wheel, "Paused" label with the villager
            f = flow(p0, p1, x, y)
            if f is None: continue
            u, v = dx[y:y+44, x:x+44], dy[y:y+44, x:x+44]
            if u.std() + v.std() > 1.5: continue  # block over two objects
            F.append(f); M.append((np.median(u), np.median(v)))
    F, M = np.array(F, float).reshape(-1, 2), np.array(M, float).reshape(-1, 2)
    if len(F) < 15: check(False, f'{d}: only {len(F)} measurable blocks'); continue
    e = np.hypot(*(F - M).T); meds[d] = np.median(M, 0); L = np.hypot(*F.T)
    print(f'{d}: {len(F)} blocks, measured median ({np.median(F[:,0]):.1f},{np.median(F[:,1]):.1f}) px, vectors ({meds[d][0]:.1f},{meds[d][1]:.1f}) px, error median {np.median(e):.2f} p90 {np.percentile(e,90):.2f}')
    check(np.median(L) > 2, f'{d}: the picture really moved'); check(np.median(e) < 1.2 and np.percentile(e, 90) < 2.5, f'{d}: vectors match the measured movement')
if len(meds) == 3:
    check(meds['left'][0] > 1 and meds['right'][0] < -1, 'walking left moves the world right, walking right moves it left'); check(meds['down'][1] < -1, 'walking down moves the world up')
def still(n, box):
    dx, dy = decode(im(n)); return (np.hypot(dx, dy) > .1)[box].mean()
w = still('still', np.s_[430:560, 20:560]); check(w == 0, f'standing still: {w*100:.2f}% of the ground has motion')
dp = im('depth').mean(2); check(dp[600, 300] > dp[300, 100] + 20 and dp[165:640].std() > 5, f'depth: near ground {dp[600,300]:.0f} brighter than far ground {dp[300,100]:.0f}')
n = im('normals'); g = n[520, 100] / 255 * 2 - 1; check(abs(np.linalg.norm(g) - 1) < .05 and g[1] > .4 and abs(g[0]) < .1, f'normal of the ground {g.round(2)} is a unit vector pointing up')
b = im('back'); check((b.max(2) - b.min(2))[430:560, 20:560].mean() > 15, 'picture view is back')
sys.exit(bad)
