# Compares save states of the app with an unmodified melonDS core, section by section, and pictures. Exit 1 on any difference that matters.
import sys, os, re, glob, struct, json, subprocess
import numpy as np
from PIL import Image
o = sys.argv[1]; R = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..')); S = R + '/build-stock'; bad = 0
def need(ok, t):
    global bad; print(('ok   ' if ok else 'FAIL ') + t); bad |= not ok
def secs(p):
    b = bytearray(open(p, 'rb').read()); r = {}; q = 16
    while q + 16 <= len(b):
        n = bytes(b[q:q+4]).decode('latin1'); l = struct.unpack_from('<I', b, q + 4)[0]
        if l < 16 or l > len(b) - q: break
        d = b[q:q+l]
        if n == 'GP3D':   # 3 padding bytes of every FIFO entry are uninitialised memory in melonDS itself
            k = 16
            for c in (256, 4):
                k += 12
                for _ in range(c): d[k+5:k+8] = b'\0\0\0'; k += 8
        r[n] = bytes(d); q += l
    return r, struct.unpack_from('<HH', b, 4)
def same(a, b, what):
    (x, vx), (y, vy) = secs(a), secs(b); x.pop('DUOX', None); y.pop('DUOX', None); need(vx == vy, f'{what}: state version {vx} = {vy}'); need(len(x) > 10 and x.keys() == y.keys(), f'{what}: {len(x)} sections, same list')
    df = {n: int((np.frombuffer(x[n], 'u1') != np.frombuffer(y[n], 'u1')).sum()) if len(x[n]) == len(y.get(n, b'')) else -1 for n in x if x[n] != y.get(n)}
    big = max(x, key=lambda n: len(x[n])); need(not df, f'{what}: {sum(map(len, x.values()))} bytes compared (largest section {big} {len(x[big])} bytes), differing: {df or "none"}')
D = o + '/data/states/ADME/'; s1, s2 = D + 'slot.ml1', D + 'slot.ml2'
need(os.path.exists(s1) and os.path.exists(s2), 'both slots written')
if bad: sys.exit(1)
e = dict(os.environ, PATH='C:/msys64/ucrt64/bin;' + os.environ.get('PATH', '')); out = o.replace('\\', '/') + '/stock_'
q = subprocess.run([S + '/tool_stock.exe', R + '/build_logs/wwstate/ww.nds', '-', S + '/x/stock_town.mln', out, 'w 1;v one'], capture_output=True, text=True, env=e, timeout=60, creationflags=0x4000)
need(q.returncode == 0, 'stock reference run'); same(out + 'one.mln', s1, 'stock state loaded here, one frame later')
r = subprocess.run([S + '/tool_stock.exe', R + '/build_logs/wwstate/ww.nds', '-', s2, out, 'v back;w 2;s next;w 120;s later'], capture_output=True, text=True, env=e, timeout=60, creationflags=0x4000)
print(r.stdout.strip().replace('\n', ' | ')); need(r.returncode == 0 and 'state accepted' in r.stdout, 'unmodified melonDS accepts our state')
if r.returncode: sys.exit(1)
same(s2, out + 'back.mln', 'our state loaded in stock melonDS')
u, w = secs(s1)[0], secs(s2)[0]; n = sum(u[k] != w[k] for k in u); need(n > 5, f'control: the comparison sees two different moments as different ({n} sections)')
shot = re.search(r'= SHOT_OURS (\S+\.png)', open(o + '/E10.log').read()); im = lambda p: np.asarray(Image.open(p).convert('RGB')).astype(int)
a, b, z = im(shot.group(1)), im(out + 'next.ppm'), im(S + '/x/a.ppm'); d = np.abs(a - b).mean(); c = np.abs(a - z).mean()
need(d < .5 and c > 1, f'picture of stock melonDS 2 frames later vs ours: mean difference {d:.2f} of 255 (another place: {c:.2f})')
Image.fromarray(np.hstack([a, b]).astype('u1')).save(o + '/pair.png'); sys.exit(bad)
