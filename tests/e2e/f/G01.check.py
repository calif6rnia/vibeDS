# One frozen frame drawn at 1x..8x: 1x must be the same view (no shift), and each step up must add true detail, judged against the 8x picture.
import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
X={i:img(O,f'x{i}.png') for i in range(1,9)}; H,W,_=X[1].shape
B=np.s_[100:H-100,260:W-260]                       # the world, without menu badges or window edges
g={i:X[i].astype(float).mean(2)[B] for i in X}
ok(share(X[1],img(O,'x1b.png'))<.1,f'1x again after 8x: {share(X[1],img(O,"x1b.png")):.3f} % differ (the frame is frozen)')
err={i:float(np.sqrt(((g[i]-g[8])**2).mean())) for i in range(1,8)}
def fine(a): return float(np.hypot(np.diff(a,axis=1)[:-1],np.diff(a,axis=0)[:,:-1]).__pow__(2).mean())
print('distance to 8x '+' '.join(f'{i}x={e:.2f}' for i,e in err.items())); print('edge energy    '+' '.join(f'{i}x={fine(g[i]):.1f}' for i in g))
ok(err[1]>err[2]>err[3]>err[4] and err[1]>err[4]*1.5,f'4x is closer to the fine picture than 1x ({err[1]:.2f} -> {err[4]:.2f})')
ok(err[7]<err[4],f'above 4x it still gains ({err[4]:.2f} -> {err[7]:.2f})')
ok(fine(g[4])>fine(g[1])*1.15,f'4x has {fine(g[4])/fine(g[1]):.2f} times the edge energy of 1x')
def shift(a,b):                                    # whole-picture offset by phase correlation
    w=np.outer(np.hanning(a.shape[0]),np.hanning(a.shape[1])); F=np.fft.fft2((a-a.mean())*w)*np.conj(np.fft.fft2((b-b.mean())*w)); c=np.fft.ifft2(F).real; j,i=np.unravel_index(c.argmax(),c.shape)
    return ((i+a.shape[1]//2)%a.shape[1]-a.shape[1]//2,(j+a.shape[0]//2)%a.shape[0]-a.shape[0]//2)
for i in (1,2,4): s=shift(g[i],g[8]); ok(max(map(abs,s))<=1,f'{i}x and 8x show the same view, offset {tuple(map(int,s))} px')
done()
