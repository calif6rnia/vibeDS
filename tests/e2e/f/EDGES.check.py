# Outlines: in-between tones on every crossing from leaf to sky and from hair to ground, no loose dark pixels, sharp textures and letters, no blank picture when the resolution changes.
import sys,os,re,json; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *; from edge_tones import *
O=sys.argv[1]; f=lambda n:img(O,n+'.png').astype(float); L=np.array([.299,.587,.114])
for n in ('town','t5','summer','evening'):
    a=f(n); box=(0,0,1920,480); col,s=flat(a,5,box); t,d,w=crossings(a,s,box)
    ok(len(t)>800 and (t>=2).mean()>=.95,f'{n}: {len(t)} crossings to the sky {col.astype(int)}, {100*(t>=2).mean():.1f} % with 2 or more in-between tones, {100*(t==0).mean():.2f} % hard, tones {np.bincount(t,minlength=7)}'); q=int(loose(a,s,box).sum()); ok(q<=3,f'{n}: {q} loose dark pixels')
def hair(a,xs,y0,y1):
    n=[]
    for x in xs:
        c=a[y0:y1,x]; l=c@L; g=np.convolve(l[:-1]-l[1:],np.ones(3),'same'); y=int(g[8:-8].argmax())+8; bg=np.median(c[y-7:y-3],0); fg=np.median(c[y+4:y+8],0); v=fg-bg; k=v@v
        if k<28*28: continue
        t=((c[y-5:y+7]-bg)@v)/k; m=int((t>=.94).argmax()) if (t>=.94).any() else len(t); n.append(int(((t[:m]>.05)).sum()))
    return np.array(n)
h=hair(f('t5'),range(905,1018),462,548); ok(len(h)>40 and (h>=2).mean()>=.95,f't5: {len(h)} crossings from ground to hair, {100*(h>=2).mean() if len(h) else 0:.1f} % with 2 or more, tones {np.bincount(h,minlength=7)}')
a,b=f('t5'),f('t5_ms0'); G=np.s_[760:980,1100:1700]; T=np.s_[630:690,925:1000]; ok(np.abs(a-b)[G].max()<=6,f'ground texture as sharp as without edge smoothing: largest difference {np.abs(a-b)[G].max():.0f}')
def fine(x): x=x@L; return float((np.diff(x,axis=1)**2).mean())
ok(fine(a[T])>.9*fine(b[T]),f'the 4 on the shirt keeps {100*fine(a[T])/fine(b[T]):.0f} % of its sharpness'); ok(share(f('t5_again')[:990].astype(int),a[:990].astype(int),12)<.1,f'back to the same picture: {share(f("t5_again")[:990].astype(int),a[:990].astype(int),12):.3f} % differ')
for i in (1,2,3,4):
    c=f(f'change{i}'); ok(np.abs(c-a).mean()<3 and (c.max(2)<4).mean()<(a.max(2)<4).mean()+.002,f'picture {i} at a change of resolution: mean difference {np.abs(c-a).mean():.2f}, no blank')
s=f('standard'); y,x=600,960; print('standard picture',s.shape,'colours',len(np.unique(s.reshape(-1,3),axis=0)))
print([l for l in open(O+'/EDGES_a.log',encoding='utf8') if 'cost' in l][:1]); done()
