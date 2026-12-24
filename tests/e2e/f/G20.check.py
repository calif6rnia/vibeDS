import sys, numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0
im = lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int)[150:620, 200:1080]
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
n = im('none'); d = np.abs(255 - n - im('invert')).mean(); check(d < 1.5, f'own shader inverts the picture: mean error {d:.2f} of 255 (picture itself changed by {np.abs(n-im("invert")).mean():.1f})')
e = np.abs(n - im('broken')); check(n.std() > 15 and e.max() <= 1, f'broken shader: picture as without a shader, largest difference {e.max()}')
c = np.abs(n - im('crt')).mean(); check(c > 3, f'a working shader after the broken one: mean change {c:.1f}')
b = np.abs(n - im('back')); check(b.max() <= 1, f'back to none: largest difference {b.max()}')
sys.exit(bad)
