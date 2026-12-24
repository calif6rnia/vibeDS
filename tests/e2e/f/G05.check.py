# Flicker = second difference of three neighbouring pictures of a slow, even camera movement: even movement cancels out, shimmering does not.
import sys, numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0
im = lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('L')).astype(float)[110:640, 170:1110]
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
S = {k: [im(f'{k}{i:02d}') for i in range(12)] for k in ('off', 'on')}
grad = lambda a: np.abs(np.diff(a, axis=1))[:-1] + np.abs(np.diff(a, axis=0))[:, :-1]
det = grad(S['off'][6]) > 12
F = {k: np.mean([np.abs(v[i-1] - 2*v[i] + v[i+1])[:-1, :-1][det].mean() for i in range(2, 11)]) for k, v in S.items()}
mv = np.mean([np.abs(S['off'][i] - S['off'][i+1]).mean() for i in range(11)]); check(mv > .2, f'the camera really moves: mean change per step {mv:.2f}')
check(F['on'] < .9 * F['off'], f"flicker on detail ({det.mean()*100:.0f} % of the picture): off {F['off']:.2f}, on {F['on']:.2f} ({(F['on']/F['off']-1)*100:+.0f} %)")
g = {k: np.mean([grad(a)[det].mean() for a in v[2:]]) for k, v in S.items()}; check(g['on'] > .85 * g['off'], f"detail kept: {g['on']/g['off']*100:.0f} %")
rgb = lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(int)[110:640, 170:1110]
for i in range(2):
    m = np.abs(rgb(f'walk{i}') - rgb(f'walk{i+1}')).mean(); check(m > 4, f'the walk really changes the picture between catches {i} and {i+1}: mean {m:.1f}')
for i in range(3):
    a, b, r = rgb(f'walk{i}'), rgb(f'still{i}'), rgb(f'ref{i}'); d = np.abs(a - b).max(2); e = np.abs(a - r).max(2)
    check((d > 40).mean() < .004, f'walk {i}: caught in motion against settled: {(d > 40).mean()*100:.3f} % of pixels differ by more than 40, mean {d.mean():.2f}; against stabilisation off {(e > 40).mean()*100:.3f} %, mean {e.mean():.2f}')
sys.exit(bad)
