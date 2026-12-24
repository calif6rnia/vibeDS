import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from pic import *
O=sys.argv[1]; a,b,c=(img(O,n+'.png') for n in ('on','off','back'))
ok(share(a,c,1)==0,f'back on: {share(a,c,1):.3f} % differ')
p=(slice(415,700),slice(180,900)); ok(share(a[p],b[p])>4,f'item circles: {share(a[p],b[p]):.1f} % of the pixels differ')
q=(slice(0,320),slice(0,1280)); ok(share(a[q],b[q])<0.05,f'rest of the page: {share(a[q],b[q]):.3f} % differ')
done()
