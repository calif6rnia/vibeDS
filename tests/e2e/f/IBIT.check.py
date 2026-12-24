import sys, glob, os, hashlib
f = {os.path.basename(p)[:-4]: open(p, 'rb').read() for p in glob.glob(sys.argv[1] + '/data/states/*/*.mln')}
r = {k: hashlib.sha1(v).hexdigest()[:16] for k, v in f.items()}; print({k: (len(f[k]), r[k]) for k in r})
ok = all(k in r for k in ('on', 'off', 'flip', 't7')) and r['on'] == r['off'] == r['flip'] != r['t7']; print('equal' if ok else 'FAIL: states differ'); sys.exit(not ok)
