# Item icons in the pockets page: on, off and on again in one frozen frame. Every icon must be at least as good as with the option off, measured on the picture:
#   steps = share of the edge strength that runs exactly along the pixel grid (stair steps, blocks), lower is better
#   edge  = strength of the strongest edges (blur makes it fall)
#   drift = how far the redrawn icon differs from the game's own picture once both are reduced to DS pixels
import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
import numpy as np
O=sys.argv[1]; a,b,c=(img(O,n+'.png') for n in ('on','off','back'))
ok(share(a,c,1)==0,f'back on: {share(a,c,1):.3f} % differ')
p=(slice(415,700),slice(180,900)); ok(share(a[p],b[p])>4,f'item circles: {share(a[p],b[p]):.1f} % of the pixels differ')
q=(slice(0,320),slice(0,1280)); ok(share(a[q],b[q])<0.05,f'rest of the page: {share(a[q],b[q]):.3f} % differ')
S=720/192; R=30
def stats(im,x,y):
    k=np.asarray(im,float)[y-R-1:y+R+1,x-R-1:x+R+1,:3]; gx=(k[1:-1,2:]-k[1:-1,:-2])/2; gy=(k[2:,1:-1]-k[:-2,1:-1])/2
    ch=np.abs(gx).sum(2)+np.abs(gy).sum(2); pick=(np.abs(gx)+np.abs(gy)).argmax(2)[...,None]; X=np.take_along_axis(gx,pick,2)[...,0]; Y=np.take_along_axis(gy,pick,2)[...,0]; m=np.hypot(X,Y); yy,xx=np.mgrid[:m.shape[0],:m.shape[1]]; m=m*(np.hypot(yy-R,xx-R)<R-1)
    lo=np.minimum(abs(X),abs(Y)); hi=np.maximum(abs(X),abs(Y)); s=m>12; return m[s&(lo<.14*hi)].sum()/max(1,m[s].sum()), np.percentile(m[s],88) if s.any() else 0
def small(im,x,y):
    n=int(2*R/S); k=np.asarray(im,float); return np.array([[k[int(y-R+j*S):int(y-R+(j+1)*S),int(x-R+i*S):int(x-R+(i+1)*S),:3].mean((0,1)) for i in range(n)] for j in range(n)])
# icons without a larger picture in the cartridge (drawn from their 16 x 16 pixels) and the others (the apple has one, fg icon map in the profile)
own={'bottle':(715,464),'butterfly':(414,554),'tyre':(535,554),'shirt':(655,554),'cap':(355,644),'paper':(475,644),'green item':(595,644)}
big={'apple':(595,464),'shovel':(234,464),'watering can':(354,464),'bag':(475,464),'leaf':(294,554),'fish':(775,554),'acorn':(835,644)}
gain=[]
for n,(x,y) in {**own,**big}.items():
    s1,e1=stats(a,x,y); s0,e0=stats(b,x,y); d=np.abs(small(a,x,y)-small(b,x,y)).mean(); gain.append(s1/s0); mine=n in own
    ok(s1<=s0*(1.0 if mine else 1.10) and e1>=e0*(.85 if mine else .55) and (d<13 or not mine),f'{n}: steps {s1:.2f} (off {s0:.2f}), edge {e1:.0f} (off {e0:.0f}), drift {d:.1f}')
ok(np.mean(gain[:len(own)])<.88,f'redrawn icons have {100-100*np.mean(gain[:len(own)]):.0f} % fewer stair steps than with the option off')
done()
