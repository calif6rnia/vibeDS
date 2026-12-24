import sys,re,json
r={}
for f in 'ab':
    for k,j in re.findall(r'= ((?:before|now), [a-z ]+?) (\{.*\})',open(f'{sys.argv[1]}/DELAY_{f}.log',encoding='utf-8').read()): r[k]=json.loads(j)
bad=0
for k,v in r.items(): print(f"{k:24} first {v['firstMs']:6.1f} (worst {v['firstMaxMs']:6.1f})  half {v['halfMs']:6.1f}  complete {v['fullMs']:6.1f} ms   game itself {v['gameMs']:5.1f} ms   added by the program: first {v['addFirstMs']:5.1f}  half {v['addHalfMs']:5.1f}  complete {v['addFullMs']:5.1f} ms   presses {v['presses']}, pictures one game frame early {100*v['earlyShare']:.0f} %")
def chk(ok,t):
    global bad; bad|=not ok; print('OK  ' if ok else 'FAIL',t)
if len(r)<4: chk(False,'results missing'); sys.exit(1)
A,B,C,D=(r[k] for k in ('before, smoothing on','before, smoothing off','now, smoothing on','now, lowest delay'))
# compared without the frames of the game itself: the presses fall on different halves of a 30 fps step
chk(C['addFullMs']<=A['addFullMs']-6,'smoothing holds a game frame back at least 6 ms less than before')
chk(D['addFirstMs']<=B['addFirstMs']+3,'lowest delay is not slower than smoothing off was')
chk(D['addFullMs']<=C['addFullMs']-15,'lowest delay shows the whole step at least 15 ms before smoothing does')
sys.exit(bad)
