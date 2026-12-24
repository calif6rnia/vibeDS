# Steps of every object between two shown pictures (see MOTION.txt). Prints facts, exit 1 when a step is uneven.
import sys, re, json, collections, numpy as np
out = sys.argv[1]; bad = []
def load(name):
    P = []; O = collections.defaultdict(dict); S = {}
    for l in open(f'{out}/{name}.txt'):
        a = l[2:].split(',')
        if l[0] == 'P': P.append((float(a[1]), int(a[2]) - 1 + float(a[3]), float(a[4])))
        elif l[0] == 'S': S[int(a[0])] = (int(a[1]), int(a[2]), float(a[3]))
        else: O[int(a[0])][len(P) - 1] = (float(a[4]), float(a[5]), float(a[6]), int(a[3]), int(a[1], 16), a[2])
    return np.array(P), O, S
def steps(name, t0, t1, hz, steady=True):
    P, O, S = load(name); w = np.where((P[:, 0] >= t0) & (P[:, 0] < t1))[0]; s = P[w, 1]; d = np.diff(s); m = d.mean()
    late = int((np.abs(d - m) > 0.1 * m).sum()); rep = int((d < 1e-4).sum())
    print(f'{name}: {len(w)} pictures, game steps per picture mean {m:.4f} (={m*hz:.2f}/s) min {d.min():.4f} max {d.max():.4f}, repeats {rep}, more than 10 % off {late}, shown moment {P[w,2].mean():.1f} ms after the console had it ready')
    if rep or late: bad.append(f'{name}: uneven game time')
    ids = [i for i in S if s.min() <= i <= s.max() + 1]; sh = [S[i][2] for i in ids]; print(f'  tracked share of the scene mean {np.mean(sh):.3f} min {min(sh):.3f}')
    dev = []; stops = 0; rows = []
    for i, v in O.items():
        k = [j for j in w if j in v]
        if len(k) < 0.9 * len(w): continue
        k = np.array(k); a = np.array([v[j][:3] for j in k]); n = np.array([v[j][3] for j in k]); ok = (np.diff(k) == 1) & (np.diff(n) == 0) # the game itself exchanged the shape of the object otherwise
        st = np.hypot(np.diff(a[:, 0]), np.diff(a[:, 1]))[ok]
        if len(st) < 0.5 * len(w) or st.mean() < 0.25 * 180 / hz: continue
        rows.append((i, n[0], a[:, 2].mean(), v[k[0]][4], a[0, :2], st, np.abs(st - st.mean()).max() / st.mean()))
    if not steady: return rows, P, O, w
    still = [r for r in rows if not is_actor(r)]; act = [r for r in rows if is_actor(r)]; dv = np.array([r[6] for r in still]); st = np.concatenate([r[5] / r[5].mean() for r in still])
    print(f'  ground, trees and houses: {len(still)} moving objects, largest deviation from the mean step: median {np.median(dv)*100:.1f} %, 90 % of the objects below {np.percentile(dv,90)*100:.1f} %, all steps within 10 %: {(np.abs(st-1)<0.1).mean()*100:.2f} %')
    big = sorted(still, key=lambda r: -r[1])[:2] + sorted([r for r in still if abs(r[4][0] - 960) < 700 and 0 < r[4][1] < 700], key=lambda r: r[2])[:2]
    for r in big: print(f'    object {r[0]} ({r[1]} corners, depth {r[2]:.0f}): steps px mean {r[5].mean():.2f} min {r[5].min():.2f} max {r[5].max():.2f}')
    if np.median(dv) > 0.1 or (np.abs(st - 1) < 0.1).mean() < 0.97: bad.append(f'{name}: uneven objects')
    return rows, P, O, w
def is_actor(r): return abs(r[4][0] - 960) < 330 and 330 < r[4][1] < 800 and 17.5 < r[2] < 22.5 # the player stands in the middle and keeps his place while the world moves
def joint(name, hz, t0, t1):
    # animated parts of the player: inside one game step the path is a line walked evenly; every picture is new while the part moves
    P, O, S = load(name); w = np.where((P[:, 0] >= t0) & (P[:, 0] < t1))[0]; best = []
    for i, v in O.items():
        k = np.array([j for j in w if j in v])
        if len(k) < 0.9 * len(w): continue
        a = np.array([v[j][:3] for j in k]); r = (i, v[k[0]][3], a[:, 2].mean(), 0, a[0, :2])
        if not is_actor(r): continue
        st = np.hypot(np.diff(a[:, 0]), np.diff(a[:, 1])); g = np.floor(P[k, 1] - 1e-9); same = np.diff(g) == 0; e = []; 
        for q in np.unique(g):
            z = st[(g[:-1] == q) & same]
            if len(z) > 3 and z.mean() > 0.2: e.append(np.abs(z - z.mean()).max() / z.mean())
        if e: best.append((float(np.median(e)), st.mean(), i, st, v[k[0]][3]))
    best.sort(key=lambda b: -b[1]); e = np.array([b[0] for b in best]); print(f'  player: {len(best)} moving parts, deviation inside one game step median {np.median(e)*100:.1f} %; liveliest part: mean step {best[0][1]:.2f} px, pictures without movement {int((best[0][3] < 1e-3).sum())} of {len(best[0][3])}')
    if np.median(e) > 0.1: bad.append(f'{name}: uneven animation')
steps('t7_180', 0.9, 2.1, 180); joint('t7_180', 180, 0.9, 2.1); steps('t7_60', 0.9, 2.1, 60)
steps('town_180', 1.15, 2.6, 180); joint('town_180', 180, 1.15, 2.6); steps('town_60', 1.15, 2.6, 60)
r = steps('turn_180', 0.4, 3.2, 180, False); steps('idle_180', 0.4, 1.6, 180, False)
# the pictures really shown: steps of game time against the time between the buffer swaps (depends on the load of the PC: information)
log = open(f'{out}/MOTION.log', errors='replace').read(); m = re.search(r'shownStop\(\)\)? = (\[\[.*?\]\])', log) or re.search(r'(\[\[.*?\]\])', log)
if m:
    a = np.array(json.loads(m[1])); dt = np.diff(a[:, 0]); dx = np.diff(a[:, 2]); k = dt < 60
    print(f'shown live: {len(a)} pictures, {1000/np.median(dt):.0f} per second, game steps per second {dx.sum()/((a[-1,0]-a[0,0])/1000):.2f}, repeats {(dx < 1e-4).sum()}, steps back {(dx < -1e-4).sum()}, more than 10 % off {((np.abs(dx - np.median(dx)) > 0.1*np.median(dx)) & k).mean()*100:.0f} %')
    if (dx < -0.02).any(): bad.append('live: a step back')
print('\n'.join('FAIL ' + b for b in bad)); sys.exit(bool(bad))
