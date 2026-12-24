# Measures the lighting in the pictures of LIGHT_a..c. All positions are pixels of the 1280x720 pictures of the states t5 and t7.
import sys, os, re, json, numpy as np
from PIL import Image
o = sys.argv[1]; bad = 0
im = lambda n: np.asarray(Image.open(f'{o}/{n}.png').convert('RGB')).astype(np.float32)
lum = lambda a: a @ np.array([.299, .587, .114], np.float32)
def check(ok, t):
    global bad; print('ok  ' if ok else 'FAIL', t); bad |= not ok
def smooth(a, r=2):
    for ax in (0, 1): a = sum(np.roll(a, i, ax) for i in range(-r, r + 1)) / (2 * r + 1)
    return a
def ratio(a, b): return smooth(lum(im(a))) / np.maximum(smooth(lum(im(b))), 6)
# 1 shadows: darkness, colour, length, edge
R = ratio('t5_on', 't5_noshadow'); G = R[340:640, 480:1230]; core = G < .72
check(.10 < core.mean() < .75, f'cast shadows cover {core.mean()*100:.0f} % of the open ground of t5')
d = np.median(G[core]); check(.44 <= d <= .60, f'shadowed ground is {d*100:.0f} % as bright as the same ground lit (night, target 50-55 %)')
a, b = im('t5_on')[340:640, 480:1230], im('t5_noshadow')[340:640, 480:1230]; f = [np.median(a[..., c][core] / np.maximum(b[..., c][core], 4)) for c in range(3)]
check(f[2] > f[0] * 1.05, f'shadow is slightly cooler: red {f[0]:.2f}, green {f[1]:.2f}, blue {f[2]:.2f}')
check(np.median(G[G > .9]) > .97, 'ground in the light keeps its brightness')
R7 = ratio('t7_on', 't7_noshadow'); g = R7 < .8
ys, xs = np.nonzero(g[330:475, 700:960]); far = xs.max() + 700 if len(xs) else 0; body = 160   # villager: feet at (640,472), 160 px tall
check(far - 640 > 1.2 * body, f'the villager ({body} px tall) throws a shadow {far-640} px to the right and {472-(ys.min()+330) if len(ys) else 0} px back: {np.hypot(far-640, 2*(472-(ys.min()+330)) if len(ys) else 0)/body:.1f} body heights on the ground')
L5 = ratio('t5_on', 't5_noshadow'); 
def edge(row, x0, x1):  # width of the 20-80 % step along a row
    v = np.convolve(L5[row-2:row+3, x0:x1].mean(0), np.ones(3)/3, 'valid'); lo, hi = v.min(), v.max()
    if hi - lo < .25: return None
    n = (v - lo) / (hi - lo); i = np.nonzero(n < .2)[0].max(); j = np.nonzero(n[i:] > .8)[0]; return int(j.min()) if len(j) else None
