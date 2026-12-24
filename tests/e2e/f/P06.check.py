import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]
def state(n):
    import glob; f=glob.glob(O+'/data/states/*/'+n+'.mln'); ok(len(f)==1,'state file '+n); return mram(f[0]) if f else sys.exit(1)
a,b,c,d=(img(O,n+'.png') for n in ('rules_on','rules_off','plain_on','plain_off'))
ok(share(c,d)<0.05,f'control, filter off: {share(c,d):.3f} % differ'); ok(share(a,b,4)>0.1,f'rules change {share(a,b,4):.2f} % of the pixels'); ok(share(a,c,4)>3,f'filter itself changes {share(a,c,4):.2f} %')
done()
