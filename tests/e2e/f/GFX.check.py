import sys, numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0
im = lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int)
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
pink = lambda a: (lambda c: int(((c[..., 0] > 110) & (c[..., 2] > .7 * c[..., 1]) & (c[..., 0] > 1.6 * c[..., 1]) & (c[..., 2] > 50)).sum()))(a[340:595, 1030:1280])  # by colour, not by brightness: flat figures are lit evenly
a, b, c = pink(im('solid')), pink(im('flat')), pink(im('orig')); check(c > 2000 and b > .75 * c, f'fruit pixels on the near tree: solid {a}, flat {b}, original tree {c}')
x, y = im('nobloom'), im('bloom'); d = np.abs(x - y).max(2)
clock = d[600:690, 830:1050]; arrow = d[8:52, 1035:1108]; scene = d[100:560, 0:1000]
check(clock.max() <= 1 and arrow.max() <= 1, f'bloom: largest change on the clock {clock.max()}, on the arrow button {arrow.max()}')
check(scene.max() > 12 and (scene > 2).sum() > 1500, f'bloom: the 3D scene changes, largest {scene.max()}, {(scene > 2).sum()} pixels')
z = np.abs(im('p0') - x).max(2); check((z > 1).mean() < .0005, f'perspective back to 0: {(z > 0).sum()} pixels differ, largest {z.max()}')
sys.exit(bad)