w = [edge(y, 700, 1100) for y in range(400, 520, 12)]; w = [x for x in w if x]; check(len(w) >= 4 and np.median(w) <= 14, f'readable edge: crown shadow goes from dark to lit within {np.median(w) if w else -1:.0f} px (rows {w})')
# 2 shading: the rock of t7
def sides(n): v = smooth(lum(im(n)), 3); return v[395:425, 185:215].mean(), v[375:405, 272:284].mean()
(l1, d1), (l0, d0), (l2, d2) = sides('t7_on'), sides('t7_noshade'), sides('t7_off'); fr = np.median(lum(im('t7_on'))[390:470, 180:260]); check(105 <= fr <= 138, f'rock: front face {fr:.0f} (trailer 124)'); check(1.6 < l1 / d1 < 5 and d1 < d0, f'rock: lit plane {l1:.0f}, dark plane {d1:.0f}, ratio {l1/d1:.2f} (sun shading off {l0:.0f}/{d0:.0f}, all light off {l2:.0f}/{d2:.0f} = {l2/d2:.2f}; the trailer has about 2.4)')
fa, fb = lum(im('t7_on')), lum(im('t7_noshade')); q = fa[360:420, 585:700] / np.maximum(fb[360:420, 585:700], 5); c = np.median(q, 0); check(c[:35].mean() > c[-25:].mean() + .15, f'face: light {c[:35].mean():.2f} on the left, {c[-25:].mean():.2f} on the right of the unshaded face')
# 3 rim
D = im('t7_on') - im('t7_norim'); head = D[315:400, 555:735]; gr = np.abs(D[500:620, 100:560]); k = head[lum(head) > 6]
check(len(k) > 60 and k[:, 2].mean() > k[:, 0].mean(), f'rim light on the head: {len(k)} px, mean gain {k.mean(0).round(0) if len(k) else 0}, cool'); hl, hr = np.maximum(lum(head[:, :90]), 0).sum(), np.maximum(lum(head[:, 90:]), 0).sum(); check(hl < .12 * hr, f'rim light only on the side away from the light ({hl/max(hr,1)*100:.0f} % of it on the lit half)'); check(gr.mean() < .3 and np.percentile(lum(D), 99.9) < 90, f'no rim on the ground (mean {gr.mean():.2f}), not neon (99.9 % below {np.percentile(lum(D), 99.9):.0f})')
# 4 occlusion
A = ratio('t7_on', 't7_noao'); check(np.median(A[525:600, 100:500]) > .93, f'open ground stays bright with occlusion ({np.median(A[525:600,100:500]):.2f})'); check(A[462:480, 610:660].mean() < .85, f'ground at the feet is darker ({A[462:480,610:660].mean():.2f})'); n = A[492:500, 170:250].mean(); check(n < .95, f'ground in front of the rock darkens softly ({n:.2f})')
# 5 reversible, sky / panels untouched, Standard mode identical
for s in ('t5', 't7'):
    e = np.abs(im(f'{s}_on') - im(f'{s}_again'))[:, :]; e[585:] = 0; check(e.max() <= 1, f'{s}: effects off and on again gives the same picture (largest difference {e.max():.0f})')
e = np.abs(im('std_lighton') - im('std_lightoff')); e[640:] = 0; check(e.max() == 0, f'Standard mode does not change with the lighting switches ({e.max():.0f})')
on, of = im('t7_on'), im('t7_off'); sky = np.s_[10:125, 570:780]; hud = np.s_[4:55, 1035:1110]; check(np.abs(on - of)[sky].max() <= 1, 'sky without light or shadow'); check(np.abs(on - of)[hud].max() <= 1, 'arrow button without light or shadow')
check(np.abs(on - of)[150:640].mean() > 6, f'lighting changes the 3D picture (mean {np.abs(on-of)[150:640].mean():.1f})')
# 6 walking: the shadow outline moves exactly like the ground
def shift(a, b):  # how far the stone, the ground and the stone's shadow moved to the left / up between two pictures of the walk to the right
    t = b[300:410, 60:330]; f = lambda y, x, k: np.abs(a[300+y:410+y, 60+x:330+x][::k, ::k] - t[::k, ::k]).mean()
    best = min((f(y, x, 4), y, x) for y in range(-20, 31, 2) for x in range(-10, 191, 2))
    return min((f(y, x, 2), y, x) for y in range(best[1]-2, best[1]+3) for x in range(best[2]-2, best[2]+3))
if os.path.exists(f'{o}/walk4_no.png'):
    P = [lum(im(f'walk{i}_no')) for i in range(5)]; M = [ratio(f'walk{i}_on', f'walk{i}_no') for i in range(5)]; moved = 0; S = []
    for i in range(3):  # after that the stone leaves the picture
        e0, y, x = shift(P[i], P[i+1]); e1, v, u = shift(M[i] * 100, M[i+1] * 100); moved += abs(x) + abs(y); t = M[i+1][300:410, 60:330] * 100; same = np.abs(M[i][300+y:410+y, 60+x:330+x] * 100 - t).mean(); none = np.abs(M[i][300:410, 60:330] * 100 - t).mean(); S.append((y - v, x - u, same - e1, none - e1)); print(f'     step {i}: stone and ground ({x},{y}) error {e0:.1f}, shadow ({u},{v}) error {e1:.1f}')
    check(moved > 20, f'the walk moves the ground ({moved} px)'); # A long straight shadow edge can slide along itself without a difference, so the picture of the shadow, moved like the ground, must fit about as well as the best fit.
    slip = max(max(abs(a), abs(b)) if c > .6 else 0 for a, b, c, d in S); check(slip <= 4 and min(d for *_, d in S[1:]) > 2, f'shadows stay where they are on the ground while walking: moved like the ground they differ by at most {max(c for _, _, c, _ in S):.2f} % more than at the best fit (not moved: {min(d for *_, d in S[1:]):.1f} %), slip {slip} px')
    F = {}
    for m in ('on', 'no'):
        z = [lum(im(f'zoom_{m}{i}'))[340:640, 480:1240] for i in range(10)]; F[m] = np.mean([np.abs(z[i-1] - 2*z[i] + z[i+1]).mean() for i in range(2, 9)])
    r = lum(im('zoom_on5'))[340:640, 480:1240] / np.maximum(lum(im('zoom_no5'))[340:640, 480:1240], 5); e = (r > .65) & (r < .9); z = [lum(im(f'zoom_on{i}'))[340:640, 480:1240] for i in range(10)]; E = np.mean([np.abs(z[i-1] - 2*z[i] + z[i+1])[e].mean() for i in range(2, 9)])
    check(F['on'] < F['no'] * 1.35 + .05 and E < 1.5, f"no crawling: flicker of the ground during a slow zoom {F['on']:.2f} with shadows, {F['no']:.2f} without; on the shadow edges {E:.2f} of 255 (2.0 before the sun was held still)")
