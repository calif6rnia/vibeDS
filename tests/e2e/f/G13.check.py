# Counts the triangles inside single triangles of the rock (a tracked object): the wireframe lines are separated from the same picture without them,
# and the areas they enclose are counted inside the outline of each original triangle.
import sys, numpy as np
from PIL import Image
out = sys.argv[1]; bad = 0; X, Y, W, H = 225, 465, 230, 275
im = lambda n: np.asarray(Image.open(f'{out}/{n}.png').convert('RGB')).astype(float)[Y:Y+H, X:X+W]
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
def lines(w, p, t=.012):
    a, b = im(w), im(p); return (b - a).sum(2) / (b.sum(2) + 30) > t
def label(free):  # 4-connected areas -> number image
    L = np.zeros(free.shape, int); n = 0
    for y, x in zip(*np.nonzero(free)):
        if L[y, x]: continue
        n += 1; L[y, x] = n; st = [(y, x)]
        while st:
            j, i = st.pop()
            for v, u in ((j-1, i), (j+1, i), (j, i-1), (j, i+1)):
                if 0 <= v < H and 0 <= u < W and free[v, u] and not L[v, u]: L[v, u] = n; st.append((v, u))
    return L
def inside(m, L):  # slivers under a quarter of the usual area are not triangles: a line of the ground behind cuts one corner of the front face
    k, c = np.unique(L[m & (L > 0)], return_counts=True); return sorted(int(v) for v in c if v >= np.median(c[c > 3]) / 4)
gy, gx = np.mgrid[0:H, 0:W]; face = np.ones((H, W), bool); F = [(124, 9), (15, 57), (10, 108)]  # corners of the top left triangle in this picture
for (ax, ay), (bx, by) in zip(F, F[1:] + F[:1]): face &= (bx - ax) * (gy - ay) - (by - ay) * (gx - ax) <= 0
one = label(~lines('wire1', 'plain1')); m4, m16 = label(~lines('wire4', 'plain4')), label(~lines('wire16', 'plain16')); total = [0, 0, 0]
for name, (x, y) in {'top left': (49, 60), 'top right': (90, 63), 'front': (96, 143)}.items():
    m = one == one[y, x]
    if name == 'top left': m &= face  # its outline line is faint against the dark corner; without this the ground behind is counted too
    a, b = inside(m, m4), inside(m, m16)
    check(one[y, x] > 0 and 300 < m.sum() < 14000, f'{name}: one original triangle, {m.sum()} px')
    print('     areas', a, b)
    check(len(a) == 4, f'{name}: 4x gives {len(a)} triangles'); check(len(b) == 16, f'{name}: 16x gives {len(b)} triangles')
    total = [total[0] + 1, total[1] + len(a), total[2] + len(b)]
print('rock, three faces: triangles', total)
d = lines('wire1', 'plain1').sum(), lines('wire16', 'plain16').sum()
check(d[1] > 2.2 * d[0], f'line pixels {d[0]} -> {d[1]}')
# splitting without smoothing must not change the shape
e = np.abs(im('plain1') - im('plain16')).mean(); check(e < 8, f'flat 16x picture keeps the shape, mean difference {e:.2f} of 255')
sys.exit(bad)
