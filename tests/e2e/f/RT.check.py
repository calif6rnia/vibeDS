# Measures the ray tracing pictures of RT_a and RT_b: off is exact, every level changes the 3D picture without breaking it, costs stay in the limit.
import sys, json, re, os
import numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0
def ok(c, t):
    global bad
    print(('PASS ' if c else 'FAIL ') + t); bad += not c
def im(n): return np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(float)
for s in ('t7', 'town', 'hall', 'water', 'day'):
    p = [im(f'{s}_{k}') for k in ('0', '1', '2', '3', '0b')]
    e = np.abs(p[4] - p[0]).max(axis=2); e[678:708, 12:100] = 0; d = e.max()  # without the app's own "Paused" label, which is not part of the picture (its text may round differently by 1)
    ok(d == 0, f'{s}: off is bit-identical before and after (largest difference {d:.0f})')
    base = p[0].mean()
    for k in (1, 2, 3):
        a = np.abs(p[k] - p[k - 1]).max(axis=2); part = (a > 6).mean(); m = p[k].mean() / base
        need = 0.01 if k < 3 or s == 'water' else 0
        ok(part >= need, f'{s}: level {k} changes {part * 100:.1f} % of the picture against level {k - 1}' + ('' if need else ' (nothing here has to mirror)'))
        ok(0.75 < m < 1.3 and (p[k].max(axis=2) < 3).mean() < (p[0].max(axis=2) < 3).mean() + 0.02, f'{s}: level {k} mean brightness {m:.3f} of off, no black areas')
log = open(f'{o}/RT_a.log', encoding='utf-8').read() + open(f'{o}/RT_b.log', encoding='utf-8').read()
cost = [(a, int(b), json.loads(c)) for a, b, c in re.findall(r'= COST (\w+) (\d) (\{.*?\})', log)]
ok(len(cost) == 15, f'{len(cost)} cost lines')
for a, b, c in cost:
    ok(c['level'] == b and 0 < c['ms'] < 6 and c['memMB'] < 200 and c['triangles'] > 300, f"{a} level {b}: {c['ms']} ms (tracing {c['traceMs']}), 1/{c['div']} size, {c['triangles']} triangles of {c['source']}, {c['memMB']} MB, step downs {c['stepDowns']}")
for l in re.findall(r'= (RUN \d .*)', log): print('INFO ' + l[:900])
err = open(f'{o}/RT_a.err', encoding='utf-8', errors='replace').read() + open(f'{o}/RT_b.err', encoding='utf-8', errors='replace').read()
ok('ray tracing shader' not in err, 'shaders compiled')
sys.exit(1 if bad else 0)