# 7 other scenes and cost
if os.path.exists(f'{o}/LIGHT_c.log'):
    v = lum(im('day')); check(v[200:900].mean() > 75 and np.percentile(v, 95) > 150, f'day is bright (mean {v[200:900].mean():.0f}, 95 % at {np.percentile(v,95):.0f})'); w = lum(im('winter')); check(35 < w[200:900].mean() < v.mean() + 60, f'winter night: mean {w[200:900].mean():.0f}')
    for n, lo, hi in (('day', .66, .79), ('evening', .58, .72)):
        q = ratio(n, n + '_noshadow')[380:1000]; k = q < .85; f = np.median(q[k]) if k.any() else 0; check(.02 < k.mean() < .5 and lo <= f <= hi, f'{n}: shadows on {k.mean()*100:.0f} % of the picture, {f*100:.0f} % as bright as lit ground')
    a = im('day'); grass = (a[..., 1] > a[..., 0] * 1.4) & (a[..., 1] > a[..., 2] * 1.1); grass[:400] = 0; grass &= ratio('day', 'day_noshadow') > .95; gl = lum(a)[grass]; g0 = lum(im('day_off'))[grass]
    check(grass.sum() > 50000 and 125 <= np.median(gl) <= 165, f'noon: lit grass {np.median(gl):.0f} (without the light {np.median(g0):.0f}, trailer 180)'); w9 = (im('day_off').min(2) > 225); check((a.min(2)[w9] > 252).mean() < .25 if w9.sum() > 500 else True, 'white figures keep their shading at noon')
    q = ratio('evening', 'evening_off')[250:1000]; m = lum(im('evening_off'))[250:1000] > 45; check(np.percentile(q[m], 2) > .42, f'evening: nothing sinks into black, darkest 2 % at {np.percentile(q[m],2):.2f} of the unlit picture')
    b = im('evening_off'); wt = (b[..., 2] > 90) & (b[..., 2] > b[..., 0] * 2.2) & (b[..., 1] < b[..., 2] * .8); wt[:200] = 0; q = smooth(lum(im('evening_noshadow')), 3) / np.maximum(smooth(lum(b), 3), 10); L = [q[y, x0:x0+40] for y in range(200, 1000, 10) for x0 in range(0, 1880, 40) if wt[y, x0:x0+40].all()]
    if len(L) > 40: sp = np.percentile([v.max() / v.min() for v in L], 98); check(sp < 1.10, f'river: largest step of the light on the water {sp*100-100:.0f} % ({len(L)} places)')
    else: print('     no open water in this evening picture')
    t = open(f'{o}/LIGHT_c.log').read(); m = re.search(r'= cost (\{.*?\}) scene (\d+x\d+) (.*)', t); g = json.loads(m[1]); check(g['effects'] < 4, f"all lighting passes together {g['effects']} ms at {m[2]} on {m[3]} (target 2 ms); whole picture {sum(g.values()):.1f} ms")
