import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
a,s,b,p,q=(img(O,n+'.png') for n in ('on','std','back','split','split25'))
W=a.shape[1]; Y=slice(60,-60)      # without the labels at the top and the badges at the bottom
ok(share(a,s)>20,f'standard differs in {share(a,s):.1f} %'); ok(share(a,b)<0.5,f'back: {share(a,b):.3f} % differ')
for n,x,f in (('50',p,.5),('25',q,.25)):
    c=int(W*f)
    for side,l,r,same,other in (('left = original',8,c-150,s,a),('right = remaster',c+150,W-8,a,s)):
        u,v=share(x[Y,l:r],same[Y,l:r]),share(x[Y,l:r],other[Y,l:r]); ok(u<2 and v>10,f'{n} % {side}: {u:.2f} % off, {v:.1f} % away from the other picture')
done()
