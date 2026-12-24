# Judges the launch recorded by E08.txt: order of the stages, values that never fall, many real values, a drawn bar that follows them, pictures of every stage.
import re, json, sys, os
import numpy as np
from PIL import Image
o = sys.argv[1]; s = open(o + '/E08.log', encoding='utf-8').read(); bad = 0
def grab(k):
    m = re.search(r'\] "' + k + r' .*? = ' + k + r' (\[.*)', s); return json.loads(m.group(1)) if m else []
def need(ok, t):
    global bad; print(('ok   ' if ok else 'FAIL ') + t); bad |= not ok
msgs, fr, pics = grab('MSGS'), grab('FRAMES'), grab('PICS')
need(len(msgs) > 20 and len(fr) > 20, f'{len(msgs)} progress messages, {len(fr)} drawn frames recorded')
if not msgs or not fr: sys.exit(1)
seq = []
for m in msgs + []:
    if not seq or seq[-1] != m[1]: seq.append(m[1])
print('stages announced:', ' > '.join(seq)); want = ['Loading models', 'Loading textures', 'Booting the game']
idx = [seq.index(w) if w in seq else -1 for w in want]; need(min(idx) >= 0 and idx == sorted(idx) and all(seq.count(w) == 1 for w in want), 'models, textures, booting each announced once and in this order')
for n, l in (('messages', msgs), ('frames', fr)):
    v = [x[2] for x in l]; need(all(b >= a for a, b in zip(v, v[1:])), f'progress never falls in {n}: {v[0]:.3f} .. {v[-1]:.3f}')
bar = [x[3] for x in fr]; need(all(b >= a - 1e-6 for a, b in zip(bar, bar[1:])), 'the drawn bar never goes back')
need(len({round(m[2], 4) for m in msgs}) >= 15, f'{len({round(m[2], 4) for m in msgs})} different values')
for w in want:
    a = [m for m in msgs if m[1] == w]; f = [x for x in fr if x[1] == w]; need(bool(a) and bool(f), f'{w}: {len(a)} messages, {len(f)} frames, value {a[0][2]:.3f}..{a[-1][2]:.3f}, from {a[0][0]} ms to {a[-1][0]} ms' if a and f else w + ': not drawn')
lag = [x[2] - x[3] for x in fr if x[4] > .5]; settled = [fr[i][2] - fr[i][3] for i in range(8, len(fr)) if fr[i][2] == fr[i - 8][2] and fr[i][4] > .5]
print(f'bar behind value: mean {np.mean(lag):.3f} max {max(lag):.3f}; after 8 frames without news max {max(settled) if settled else 0:.4f}'); need(max(bar) <= 1.0001 and np.mean(lag) < .08 and (not settled or max(settled) < .02), 'the drawn bar follows the value')
got = {}
for f, st, pr in pics:
    p = o + '/' + f
    if os.path.exists(p): got.setdefault(st, []).append((f, pr))
for w in want: need(w in got, f'picture of "{w}": ' + ', '.join(f'{a} at {b:.2f}' for a, b in got.get(w, [])[:4]))
sys.exit(bad)
