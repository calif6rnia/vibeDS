import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
a,b,c=(img(O,n+'.png') for n in ('on','off','back'))
ok(share(a,b)>2,f'preset changes {share(a,b):.2f} % of the pixels'); ok(share(a,c)<0.5,f'switched back: {share(a,c):.3f} % differ')
done()
