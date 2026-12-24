# Replacement trees may cost at most 1 ms of graphics card time in town at 8x resolution (medians of three turns each way, so a changing clock rate of the card hits both).
import sys,re
import numpy as np
bad=0; D={}
for l in open(sys.argv[1]+'/TREECOST.log',encoding='utf-8',errors='replace'):
    m=re.search(r'COST (\w+) (true|false) ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)',l)
    if m: D.setdefault((m[1],m[2]),[]).append([float(x) for x in m.groups()[2:]])
for s in ('town','t7'):
    a,b=(np.array(D.get((s,v),[])) for v in ('true','false'))
    if len(a)<9 or len(b)<9: print(f'{s}: measurements missing'); bad+=1; continue
    A,B=np.median(a,0),np.median(b,0); d=A[1]-B[1]; ok=d<=1 and A[2]-B[2]<=1 and A[0]>B[0]; bad+=not ok
    print(f"{'ok  ' if ok else 'BAD '}{s}: triangles {B[0]:.0f} -> {A[0]:.0f}, gpu {B[1]:.2f} -> {A[1]:.2f} ms ({d:+.2f}; range off {b[:,1].min():.2f}..{b[:,1].max():.2f}, on {a[:,1].min():.2f}..{a[:,1].max():.2f}), 3D draws {B[2]:.2f} -> {A[2]:.2f} ms, cpu {B[3]:.2f} -> {A[3]:.2f} ms, {A[4]:.0f} fps")
sys.exit(bool(bad))
