import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
a,b,c,d,e=(img(O,n+'.png') for n in ('z100','z085','z050','off085','off050'))
ok(share(a,b)>10,f'zoom 0.85 differs from 1.0 in {share(a,b):.1f} %'); ok(share(b,c)<0.3,f'profile limit: 0.5 equals 0.85 ({share(b,c):.3f} % differ)'); ok(share(d,e)>10,f'no profile, no limit: {share(d,e):.1f} % differ')
done()
