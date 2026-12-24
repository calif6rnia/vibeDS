import sys, glob, os, numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0; fs = sorted(glob.glob(o + '/*_off.png')); im = lambda f: np.asarray(Image.open(f).convert('RGB')).astype(int)
for f in fs:
    a, b, c = im(f), im(f.replace('_off', '_on')), im(f.replace('_off', '_back')); on = np.abs(a - b).max(2); d = np.abs(a - c).max(2); pill = int((d[674:710, 10:104] > 0).sum()); d[674:710, 10:104] = 0; ok = on.max() > 2 and d.max() == 0; bad |= not ok
    w = np.argwhere(d); print('ok  ' if ok else 'FAIL', f'{os.path.basename(f)[:-8]}: {(on > 2).sum()} pixels change, back: {(d > 0).sum()} differ, largest {d.max()} (in the Paused pill, which is interface and not game picture: {pill})', '' if not len(w) else f'at x {w[:,1].min()}-{w[:,1].max()} y {w[:,0].min()}-{w[:,0].max()}')
if len(fs) != 9: print('FAIL', len(fs), 'of 9 settings measured'); bad = 1
sys.exit(bad)
