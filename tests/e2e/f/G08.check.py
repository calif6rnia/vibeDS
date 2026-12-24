# Brightness and local shading of each occlusion mode against the same frozen frame without effects.
import sys, os, numpy as np
from PIL import Image
out = sys.argv[1]; bad = 0
im = lambda n: np.asarray(Image.open(f'{out}/{n}.png').convert('L')).astype(np.float32)
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
for n in ('town', 'a'):
    o = im(n+'_off'); st = {}
    noise = np.abs(im(n+'_off2') - o).mean(); check(noise < .15, f'{n}: frame is frozen, off is off again (difference {noise:.3f})')
    for t in ('zero', 'low', 'mxao', 'high', 'ssao', 'dist', 'both'):
        d = im(f'{n}_{t}') - o; m = np.abs(d) > 1.5
        st[t] = (100*d.mean()/o.mean(), 100*m.mean(), -np.percentile(d, 1), np.abs(d).mean()); print(f'  {n:5} {t:5} brightness {st[t][0]:+6.2f}%  changed {st[t][1]:5.1f}%  darkest 1% by {st[t][2]:5.1f}  mean change {st[t][3]:.2f}')
    lim = 5 if n == 'town' else 8
    for t in ('mxao', 'ssao', 'dist'): check(abs(st[t][0]) <= lim, f'{n}: {t} keeps brightness within {lim}% ({st[t][0]:+.2f}%)')
    check(abs(st['both'][0]) <= 10, f'{n}: both together within 10% ({st["both"][0]:+.2f}%)')
    check(st['zero'][3] < .15, f'{n}: strength 0 changes nothing ({st["zero"][3]:.3f})')
    check(st['mxao'][2] > 6 and st['mxao'][1] > 3, f'{n}: MXAO is visible in creases')
    check(st['high'][3] > st['mxao'][3]*1.25 > st['low'][3]*1.25*1.25, f'{n}: strength slider 0.2 / 0.42 / 1 grows: {st["low"][3]:.2f} / {st["mxao"][3]:.2f} / {st["high"][3]:.2f}')
    if n == 'town': check(st['dist'][1] > 3 and st['dist'][2] > 6, 'town: distance occlusion is visible')
    check(np.abs(im(n+'_ssao') - im(n+'_mxao')).mean() > .3, f'{n}: SSAO and MXAO are different')
sys.exit(bad)
