import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
a,b,c,d=(img(O,n+'.png') for n in ('rule_off','rule_on','plain_off','plain_on'))
def box(x,y):
    m=np.abs(x-y).max(axis=2)>8; r=np.where(m.any(1))[0]; q=np.where(m.any(0))[0]; return (int(q[0]),int(r[0]),int(q[-1]),int(r[-1])) if len(r) else None
print('changed area with rules',box(a,b),'without',box(c,d))
ok(share(a,b)>0.02,f'with rules smoothing changes {share(a,b):.3f} %'); ok(share(c,d)>share(a,b)*1.3,f'without rules it changes more: {share(c,d):.3f} %')
done()