# 8 fine faults, in the 1920x1080 pictures of LIGHT_e
if os.path.exists(f'{o}/summer.png'):
    S = lum(im('summer')); dots = 0
    for y0, y1, x0, x1 in ((375, 465, 75, 330), (395, 485, 1075, 1240), (590, 740, 1545, 1820)):  # pixels clearly darker than the ground 3 px above and below / left and right
        v = S[y0:y1, x0:x1]; n = np.minimum(np.minimum(S[y0-3:y1-3, x0:x1], S[y0+3:y1+3, x0:x1]), np.minimum(S[y0:y1, x0-3:x1-3], S[y0:y1, x0+3:x1+3])); dots += int((v < n - 9).sum())
    check(dots <= 25, f'summer: {dots} dark dots or dashes on the sand (276 before the fix)'); D = S[262:488]; t = np.mean([np.abs(D[1:-1, x] - (D[:-2, x] + D[2:, x]) / 2).mean() for x in list(range(708, 724)) + list(range(914, 926))]); check(t < .60, f'summer: door frame without teeth, change from line to line {t:.2f} (0.96 before the fix)')
    F = lum(im('t5'))[570:625, 940:985]; h = np.percentile(F, 99) / np.median(F); check(h < 1.15, f'face under the tree: brightest spot between the eyes {h:.2f} x the skin around it (1.75 before the fix)')
    a = im('town')[225:260, 700:1000]; g = lum(a).mean(); m = a.mean((0, 1)); check(28 <= g <= 42 and m[2] > m[1], f'night: far ground at {g:.0f}, slightly violet {m.round(0)}'); b = im('t7')[300:400, 1000:1500]; check(np.percentile(b[..., 2] - b[..., 0], 99) < 5, f'night: no blue spots on the far sand ({np.percentile(b[..., 2] - b[..., 0], 99):.0f})')
    from PIL import ImageDraw; k = Image.new('1', (1920, 1080)); ImageDraw.Draw(k).polygon([(240, 580), (352, 480), (440, 625), (436, 680), (368, 706), (268, 722)], 1); q = lum(im('t7'))[np.asarray(k)]; check(105 <= np.median(q) <= 122 and 148 <= np.percentile(q, 98) <= 168, f'rock: middle {np.median(q):.0f}, brightest plane {np.percentile(q, 98):.0f} (target 110-120 and 150-165)')
# 9 third round: closed eyelids, lit skin and snow at night, thin fences, day shadows beside the trees
if os.path.exists(f'{o}/face0.png'):
    def lid(a):  # per eye: step of brightness and of green/red across the upper border of the closed lid (32 and 38 px above the lash)
        l = lum(a); R = []
        for x0, x1 in ((910, 945), (982, 1017)):
            q = l[592:618, x0:x1]; ys, xs = np.nonzero(q < np.median(q) * .72); cx, cy = int(np.median(xs)) + x0, int(np.median(ys)) + 592
            P = lambda k: a[cy-k-2:cy-k+3, cx-4:cx+5].mean((0, 1)); i, u = P(32), P(38); R.append((abs(lum(i) / lum(u) - 1), abs(i[1] / i[0] - u[1] / u[0])))
        return np.max(R, 0)
    A = [im(f'face{i}') for i in range(8)]; C = [a for a in A if ((a[568:612, 905:1022, 2] > a[568:612, 905:1022, 0] * .93) & (lum(a[568:612, 905:1022]) > 150)).sum() == 0]
    check(len(C) > 0, f'the eyes are closed in {len(C)} of 8 pictures')
    if C: l, h = np.max([lid(a) for a in C], 0); check(l < .03 and h < .025, f'closed eyelids look like the skin around them: brightness step {l*100:.1f} %, green to red {h:.3f} (4.4 % and 0.063 before)')
    F = im('t7')[570:650, 900:1040]; q = lum(F); check(np.percentile(q, 98) <= 218 and ((F.max(2) >= 254) & (q > 150)).sum() == 0, f'night: lit skin 98 % at {np.percentile(q, 98):.0f}, no channel burnt out (236 and 2946 pixels before)')
    w = im('winter')[420:800, 1200:1600]; q = lum(w)[(w.min(2) > 70) & (lum(w) > 60)]; check(105 <= np.median(q) <= 145 and np.percentile(q, 98) <= 186, f'winter night: snow caps {np.median(q):.0f}, brightest {np.percentile(q, 98):.0f} (175 and 223 before)')
    v = lum(im('evening'))[235:440, 1108:1172]; h = np.abs(v[1:-1] - (v[:-2] + v[2:]) / 2); check((h > 12).sum() < 130, f'evening: the fence seen edge-on is whole, {int((h > 12).sum())} breaks along its pickets (222 before)')
    r = lum(im('day')) / np.maximum(lum(im('day_noshadow')), 6); m = np.median(r[640:730, 860:930]); check(.64 <= m <= .78, f'noon: ground beside the trunk of the middle tree {m:.2f} (1.00 before)')
sys.exit(bad)
