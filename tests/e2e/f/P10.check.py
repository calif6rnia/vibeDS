# ROM unchanged (against the hash of the user's original and the file time), nothing new beside the ROM or in the package folder, pack only in the data folder.
import sys, os, glob, hashlib, re, time
o, pkg = sys.argv[1], sys.argv[2]; R = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..')); bad = 0
def need(ok, t):
    global bad; print(('ok   ' if ok else 'FAIL ') + t); bad |= not ok
def sha(p): return hashlib.sha256(open(p, 'rb').read()).hexdigest()
rom = R + '/build_logs/wwstate/ww.nds'; orig = glob.glob(R + '/Animal Crossing*.nds')[0]; start = os.path.getmtime(o + '/P10.script')
a, b = sha(orig), sha(rom); need(a == b, f'ROM used by the launch equals the untouched original: sha256 {b[:16]} = {a[:16]}, {os.path.getsize(rom)} bytes')
need(os.path.getmtime(rom) < start and os.path.getmtime(orig) < start, 'neither ROM file was written since the test started')
packs = glob.glob(o + '/data/packs/*/pack.bin'); need(len(packs) == 1 and os.path.getsize(packs[0]) > 100000 and os.path.getmtime(packs[0]) >= start, f'one new pack in the data folder: {[(os.path.relpath(p, o), os.path.getsize(p)) for p in packs]}')
new = [os.path.join(d, f) for top in (os.path.dirname(rom), pkg) for d, _, fs in os.walk(top) for f in fs if (f.endswith('.bin') or 'pack' in f.lower()) and os.path.getmtime(os.path.join(d, f)) >= start]
need(not new, f'no pack beside the ROM or in the program folder: {new or "none"}'); sys.exit(bad)
